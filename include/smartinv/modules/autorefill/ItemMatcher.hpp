#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/inventory/ItemTypes.hpp"
#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"

#include <vector>

namespace smartinv::modules::autorefill {

enum class MatchLevel : uint8_t {
    None = 0,
    Level1Exact = 1,
    Level2Fallback = 2,
};

struct MatchedCandidate {
    int slotIndex = -1; // Always in [9, 35]
    MatchLevel level = MatchLevel::None;
    inventory::ItemStackData item{};
};

class ItemMatcher {
public:
    [[nodiscard]] static MatchLevel matchItem(
        const AutoRefillConfig& cfg,
        const inventory::ItemStackData& target,
        const inventory::ItemStackData& candidate,
        inventory::HandType targetHand);

    // Evaluates Level 1 across entire Main Inventory (9..35) first.
    // Applies Anti-Ping-Pong filter BEFORE deciding whether Level 1 is empty!
    // Only returns Level 2 candidates if ZERO valid Level 1 candidates remain.
    [[nodiscard]] static std::vector<MatchedCandidate> findCandidates(
        const AutoRefillConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const inventory::ItemStackData& referenceItem,
        inventory::HandType targetHand);
};

} // namespace smartinv::modules::autorefill
