#include "smartinv/modules/autotool/ToolSelector.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace smartinv::modules::autotool {

namespace {

using namespace inventory;

int harvestTierOfMaterial(MaterialTier tier) noexcept {
    switch (tier) {
        case MaterialTier::Wood:
        case MaterialTier::Gold:
            return 1;
        case MaterialTier::Stone:
        case MaterialTier::Copper:
            return 2;
        case MaterialTier::Iron:
            return 3;
        case MaterialTier::Diamond:
        case MaterialTier::Netherite:
            return 4;
        default:
            return 0;
    }
}

float baseToolSpeedOfMaterial(MaterialTier tier) noexcept {
    switch (tier) {
        case MaterialTier::Wood:      return 2.0f;
        case MaterialTier::Stone:     return 4.0f;
        case MaterialTier::Copper:    return 5.0f;
        case MaterialTier::Iron:      return 6.0f;
        case MaterialTier::Diamond:   return 8.0f;
        case MaterialTier::Netherite: return 9.0f;
        case MaterialTier::Gold:      return 12.0f;
        default:                      return 1.0f;
    }
}

bool toolMatchesKind(const ClassifiedItem& c, PreferredToolKind kind) noexcept {
    switch (kind) {
        case PreferredToolKind::Pickaxe: return c.toolArchetype == ToolArchetype::Pickaxe;
        case PreferredToolKind::Shovel:  return c.toolArchetype == ToolArchetype::Shovel;
        case PreferredToolKind::Axe:     return c.toolArchetype == ToolArchetype::Axe;
        case PreferredToolKind::Hoe:     return c.toolArchetype == ToolArchetype::Hoe;
        case PreferredToolKind::Shears:  return c.toolArchetype == ToolArchetype::Shears;
        case PreferredToolKind::Sword:   return c.weaponArchetype == WeaponArchetype::Sword;
        default:                         return false;
    }
}

} // namespace

bool ToolSelector::canItemHarvestBlock(
    const ItemStackData& item, const BlockToolPreference& pref) {
    if (pref.unbreakable) return false;
    if (!pref.requiresToolForDrops) return true;
    if (item.isEmpty()) return false;

    const auto c = ItemClassifier::classify(item);
    if (!toolMatchesKind(c, pref.primary) && !toolMatchesKind(c, pref.secondary)) {
        return false;
    }
    if (pref.requiredHarvestTier > 0) {
        const int itemTier = harvestTierOfMaterial(c.materialTier);
        return itemTier >= pref.requiredHarvestTier;
    }
    return true;
}

float ToolSelector::estimateEffectiveBreakSpeed(
    const ItemStackData& item,
    const BlockToolPreference& pref,
    const sdk::BlockContext& block,
    const PlayerStateSnapshot& player) {
    if (block.nativeDestroySpeedOverride > 0.0f) {
        return block.nativeDestroySpeedOverride;
    }
    if (item.isEmpty()) return 1.0f;

    const auto c = ItemClassifier::classify(item);
    float speed = 1.0f;

    if (pref.primary == PreferredToolKind::Shears || pref.secondary == PreferredToolKind::Shears) {
        if (c.toolArchetype == ToolArchetype::Shears) {
            speed = 5.0f;
            if (block.blockId.find("leaves") != std::string::npos ||
                block.blockId.find("cobweb") != std::string::npos ||
                block.blockId.find("web") != std::string::npos) {
                speed = 15.0f;
            }
        }
    }

    if (pref.primary == PreferredToolKind::Sword && c.weaponArchetype == WeaponArchetype::Sword) {
        speed = 15.0f; // Cobweb / Bamboo
    } else if (toolMatchesKind(c, pref.primary) || toolMatchesKind(c, pref.secondary)) {
        if (speed <= 1.0f) {
            speed = baseToolSpeedOfMaterial(c.materialTier);
        }
    }

    // Efficiency enchantment bonus (only applies when speed > 1.0)
    if (speed > 1.0f) {
        const int eff = item.getEnchantLevel(EnchantId::Efficiency);
        if (eff > 0) {
            speed += static_cast<float>(eff * eff + 1);
        }
    }

    // Status effect & environment modifiers (Section 9)
    if (player.hasteLevel > 0) {
        speed *= (1.0f + 0.2f * static_cast<float>(player.hasteLevel));
    }
    if (player.miningFatigueLevel > 0) {
        const float factor = std::pow(0.3f, static_cast<float>(std::min(player.miningFatigueLevel, 4)));
        speed *= factor;
    }
    if (player.isUnderwater && !player.hasAquaAffinity) {
        speed *= 0.2f;
    }
    if (player.isAirborne) {
        speed *= 0.2f;
    }

    return speed;
}

