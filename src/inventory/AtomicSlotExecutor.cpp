#include "smartinv/inventory/AtomicSlotExecutor.hpp"

namespace smartinv::inventory {

AtomicSlotExecutor::AtomicSlotExecutor(TransactionManager& txManager)
    : mTx(txManager) {}

TransactionResult AtomicSlotExecutor::moveToEmpty(
    const InventorySnapshot& snap,
    int fromSlot,
    int toEmptySlot,
    ActionSource source,
    ActionPriority priority) {
    const auto* src = snap.getSlot(fromSlot);
    if (!src || src->isEmpty()) {
        return TransactionResult{false, TransactionState::FAILED, 0, "Source slot empty"};
    }
    TransactionRequest req{};
    req.source = source;
    req.priority = priority;
    req.createdAtTick = snap.player.tick;
    req.operations.push_back(SlotOperation{
        .kind = SlotOperationKind::MoveToEmpty,
        .fromSlot = fromSlot,
        .toSlot = toEmptySlot,
        .expectedFromItemId = src->itemId,
        .expectedFromCount = src->count,
    });
    return mTx.execute(req, snap);
}

TransactionResult AtomicSlotExecutor::swapSlots(
    const InventorySnapshot& snap,
    int slotA,
    int slotB,
    ActionSource source,
    ActionPriority priority) {
    const auto* a = snap.getSlot(slotA);
    const auto* b = snap.getSlot(slotB);
    if (!a || !b || a->isEmpty() || b->isEmpty()) {
        return TransactionResult{false, TransactionState::FAILED, 0, "Swap requires two non-empty slots"};
    }
    TransactionRequest req{};
    req.source = source;
    req.priority = priority;
    req.createdAtTick = snap.player.tick;
    req.operations.push_back(SlotOperation{
        .kind = SlotOperationKind::SwapSlots,
        .fromSlot = slotA,
        .toSlot = slotB,
        .expectedFromItemId = a->itemId,
        .expectedFromCount = a->count,
        .expectedToItemId = b->itemId,
        .expectedToCount = b->count,
    });
    return mTx.execute(req, snap);
}

TransactionResult AtomicSlotExecutor::mergeStacks(
    const InventorySnapshot& snap,
    int fromSlot,
    int toSlot,
    ActionSource source,
    ActionPriority priority) {
    const auto* src = snap.getSlot(fromSlot);
    const auto* dst = snap.getSlot(toSlot);
    if (!src || !dst || src->isEmpty() || dst->isEmpty()) {
        return TransactionResult{false, TransactionState::FAILED, 0, "Merge requires two non-empty slots"};
    }
    TransactionRequest req{};
    req.source = source;
    req.priority = priority;
    req.createdAtTick = snap.player.tick;
    req.operations.push_back(SlotOperation{
        .kind = SlotOperationKind::MergeStack,
        .fromSlot = fromSlot,
        .toSlot = toSlot,
        .expectedFromItemId = src->itemId,
        .expectedFromCount = src->count,
        .expectedToItemId = dst->itemId,
        .expectedToCount = dst->count,
    });
    return mTx.execute(req, snap);
}

TransactionResult AtomicSlotExecutor::selectHotbarSlot(
    const InventorySnapshot& snap,
    int hotbarSlot,
    ActionSource source,
    ActionPriority priority) {
    TransactionRequest req{};
    req.source = source;
    req.priority = priority;
    req.createdAtTick = snap.player.tick;
    req.operations.push_back(SlotOperation{
        .kind = SlotOperationKind::SelectHotbarSlot,
        .fromSlot = snap.player.selectedHotbarSlot,
        .toSlot = hotbarSlot,
    });
    return mTx.execute(req, snap);
}

TransactionResult AtomicSlotExecutor::relocateContainerAndRefill(
    const InventorySnapshot& snap,
    int handSlot,
    int replacementSlot,
    int mergeOrEmptyTargetSlot,
    bool isMerge,
    ActionSource source,
    ActionPriority priority) {
    const auto* handItem = snap.getSlot(handSlot);
    const auto* replItem = snap.getSlot(replacementSlot);
    if (!handItem || !replItem || handItem->isEmpty() || replItem->isEmpty()) {
        return TransactionResult{false, TransactionState::FAILED, 0, "Invalid hand or replacement slot"};
    }

    // Priority 3: direct atomic swap when no merge/empty target
    if (mergeOrEmptyTargetSlot < 0 || mergeOrEmptyTargetSlot == replacementSlot) {
        return swapSlots(snap, replacementSlot, handSlot, source, priority);
    }

    // Priority 1 (Merge) or Priority 2 (MoveToEmpty) followed by verified MoveToEmpty of replacement
    TransactionResult step1 = isMerge
        ? mergeStacks(snap, handSlot, mergeOrEmptyTargetSlot, source, priority)
        : moveToEmpty(snap, handSlot, mergeOrEmptyTargetSlot, source, priority);

    if (!step1.success) {
        return step1;
    }

    // Reconstruct expected post-step1 snapshot for validation, or let caller pass fresh snapshot.
    // Note: TransactionManager already verified step1 against authoritative snapshot.
    InventorySnapshot afterStep1 = snap;
    if (auto* h = afterStep1.getSlotMutable(handSlot)) *h = ItemStackData{};
    if (auto* t = afterStep1.getSlotMutable(mergeOrEmptyTargetSlot)) {
        if (isMerge) {
            t->count = static_cast<uint8_t>(t->count + handItem->count);
        } else {
            *t = *handItem;
        }
    }

    return moveToEmpty(afterStep1, replacementSlot, handSlot, source, priority);
}

} // namespace smartinv::inventory
