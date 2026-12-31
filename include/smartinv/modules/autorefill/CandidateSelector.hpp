#pragma once

#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"
#include "smartinv/modules/autorefill/ItemMatcher.hpp"

#include <optional>
#include <vector>

namespace smartinv::modules::autorefill {

class CandidateSelector {
public:
    // Applies Tier 4 deterministic ranking & tie-breaking:
    // - Stackables: preferSmallestStack (or largest), tie-break highest slot index (9..35 descending)
    // - Food Level 2: nutrition + saturation descending first, then stack count, then slot index descending
    // - Durable Equipment: Anti-Ping-Pong already applied; strict lexicographic:
    //   1) MaterialTier desc (Netherite > Diamond > Iron > Copper > Gold > Stone > Wood > Other)
    //   2) TotalEnchantmentLevel desc
    //   3) RemainingDurabilityPercentage desc
    //   4) SlotIndex desc
    [[nodiscard]] static std::optional<MatchedCandidate> selectBest(
        const AutoRefillConfig& cfg,
        const inventory::ItemStackData& referenceItem,
        const std::vector<MatchedCandidate>& candidates);
};

} // namespace smartinv::modules::autorefill
