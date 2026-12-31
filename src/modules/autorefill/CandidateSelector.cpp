#include "smartinv/modules/autorefill/CandidateSelector.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

#include <algorithm>
#include <cmath>

namespace smartinv::modules::autorefill {

using namespace inventory;

std::optional<MatchedCandidate> CandidateSelector::selectBest(
    const AutoRefillConfig& cfg,
    const ItemStackData& referenceItem,
    const std::vector<MatchedCandidate>& candidates) {
    if (candidates.empty()) return std::nullopt;

    const auto refClass = ItemClassifier::classify(referenceItem);

    // Durable Equipment Ranking (Section 20.3): strict lexicographic comparator
    if (refClass.isDurableEquipment) {
        auto betterDurable = [](const MatchedCandidate& a, const MatchedCandidate& b) -> bool {
            // Priority 1: Material Tier descending
            const auto tierA = ItemClassifier::inferMaterialTier(a.item);
            const auto tierB = ItemClassifier::inferMaterialTier(b.item);
            if (tierA != tierB) {
                return static_cast<uint8_t>(tierA) > static_cast<uint8_t>(tierB);
            }
            // Priority 2: Total Enchantment Level descending
            const int enchA = a.item.totalEnchantmentLevel();
            const int enchB = b.item.totalEnchantmentLevel();
            if (enchA != enchB) {
                return enchA > enchB;
            }
            // Priority 3: Remaining Durability Percentage descending
            const double ratioA = a.item.remainingDurabilityRatio();
            const double ratioB = b.item.remainingDurabilityRatio();
            if (std::fabs(ratioA - ratioB) > 1e-6) {
                return ratioA > ratioB;
            }
            // Priority 4: Inventory Slot Index descending (take from back of inventory first)
            return a.slotIndex > b.slotIndex;
        };

        return *std::min_element(candidates.begin(), candidates.end(), betterDurable);
    }

    // Stackable Items Ranking (Section 20.1)
    auto betterStackable = [&](const MatchedCandidate& a, const MatchedCandidate& b) -> bool {
        // Food Level 2: nutrition + saturation descending FIRST, then stack count, then slot index desc
        if (refClass.category == ItemCategory::Food &&
            a.level == MatchLevel::Level2Fallback && b.level == MatchLevel::Level2Fallback) {
            const float valA = ItemClassifier::inferFoodInfo(a.item).totalValue();
            const float valB = ItemClassifier::inferFoodInfo(b.item).totalValue();
            if (std::fabs(valA - valB) > 1e-4f) {
                return valA > valB;
            }
        }

        // Stack count preference
        if (a.item.count != b.item.count) {
            return cfg.preferSmallestStack ? (a.item.count < b.item.count) : (a.item.count > b.item.count);
        }

        // Tie-breaker: higher inventory slot index first (back of inventory)
        return a.slotIndex > b.slotIndex;
    };

    return *std::min_element(candidates.begin(), candidates.end(), betterStackable);
}

} // namespace smartinv::modules::autorefill
