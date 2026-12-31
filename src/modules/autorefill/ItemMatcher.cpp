#include "smartinv/modules/autorefill/ItemMatcher.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

namespace smartinv::modules::autorefill {

using namespace inventory;

MatchLevel ItemMatcher::matchItem(
    const AutoRefillConfig& cfg,
    const ItemStackData& target,
    const ItemStackData& candidate,
    HandType targetHand) {
    if (target.isEmpty() || candidate.isEmpty()) return MatchLevel::None;

    // Section 23: Bedrock Offhand Compatibility — never force disallowed items into Offhand
    if (targetHand == HandType::Offhand && !ItemClassifier::isBedrockOffhandAllowed(candidate)) {
        return MatchLevel::None;
    }

    const auto targetClass = ItemClassifier::classify(target);
    const auto candClass = ItemClassifier::classify(candidate);
    const std::string targetId = ItemClassifier::normalizeId(target.itemId);
    const std::string candId = ItemClassifier::normalizeId(candidate.itemId);
    const bool sameId = (targetId == candId);

    // Tier 4.2 Anti-Ping-Pong Filter (applied during candidate filtering so Level 1 -> Level 2 works cleanly)
    if (cfg.toolSaveEnabled && candClass.isDurableEquipment &&
        ItemClassifier::isToolSaveEligible(candidate) &&
        ItemClassifier::isBelowToolSaveThreshold(candidate, cfg.toolSaveMinDurability, cfg.toolSaveMinPercent)) {
        return MatchLevel::None;
    }

    switch (targetClass.category) {
        // 19.1 Building Blocks & Redstone: Level 1 exact only; NO Level 2
        case ItemCategory::BuildingBlock:
        case ItemCategory::Redstone: {
            if (!sameId) return MatchLevel::None;
            if (target.auxValue != candidate.auxValue) return MatchLevel::None;
            if (target.blockVariantKey != candidate.blockVariantKey) return MatchLevel::None;
            return MatchLevel::Level1Exact;
        }

        // 19.2 Tools: Level 1 exact ID + same mining-enchant class; Level 2 same tool archetype + same mining-enchant class
        case ItemCategory::Tool: {
            if (candClass.category != ItemCategory::Tool) return MatchLevel::None;
            if (targetClass.toolArchetype != candClass.toolArchetype) return MatchLevel::None;
            // Ambiguous enchantment combination (e.g. Silk Touch + Fortune simultaneously): reject safely
            if (targetClass.miningEnchantClass == MiningEnchantClass::Ambiguous ||
                candClass.miningEnchantClass == MiningEnchantClass::Ambiguous) {
                return MatchLevel::None;
            }
            // Strict Silk Touch / Fortune isolation
            if (targetClass.miningEnchantClass != candClass.miningEnchantClass) {
                return MatchLevel::None;
            }
            return sameId ? MatchLevel::Level1Exact : MatchLevel::Level2Fallback;
        }

        // 19.3 Weapons and Shield: Level 1 exact ID; Level 2 same weapon archetype
        case ItemCategory::Weapon:
        case ItemCategory::Shield: {
            if (candClass.weaponArchetype != targetClass.weaponArchetype) return MatchLevel::None;
            if (targetClass.weaponArchetype == WeaponArchetype::None) return MatchLevel::None;
            return sameId ? MatchLevel::Level1Exact : MatchLevel::Level2Fallback;
        }

        // 19.4 Food: Level 1 exact ID (allows Golden Apple -> Golden Apple);
        // Level 2 cooked/crafted food excluding negative-effect & precious golden foods
        case ItemCategory::Food: {
            if (sameId) return MatchLevel::Level1Exact;
            if (candClass.category != ItemCategory::Food) return MatchLevel::None;
            const auto candFood = ItemClassifier::inferFoodInfo(candidate);
            if (!candFood.isFood || !candFood.isCookedOrCrafted) return MatchLevel::None;
            if (candFood.hasNegativeEffect || candFood.isPreciousGolden) return MatchLevel::None;
            return MatchLevel::Level2Fallback;
        }

        // 19.5 Potions and Tipped Arrows
        case ItemCategory::Potion:
        case ItemCategory::TippedArrow: {
            if (candClass.category != targetClass.category) return MatchLevel::None;
            const auto tp = ItemClassifier::inferPotionInfo(target);
            const auto cp = ItemClassifier::inferPotionInfo(candidate);
            if (!tp.isPotionOrTipped || !cp.isPotionOrTipped) return MatchLevel::None;
            // Must match form (Regular / Splash / Lingering / TippedArrow) and primary effect
            if (tp.form != cp.form) return MatchLevel::None;
            if (tp.primaryEffect != cp.primaryEffect) return MatchLevel::None;
            if (tp.hasMultipleEffects || cp.hasMultipleEffects) {
                if (tp.customEffectHash != cp.customEffectHash) return MatchLevel::None;
            }
            if (sameId && tp.amplifier == cp.amplifier) {
                return MatchLevel::Level1Exact;
            }
            return MatchLevel::Level2Fallback;
        }

        // 19.6 Buckets: ONLY if refillEmptyBuckets == true; Level 1 exact only; NO Level 2
        case ItemCategory::Bucket: {
            if (!cfg.refillEmptyBuckets) return MatchLevel::None;
            if (!sameId) return MatchLevel::None;
            const auto tb = ItemClassifier::inferBucketInfo(target);
            const auto cb = ItemClassifier::inferBucketInfo(candidate);
            if (tb.fluidType != cb.fluidType || tb.mobType != cb.mobType || tb.contentData != cb.contentData) {
                return MatchLevel::None;
            }
            return MatchLevel::Level1Exact;
        }

        // 19.7 Other Consumables and Utility: Level 1 exact + functional data; NO Level 2
        case ItemCategory::ConsumableUtility: {
            if (!sameId) return MatchLevel::None;
            if (target.auxValue != candidate.auxValue) return MatchLevel::None;
            if (target.fireworkFlightDuration != candidate.fireworkFlightDuration) return MatchLevel::None;
            if (target.extraDataKey != candidate.extraDataKey) return MatchLevel::None;
            return MatchLevel::Level1Exact;
        }

        default:
            return sameId ? MatchLevel::Level1Exact : MatchLevel::None;
    }
}

std::vector<MatchedCandidate> ItemMatcher::findCandidates(
    const AutoRefillConfig& cfg,
    const InventorySnapshot& snap,
    const ItemStackData& referenceItem,
    HandType targetHand) {
    std::vector<MatchedCandidate> level1;
    std::vector<MatchedCandidate> level2;
    if (!snap.valid || referenceItem.isEmpty()) return {};

    // STRICT TIER 2 SEARCH SCOPE (Section 18.1):
    // ONLY scan the 27 Main Inventory slots: logical indices 9..35!
    // NEVER hotbar 0..8, NEVER opposite hand, NEVER armor, NEVER Shulker, NEVER chests!
    for (int slot = kMainInvBegin; slot < kMainInvEnd; ++slot) {
        const auto& cand = snap.slots[static_cast<size_t>(slot)];
        if (cand.isEmpty()) continue;

        const MatchLevel lvl = matchItem(cfg, referenceItem, cand, targetHand);
        if (lvl == MatchLevel::Level1Exact) {
            level1.push_back(MatchedCandidate{slot, lvl, cand});
        } else if (lvl == MatchLevel::Level2Fallback) {
            level2.push_back(MatchedCandidate{slot, lvl, cand});
        }
    }

    // Section 19: Evaluate Level 1 across ENTIRE Main Inventory first.
    // Only fall back to Level 2 if ZERO valid Level 1 candidates remain after mandatory filters.
    if (!level1.empty()) return level1;
    return level2;
}

} // namespace smartinv::modules::autorefill
