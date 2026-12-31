#pragma once

#include "smartinv/inventory/ItemTypes.hpp"

#include <string>
#include <string_view>

namespace smartinv::inventory {

struct ClassifiedItem {
    ItemCategory category = ItemCategory::Unknown;
    ToolArchetype toolArchetype = ToolArchetype::None;
    WeaponArchetype weaponArchetype = WeaponArchetype::None;
    MiningEnchantClass miningEnchantClass = MiningEnchantClass::NormalOrOther;
    MaterialTier materialTier = MaterialTier::Other;
    bool isEmptyContainer = false;
    bool isConsumableLeavingContainer = false;
    std::string emptyContainerResultId; // e.g. "minecraft:glass_bottle", "minecraft:bowl", "minecraft:bucket"
    bool isDurableEquipment = false;
    bool isStackable = true;
    bool offhandAllowedByBedrock = false;
};

class ItemClassifier {
public:
    static std::string normalizeId(std::string_view rawId);

    [[nodiscard]] static ClassifiedItem classify(const ItemStackData& item);
    [[nodiscard]] static MaterialTier inferMaterialTier(const ItemStackData& item);
    [[nodiscard]] static MiningEnchantClass classifyMiningEnchants(const ItemStackData& item);
    [[nodiscard]] static ToolArchetype inferToolArchetype(const ItemStackData& item);
    [[nodiscard]] static WeaponArchetype inferWeaponArchetype(const ItemStackData& item);
    [[nodiscard]] static FoodInfo inferFoodInfo(const ItemStackData& item);
    [[nodiscard]] static PotionInfo inferPotionInfo(const ItemStackData& item);
    [[nodiscard]] static BucketInfo inferBucketInfo(const ItemStackData& item);
    [[nodiscard]] static bool isBedrockOffhandAllowed(const ItemStackData& item);
    [[nodiscard]] static bool isShulkerBoxId(std::string_view normalizedId);
    [[nodiscard]] static std::string extractShulkerColor(std::string_view normalizedId);
    [[nodiscard]] static bool isToolSaveEligible(const ItemStackData& item);
    [[nodiscard]] static bool isBelowToolSaveThreshold(
        const ItemStackData& item, int minDurability, double minPercent) noexcept;
};

} // namespace smartinv::inventory