ToolSelectionResult ToolSelector::selectBestTool(
    const config::AutoToolConfig& cfg,
    const config::AutoRefillConfig& refillCfg,
    const InventorySnapshot& snap,
    const sdk::BlockContext& block,
    const BlockToolPreference& pref) {
    ToolSelectionResult result{};
    if (!cfg.enabled || !snap.valid || !snap.player.playerValid) return result;
    if (snap.player.guiOpen || snap.player.containerOpen) {
        result.reason = "GUI open";
        return result;
    }
    if (pref.unbreakable) {
        result.reason = "Unbreakable block";
        return result;
    }

    const int currentSlot = snap.player.selectedHotbarSlot;

    // Section 7.7: No tool needed -> keep current item unless Use Empty Hand is enabled and an empty hotbar slot exists
    if (pref.primary == PreferredToolKind::None) {
        if (cfg.useEmptyHand && !snap.mainhand().isEmpty()) {
            for (int i = kHotbarBegin; i < kHotbarEnd; ++i) {
                if (snap.slots[static_cast<size_t>(i)].isEmpty()) {
                    result.shouldSwitch = true;
                    result.targetSlot = i;
                    result.reason = "Use empty hand for instant/no-tool block";
                    return result;
                }
            }
        }
        result.reason = "No tool required; keeping current item";
        return result;
    }

    const int maxSlot = (cfg.searchScope == config::AutoToolSearchScope::HotbarOnly)
        ? kHotbarEnd
        : kTotalPlayerSlots;

    std::vector<ToolCandidateScore> candidates;
    candidates.reserve(static_cast<size_t>(maxSlot));

    for (int slot = 0; slot < maxSlot; ++slot) {
        const auto& item = snap.slots[static_cast<size_t>(slot)];
        if (item.isEmpty()) continue;

        const auto c = ItemClassifier::classify(item);

        // Protect Sword: don't waste sword durability on non-sword blocks
        if (cfg.protectSword && c.weaponArchetype == WeaponArchetype::Sword &&
            pref.primary != PreferredToolKind::Sword) {
            continue;
        }

        // Must match primary or secondary tool preference
        const bool matchesPrimary = toolMatchesKind(c, pref.primary);
        const bool matchesSecondary = (pref.secondary != PreferredToolKind::None) && toolMatchesKind(c, pref.secondary);
        if (!matchesPrimary && !matchesSecondary) continue;

        // 1. Harvestability check FIRST (Section 7.1 & 9: never pick gold pickaxe for diamond ore!)
        const bool canHarvest = canItemHarvestBlock(item, pref);
        if (pref.requiresToolForDrops && !canHarvest) continue;

        // 3. Respect Tool Save durability protection threshold (Section 9 & 38.18)
        if (refillCfg.toolSaveEnabled && ItemClassifier::isToolSaveEligible(item) &&
            ItemClassifier::isBelowToolSaveThreshold(item, refillCfg.toolSaveMinDurability, refillCfg.toolSaveMinPercent)) {
            continue;
        }

        ToolCandidateScore score{};
        score.slot = slot;
        score.canHarvest = canHarvest;
        score.effectiveSpeed = estimateEffectiveBreakSpeed(item, pref, block, snap.player);
        score.remainingDurabilityRatio = item.remainingDurabilityRatio();
        score.remainingDurability = item.remainingDurability();
        score.tier = c.materialTier;
        score.isCurrentlyHeld = (slot == currentSlot);

        const int silk = item.getEnchantLevel(EnchantId::SilkTouch);
        const int fortune = item.getEnchantLevel(EnchantId::Fortune);

        switch (cfg.selectionMode) {
            case config::ToolSelectionMode::Fortune:
                if (pref.fortuneApplicable && fortune > 0) {
                    score.hasPreferredEnchant = true;
                    score.enchantBonus = fortune;
                }
                break;
            case config::ToolSelectionMode::SilkTouch:
                if (pref.silkTouchApplicable && (silk > 0 || (pref.shearsForIntactHarvest && c.toolArchetype == ToolArchetype::Shears))) {
                    score.hasPreferredEnchant = true;
                    score.enchantBonus = silk > 0 ? silk + 10 : 5;
                }
                break;
            case config::ToolSelectionMode::Smart:
                if (pref.shearsForIntactHarvest && pref.primary == PreferredToolKind::Shears && c.toolArchetype == ToolArchetype::Shears) {
                    score.hasPreferredEnchant = true;
                    score.enchantBonus = 5;
                }
                break;
            case config::ToolSelectionMode::Fastest:
            case config::ToolSelectionMode::PreserveTools:
                break;
        }

        candidates.push_back(score);
    }

    if (candidates.empty()) {
        result.reason = "No eligible tool found in search scope";
        return result;
    }

    // Deterministic comparator following Section 9 & 10
    auto isBetter = [&](const ToolCandidateScore& a, const ToolCandidateScore& b) -> bool {
        // 1. Harvestability
        if (a.canHarvest != b.canHarvest) return a.canHarvest;

        // 2. Enchantment priority mode
        if (a.hasPreferredEnchant != b.hasPreferredEnchant) return a.hasPreferredEnchant;
        if (a.hasPreferredEnchant && a.enchantBonus != b.enchantBonus) {
            return a.enchantBonus > b.enchantBonus;
        }

        // Preserve Tools Mode: prefer lower material tier if harvestable and adequate
        if (cfg.selectionMode == config::ToolSelectionMode::PreserveTools) {
            if (a.tier != b.tier) {
                return static_cast<uint8_t>(a.tier) < static_cast<uint8_t>(b.tier);
            }
        }

        // 5. Compare actual effective break speed (NOT raw material tier!)
        if (std::fabs(a.effectiveSpeed - b.effectiveSpeed) > 0.001f) {
            return a.effectiveSpeed > b.effectiveSpeed;
        }

        // Prefer hotbar over main inventory when tied in speed
        const bool aHotbar = isHotbarSlot(a.slot);
        const bool bHotbar = isHotbarSlot(b.slot);
        if (aHotbar != bHotbar) return aHotbar;

        // 6. Prefer currently held tool on tie
        if (a.isCurrentlyHeld != b.isCurrentlyHeld) return a.isCurrentlyHeld;

        // 7. Prefer higher remaining durability
        if (a.remainingDurability != b.remainingDurability) {
            return a.remainingDurability > b.remainingDurability;
        }

        // 8. Final deterministic tie-breaker: lower slot index
        return a.slot < b.slot;
    };

    const auto bestIt = std::min_element(candidates.begin(), candidates.end(), isBetter);
    if (bestIt->slot == currentSlot) {
        result.shouldSwitch = false;
        result.targetSlot = currentSlot;
        result.reason = "Best tool already held";
        return result;
    }

    result.shouldSwitch = true;
    result.targetSlot = bestIt->slot;
    result.foundInMainInventory = isMainInventorySlot(bestIt->slot);
    result.reason = "Selected optimal tool";
    return result;
}

