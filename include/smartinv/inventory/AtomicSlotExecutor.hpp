#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/inventory/TransactionManager.hpp"

namespace smartinv::inventory {

// High-level atomic slot operations guaranteeing Zero Item Loss & Zero Duplication.
class AtomicSlotExecutor {
public:
    explicit AtomicSlotExecutor(TransactionManager& txManager);

    [[nodiscard]] TransactionResult moveToEmpty(
        const InventorySnapshot& snap,
        int fromSlot,
        int toEmptySlot,
        ActionSource source,
        ActionPriority priority);

    [[nodiscard]] TransactionResult swapSlots(
        const InventorySnapshot& snap,
        int slotA,
        int slotB,
        ActionSource source,
        ActionPriority priority);

    [[nodiscard]] TransactionResult mergeStacks(
        const InventorySnapshot& snap,
        int fromSlot,
        int toSlot,
        ActionSource source,
        ActionPriority priority);

    [[nodiscard]] TransactionResult selectHotbarSlot(
        const InventorySnapshot& snap,
        int hotbarSlot,
        ActionSource source,
        ActionPriority priority);

    // Multi-step verified container relocation + replacement refill:
    // Priority 1: merge container -> move replacement
    // Priority 2: move container to empty -> move replacement
    // Priority 3: direct atomic swap
    [[nodiscard]] TransactionResult relocateContainerAndRefill(
        const InventorySnapshot& snap,
        int handSlot,
        int replacementSlot,
        int mergeOrEmptyTargetSlot,
        bool isMerge,
        ActionSource source,
        ActionPriority priority);

private:
    TransactionManager& mTx;
};

} // namespace smartinv::inventory
