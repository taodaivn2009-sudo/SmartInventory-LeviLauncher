#pragma once

#include <cstdint>
#include <unordered_map>

namespace smartinv::inventory {

// Conflict priority (Section 5.3):
// Higher priority can preempt lower priority; lower priority cannot steal locks.
enum class ActionPriority : uint8_t {
    ShulkerAutoSearch = 1,
    AutoRefill = 2,
    SmartAutoTool = 3,
    ToolSave = 4,
    ActiveTransaction = 5,
    ManualPlayer = 6,
};

enum class ActionSource : uint8_t {
    External = 0,
    SmartAutoTool,
    SmartAutoRefill,
    ToolSave,
    InventoryShulker,
};

struct SlotLockEntry {
    uint64_t transactionId = 0;
    ActionSource source = ActionSource::External;
    ActionPriority priority = ActionPriority::AutoRefill;
    uint64_t expiresAtTick = 0;
};

class SlotLockManager {
public:
    bool tryLock(int slot, uint64_t txId, ActionSource source, ActionPriority priority, uint64_t expiresAtTick);
    void unlockSlot(int slot, uint64_t txId);
    void unlockTransaction(uint64_t txId);
    void expireOldLocks(uint64_t currentTick);
    void clearAll();

    [[nodiscard]] bool isLocked(int slot, uint64_t currentTick) const;
    [[nodiscard]] bool isLockedByOther(int slot, uint64_t txId, uint64_t currentTick) const;
    [[nodiscard]] bool hasActiveLocks(uint64_t currentTick) const;

private:
    std::unordered_map<int, SlotLockEntry> mLocks;
};

} // namespace smartinv::inventory
