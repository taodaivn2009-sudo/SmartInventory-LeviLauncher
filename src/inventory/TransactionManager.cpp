#include "smartinv/inventory/TransactionManager.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"
#include <algorithm>

namespace smartinv::inventory {

TransactionManager::TransactionManager(IInventoryTransactionBackend& backend)
    : mBackend(backend) {}

bool TransactionManager::isBusy() const noexcept {
    std::lock_guard lock(mMutex);
    return mState == TransactionState::PREPARING ||
           mState == TransactionState::VALIDATING ||
           mState == TransactionState::EXECUTING ||
           mState == TransactionState::WAITING_CONFIRMATION ||
           mState == TransactionState::VERIFYING;
}

void TransactionManager::cancelActive(std::string_view) {
    std::lock_guard lock(mMutex);
    if (mActiveTxId != 0) {
        mLocks.unlockTransaction(mActiveTxId);
        mActiveTxId = 0;
    }
    mState = TransactionState::CANCELLED;
}

void TransactionManager::onServerRejection() {
    std::lock_guard lock(mMutex);
    // Section 5.2: cancel pending state, release locks, NEVER fabricate rollback
    if (mActiveTxId != 0) {
        mLocks.unlockTransaction(mActiveTxId);
        mActiveTxId = 0;
    }
    mState = TransactionState::FAILED;
    InventorySnapshot refreshed{};
    (void)mBackend.readAuthoritativeSnapshot(refreshed);
}

void TransactionManager::onLifecycleReset() {
    std::lock_guard lock(mMutex);
    mLocks.clearAll();
    mActiveTxId = 0;
    mState = TransactionState::IDLE;
    mRecentInternalTouches.clear();
    mLastInternalSource = ActionSource::External;
}

bool TransactionManager::wasRecentInternalChange(uint64_t currentTick, int slot) const noexcept {
    std::lock_guard lock(mMutex);
    for (const auto& t : mRecentInternalTouches) {
        if (t.slot == slot && currentTick >= t.tick && (currentTick - t.tick) <= 3) {
            return true;
        }
    }
    return false;
}

void TransactionManager::recordInternalSlotTouch(int slot, uint64_t tick, ActionSource source) {
    std::lock_guard lock(mMutex);
    mLastInternalSource = source;
    mRecentInternalTouches.push_back(InternalTouch{slot, tick});
    // Prune touches older than 10 ticks
    mRecentInternalTouches.erase(
        std::remove_if(mRecentInternalTouches.begin(), mRecentInternalTouches.end(),
            [tick](const InternalTouch& t) { return tick > t.tick + 10; }),
        mRecentInternalTouches.end());
}

bool TransactionManager::validateRequest(
    const TransactionRequest& req, const InventorySnapshot& snap, std::string& err) const {
    if (!snap.valid || !snap.player.playerValid || !snap.player.inventorySynced) {
        err = "Player or inventory snapshot is not valid/synced";
        return false;
    }
    if (req.operations.empty()) {
        err = "No operations in transaction request";
        return false;
    }
    for (const auto& op : req.operations) {
        if (op.kind == SlotOperationKind::SelectHotbarSlot) {
            if (!isHotbarSlot(op.toSlot)) {
                err = "Invalid hotbar slot index";
                return false;
            }
            if (!mBackend.canSelectHotbarSlot()) {
                err = "Hotbar selection is unsupported by runtime backend";
                return false;
            }
            continue;
        }

        if (!mBackend.canExecuteSlotOperation(op)) {
            err = "Slot transaction is unsupported by runtime backend";
            return false;
        }
        if (op.fromSlot == op.toSlot) {
            err = "Source and destination slots are identical";
            return false;
        }
        const auto* src = snap.getSlot(op.fromSlot);
        const auto* dst = snap.getSlot(op.toSlot);
        if (!src || !dst) {
            err = "Slot index out of range";
            return false;
        }
        if (src->isEmpty()) {
            err = "Source slot is empty";
            return false;
        }
        if (!op.expectedFromItemId.empty() &&
            ItemClassifier::normalizeId(src->itemId) != ItemClassifier::normalizeId(op.expectedFromItemId)) {
            err = "Source item ID mismatch";
            return false;
        }
        if (op.expectedFromCount > 0 && src->count != op.expectedFromCount) {
            err = "Source item count mismatch";
            return false;
        }
        if (op.toSlot == kOffhandSlotIndex && !ItemClassifier::isBedrockOffhandAllowed(*src)) {
            err = "Item is not allowed in Bedrock Offhand";
            return false;
        }
        if (op.kind == SlotOperationKind::MoveToEmpty) {
            if (!dst->isEmpty()) {
                err = "Destination slot is not empty (refusing overwrite)";
                return false;
            }
        } else if (op.kind == SlotOperationKind::SwapSlots) {
            if (dst->isEmpty()) {
                err = "Swap destination is empty";
                return false;
            }
            if (op.fromSlot == kOffhandSlotIndex && !ItemClassifier::isBedrockOffhandAllowed(*dst)) {
                err = "Swap item is not allowed in Bedrock Offhand";
                return false;
            }
        } else if (op.kind == SlotOperationKind::MergeStack) {
            if (dst->isEmpty()) {
                err = "Merge destination is empty";
                return false;
            }
            if (ItemClassifier::normalizeId(src->itemId) != ItemClassifier::normalizeId(dst->itemId)) {
                err = "Merge item ID mismatch";
                return false;
            }
            if (static_cast<int>(dst->count) + static_cast<int>(src->count) > static_cast<int>(dst->maxStackSize)) {
                err = "Merge would exceed max stack size";
                return false;
            }
        }
    }
    return true;
}

bool TransactionManager::verifyResult(
    const SlotOperation& op, const InventorySnapshot& before, const InventorySnapshot& after) const {
    if (!after.valid) return false;
    if (op.kind == SlotOperationKind::SelectHotbarSlot) {
        return after.player.selectedHotbarSlot == op.toSlot;
    }

    const auto* beforeSrc = before.getSlot(op.fromSlot);
    const auto* beforeDst = before.getSlot(op.toSlot);
    const auto* afterSrc = after.getSlot(op.fromSlot);
    const auto* afterDst = after.getSlot(op.toSlot);
    if (!beforeSrc || !beforeDst || !afterSrc || !afterDst) return false;

    if (op.kind == SlotOperationKind::MoveToEmpty) {
        return afterSrc->isEmpty() &&
               !afterDst->isEmpty() &&
               afterDst->count == beforeSrc->count &&
               ItemClassifier::normalizeId(afterDst->itemId) == ItemClassifier::normalizeId(beforeSrc->itemId);
    }
    if (op.kind == SlotOperationKind::SwapSlots) {
        return !afterSrc->isEmpty() && !afterDst->isEmpty() &&
               afterSrc->count == beforeDst->count &&
               afterDst->count == beforeSrc->count &&
               ItemClassifier::normalizeId(afterSrc->itemId) == ItemClassifier::normalizeId(beforeDst->itemId) &&
               ItemClassifier::normalizeId(afterDst->itemId) == ItemClassifier::normalizeId(beforeSrc->itemId);
    }
    if (op.kind == SlotOperationKind::MergeStack) {
        int totalBefore = static_cast<int>(beforeSrc->count) + static_cast<int>(beforeDst->count);
        int totalAfter = static_cast<int>(afterSrc->count) + static_cast<int>(afterDst->count);
        return totalBefore == totalAfter && afterDst->count <= afterDst->maxStackSize && afterSrc->isEmpty();
    }
    return false;
}

TransactionResult TransactionManager::execute(
    const TransactionRequest& request, const InventorySnapshot& snapshot) {
    std::lock_guard lock(mMutex);
    TransactionResult res{};
    mLocks.expireOldLocks(request.createdAtTick);

    if (isBusy()) {
        res.finalState = TransactionState::FAILED;
        res.reason = "Another inventory transaction is in progress";
        return res;
    }

    mState = TransactionState::PREPARING;
    const uint64_t txId = mNextTxId++;
    mActiveTxId = txId;
    res.transactionId = txId;

    mState = TransactionState::VALIDATING;
    std::string validationErr;
    if (!validateRequest(request, snapshot, validationErr)) {
        mActiveTxId = 0;
        mState = TransactionState::FAILED;
        res.finalState = mState;
        res.reason = std::move(validationErr);
        return res;
    }

    // Lock all involved slots before executing
    const uint64_t expiresAt = request.createdAtTick + request.timeoutTicks;
    std::vector<int> lockedSlots;
    for (const auto& op : request.operations) {
        if (op.kind != SlotOperationKind::SelectHotbarSlot) {
            if (!mLocks.tryLock(op.fromSlot, txId, request.source, request.priority, expiresAt)) {
                mLocks.unlockTransaction(txId);
                mActiveTxId = 0;
                mState = TransactionState::FAILED;
                res.finalState = mState;
                res.reason = "Source slot is locked by another operation";
                return res;
            }
            lockedSlots.push_back(op.fromSlot);
        }
        if (!mLocks.tryLock(op.toSlot, txId, request.source, request.priority, expiresAt)) {
            mLocks.unlockTransaction(txId);
            mActiveTxId = 0;
            mState = TransactionState::FAILED;
            res.finalState = mState;
            res.reason = "Destination slot is locked by another operation";
            return res;
        }
        lockedSlots.push_back(op.toSlot);
    }

    InventorySnapshot stepBefore = snapshot;
    for (const auto& op : request.operations) {
        mState = TransactionState::EXECUTING;
        if (!mBackend.executeOperation(op)) {
            onServerRejection();
            res.finalState = TransactionState::FAILED;
            res.reason = "Backend rejected operation";
            return res;
        }

        mState = TransactionState::WAITING_CONFIRMATION;
        InventorySnapshot stepAfter{};
        if (!mBackend.readAuthoritativeSnapshot(stepAfter)) {
            onServerRejection();
            res.finalState = TransactionState::FAILED;
            res.reason = "Failed to read authoritative post-transaction snapshot";
            return res;
        }

        mState = TransactionState::VERIFYING;
        if (!verifyResult(op, stepBefore, stepAfter)) {
            onServerRejection();
            res.finalState = TransactionState::FAILED;
            res.reason = "Post-transaction verification failed (state mismatch)";
            return res;
        }

        if (op.kind != SlotOperationKind::SelectHotbarSlot) {
            recordInternalSlotTouch(op.fromSlot, stepAfter.player.tick, request.source);
        }
        recordInternalSlotTouch(op.toSlot, stepAfter.player.tick, request.source);
        stepBefore = stepAfter;
    }

    mLocks.unlockTransaction(txId);
    mActiveTxId = 0;
    mState = TransactionState::COMPLETED;
    res.success = true;
    res.finalState = TransactionState::COMPLETED;
    return res;
}

} // namespace smartinv::inventory
