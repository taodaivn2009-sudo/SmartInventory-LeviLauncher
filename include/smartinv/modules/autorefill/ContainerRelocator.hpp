#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"

#include <optional>

namespace smartinv::modules::autorefill {

enum class RelocationStrategy : uint8_t {
    None = 0,
    MergeExistingStack, // Priority 1
    MoveToEmptySlot,    // Priority 2
    DirectAtomicSwap,   // Priority 3
};

struct RelocationPlan {
    RelocationStrategy strategy = RelocationStrategy::None;
    int targetMainInvSlot = -1; // For Merge or MoveToEmpty; for Swap it equals replacementSlot
};

class ContainerRelocator {
public:
    [[nodiscard]] static RelocationPlan planRelocation(
        const inventory::InventorySnapshot& snap,
        const inventory::ItemStackData& emptyContainerInHand,
        int replacementSlot);
};

} // namespace smartinv::modules::autorefill
