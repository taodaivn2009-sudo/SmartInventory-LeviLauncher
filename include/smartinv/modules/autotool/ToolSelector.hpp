#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/modules/autotool/BlockClassifier.hpp"
#include "smartinv/sdk/BlockAdapter.hpp"

#include <optional>
#include <string>

namespace smartinv::modules::autotool {

struct ToolCandidateScore {
    int slot = -1;
    bool canHarvest = false;
    float effectiveSpeed = 1.0f;
    bool hasPreferredEnchant = false;
    int enchantBonus = 0;
    double remainingDurabilityRatio = 1.0;
    int32_t remainingDurability = 0;
    inventory::MaterialTier tier = inventory::MaterialTier::Other;
    bool isCurrentlyHeld = false;
};

struct ToolSelectionResult {
    bool shouldSwitch = false;
    int targetSlot = -1;
    bool foundInMainInventory = false;
    bool foundInShulker = false;
    int shulkerSlot = -1;
    std::string shulkerName;
    std::string reason;
};

class ToolSelector {
public:
    [[nodiscard]] static bool canItemHarvestBlock(
        const inventory::ItemStackData& item,
        const BlockToolPreference& pref);

    [[nodiscard]] static float estimateEffectiveBreakSpeed(
        const inventory::ItemStackData& item,
        const BlockToolPreference& pref,
        const sdk::BlockContext& block,
        const inventory::PlayerStateSnapshot& player);

    [[nodiscard]] static ToolSelectionResult selectBestTool(
        const config::AutoToolConfig& cfg,
        const config::AutoRefillConfig& refillCfg,
        const inventory::InventorySnapshot& snap,
        const sdk::BlockContext& block,
        const BlockToolPreference& pref);

    [[nodiscard]] static std::optional<int> selectBestWeapon(
        const config::AutoToolConfig& cfg,
        const config::AutoRefillConfig& refillCfg,
        const inventory::InventorySnapshot& snap,
        bool targetIsUndead,
        bool targetIsArthropod);
};

} // namespace smartinv::modules::autotool