std::optional<int> ToolSelector::selectBestWeapon(
    const config::AutoToolConfig& cfg,
    const config::AutoRefillConfig& refillCfg,
    const InventorySnapshot& snap,
    bool targetIsUndead,
    bool targetIsArthropod) {
    if (!cfg.enabled || !cfg.autoWeapon || !snap.valid || snap.player.guiOpen || snap.player.containerOpen) {
        return std::nullopt;
    }

    int bestSlot = -1;
    float bestDamage = -1.0f;

    for (int slot = kHotbarBegin; slot < kHotbarEnd; ++slot) {
        const auto& item = snap.slots[static_cast<size_t>(slot)];
        if (item.isEmpty()) continue;

        const auto c = ItemClassifier::classify(item);
        if (c.weaponArchetype != WeaponArchetype::Sword && c.toolArchetype != ToolArchetype::Axe &&
            c.weaponArchetype != WeaponArchetype::Trident && c.weaponArchetype != WeaponArchetype::Mace) {
            continue;
        }
        if (refillCfg.toolSaveEnabled && ItemClassifier::isToolSaveEligible(item) &&
            ItemClassifier::isBelowToolSaveThreshold(item, refillCfg.toolSaveMinDurability, refillCfg.toolSaveMinPercent)) {
            continue;
        }

        float dmg = 1.0f;
        if (c.weaponArchetype == WeaponArchetype::Sword) {
            switch (c.materialTier) {
                case MaterialTier::Wood:      dmg = 4.0f; break;
                case MaterialTier::Gold:      dmg = 4.0f; break;
                case MaterialTier::Stone:     dmg = 5.0f; break;
                case MaterialTier::Copper:    dmg = 5.5f; break;
                case MaterialTier::Iron:      dmg = 6.0f; break;
                case MaterialTier::Diamond:   dmg = 7.0f; break;
                case MaterialTier::Netherite: dmg = 8.0f; break;
                default:                      dmg = 4.0f; break;
            }
        } else if (c.toolArchetype == ToolArchetype::Axe) {
            switch (c.materialTier) {
                case MaterialTier::Wood:      dmg = 3.0f; break;
                case MaterialTier::Gold:      dmg = 3.0f; break;
                case MaterialTier::Stone:     dmg = 4.0f; break;
                case MaterialTier::Copper:    dmg = 4.5f; break;
                case MaterialTier::Iron:      dmg = 5.0f; break;
                case MaterialTier::Diamond:   dmg = 6.0f; break;
                case MaterialTier::Netherite: dmg = 7.0f; break;
                default:                      dmg = 3.0f; break;
            }
        } else if (c.weaponArchetype == WeaponArchetype::Trident) {
            dmg = 8.0f;
        } else if (c.weaponArchetype == WeaponArchetype::Mace) {
            dmg = 6.0f;
        }

        // Bedrock Sharpness = +1.25 per level; Smite/BoA = +2.5 per level against matching mob
        dmg += 1.25f * static_cast<float>(item.getEnchantLevel(EnchantId::Sharpness));
        if (targetIsUndead) {
            dmg += 2.5f * static_cast<float>(item.getEnchantLevel(EnchantId::Smite));
        }
        if (targetIsArthropod) {
            dmg += 2.5f * static_cast<float>(item.getEnchantLevel(EnchantId::BaneOfArthropods));
        }

        if (dmg > bestDamage || (std::fabs(dmg - bestDamage) < 0.001f && slot == snap.player.selectedHotbarSlot)) {
            bestDamage = dmg;
            bestSlot = slot;
        }
    }

    if (bestSlot < 0 || bestSlot == snap.player.selectedHotbarSlot) return std::nullopt;
    return bestSlot;
}

} // namespace smartinv::modules::autotool
