#include "smartinv/inventory/SlotLockManager.hpp"

namespace smartinv::inventory {

bool SlotLockManager::tryLock(
    int slot, uint64_t txId, ActionSource source, ActionPriority priority, uint64_t expiresAtTick) {
    auto it = mLocks.find(slot);
    if (it != mLocks.end()) {
        if (it->second.transactionId == txId) return true;
        // Never allow equal or lower priority to steal an active lock
        if (static_cast<uint8_t>(priority) <= static_cast<uint8_t>(it->second.priority)) {
            return false;
        }
    }
    mLocks[slot] = SlotLockEntry{txId, source, priority, expiresAtTick};
    return true;
}

void SlotLockManager::unlockSlot(int slot, uint64_t txId) {
    auto it = mLocks.find(slot);
    if (it != mLocks.end() && it->second.transactionId == txId) {
        mLocks.erase(it);
    }
}

void SlotLockManager::unlockTransaction(uint64_t txId) {
    for (auto it = mLocks.begin(); it != mLocks.end();) {
        if (it->second.transactionId == txId) {
            it = mLocks.erase(it);
        } else {
            ++it;
        }
    }
}

void SlotLockManager::expireOldLocks(uint64_t currentTick) {
    for (auto it = mLocks.begin(); it != mLocks.end();) {
        if (it->second.expiresAtTick <= currentTick) {
            it = mLocks.erase(it);
        } else {
            ++it;
        }
    }
}

void SlotLockManager::clearAll() {
    mLocks.clear();
}

bool SlotLockManager::isLocked(int slot, uint64_t currentTick) const {
    auto it = mLocks.find(slot);
    return it != mLocks.end() && it->second.expiresAtTick > currentTick;
}

bool SlotLockManager::isLockedByOther(int slot, uint64_t txId, uint64_t currentTick) const {
    auto it = mLocks.find(slot);
    return it != mLocks.end() && it->second.transactionId != txId && it->second.expiresAtTick > currentTick;
}

bool SlotLockManager::hasActiveLocks(uint64_t currentTick) const {
    for (const auto& [slot, entry] : mLocks) {
        if (entry.expiresAtTick > currentTick) return true;
    }
    return false;
}

} // namespace smartinv::inventory
