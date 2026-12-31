#include "smartinv/inventory/ItemClassifier.hpp"

#include <algorithm>
#include <cctype>

namespace smartinv::inventory {

namespace {

bool hasTag(const ItemStackData& item, std::string_view tag) {
    for (const auto& t : item.itemTags) {
        if (t == tag) return true;
    }
    return false;
}

bool endsWith(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

bool contains(std::string_view s, std::string_view needle) {
    return s.find(needle) != std::string_view::npos;
}

std::string_view stripNamespace(std::string_view normalized) {
    if (normalized.starts_with("minecraft:")) return normalized.substr(10);
    if (auto colon = normalized.find(':'); colon != std::string_view::npos) {
        return normalized.substr(colon + 1);
    }
    return normalized;
}

} // namespace

std::string ItemClassifier::normalizeId(std::string_view rawId) {
    std::string out;
    out.reserve(rawId.size() + 10);
    for (char c : rawId) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (out.starts_with("item.")) out.erase(0, 5);
    if (out.starts_with("tile.")) out.erase(0, 5);
    if (out.ends_with(".name")) out.erase(out.size() - 5);
    if (!out.empty() && out.find(':') == std::string::npos) {
        out.insert(0, "minecraft:");
    }
    return out;
}

bool ItemClassifier::isShulkerBoxId(std::string_view normalizedId) {
    auto name = stripNamespace(normalizedId);
    return name == "shulker_box" || name == "undyed_shulker_box" || endsWith(name, "_shulker_box");
}

std::string ItemClassifier::extractShulkerColor(std::string_view normalizedId) {
    auto name = stripNamespace(normalizedId);
    if (name == "shulker_box" || name == "undyed_shulker_box") return "undyed";
    if (endsWith(name, "_shulker_box")) {
        return std::string(name.substr(0, name.size() - 12));
    }
    return "";
}

MaterialTier ItemClassifier::inferMaterialTier(const ItemStackData& item) {
    if (hasTag(item, "minecraft:netherite_tier")) return MaterialTier::Netherite;
    if (hasTag(item, "minecraft:diamond_tier")) return MaterialTier::Diamond;
    if (hasTag(item, "minecraft:iron_tier")) return MaterialTier::Iron;
    if (hasTag(item, "minecraft:copper_tier")) return MaterialTier::Copper;
    if (hasTag(item, "minecraft:golden_tier")) return MaterialTier::Gold;
    if (hasTag(item, "minecraft:stone_tier")) return MaterialTier::Stone;
    if (hasTag(item, "minecraft:wooden_tier")) return MaterialTier::Wood;

    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    if (name.starts_with("netherite_")) return MaterialTier::Netherite;
    if (name.starts_with("diamond_")) return MaterialTier::Diamond;
    if (name.starts_with("iron_")) return MaterialTier::Iron;
    if (name.starts_with("copper_")) return MaterialTier::Copper;
    if (name.starts_with("golden_") || name.starts_with("gold_")) return MaterialTier::Gold;
    if (name.starts_with("stone_")) return MaterialTier::Stone;
    if (name.starts_with("wooden_") || name.starts_with("wood_")) return MaterialTier::Wood;
    return MaterialTier::Other;
}

MiningEnchantClass ItemClassifier::classifyMiningEnchants(const ItemStackData& item) {
    bool hasSilk = item.getEnchantLevel(EnchantId::SilkTouch) > 0;
    bool hasFortune = item.getEnchantLevel(EnchantId::Fortune) > 0;
    if (hasSilk && hasFortune) return MiningEnchantClass::Ambiguous;
    if (hasSilk) return MiningEnchantClass::SilkTouch;
    if (hasFortune) return MiningEnchantClass::Fortune;
    return MiningEnchantClass::NormalOrOther;
}

ToolArchetype ItemClassifier::inferToolArchetype(const ItemStackData& item) {
    if (hasTag(item, "minecraft:is_pickaxe")) return ToolArchetype::Pickaxe;
    if (hasTag(item, "minecraft:is_shovel")) return ToolArchetype::Shovel;
    if (hasTag(item, "minecraft:is_axe")) return ToolArchetype::Axe;
    if (hasTag(item, "minecraft:is_hoe")) return ToolArchetype::Hoe;
    if (hasTag(item, "minecraft:is_shears")) return ToolArchetype::Shears;

    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    if (endsWith(name, "_pickaxe") || name == "pickaxe") return ToolArchetype::Pickaxe;
    if (endsWith(name, "_shovel") || name == "shovel") return ToolArchetype::Shovel;
    if (endsWith(name, "_axe") || name == "axe") return ToolArchetype::Axe;
    if (endsWith(name, "_hoe") || name == "hoe") return ToolArchetype::Hoe;
    if (name == "shears") return ToolArchetype::Shears;
    return ToolArchetype::None;
}

WeaponArchetype ItemClassifier::inferWeaponArchetype(const ItemStackData& item) {
    if (hasTag(item, "minecraft:is_sword")) return WeaponArchetype::Sword;
    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    if (endsWith(name, "_sword") || name == "sword") return WeaponArchetype::Sword;
    if (name == "bow") return WeaponArchetype::Bow;
    if (name == "crossbow") return WeaponArchetype::Crossbow;
    if (name == "trident") return WeaponArchetype::Trident;
    if (name == "mace") return WeaponArchetype::Mace;
    if (name == "shield") return WeaponArchetype::Shield;
    return WeaponArchetype::None;
}

FoodInfo ItemClassifier::inferFoodInfo(const ItemStackData& item) {
    // Prefer runtime food component if populated
    if (item.food.isFood) return item.food;

    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    FoodInfo f{};
    auto set = [&](bool cooked, bool neg, bool gold, float nut, float sat) {
        f.isFood = true;
        f.isCookedOrCrafted = cooked;
        f.hasNegativeEffect = neg;
        f.isPreciousGolden = gold;
        f.nutrition = nut;
        f.saturation = sat;
    };

    // Hard-excluded negative & precious golden foods (Section 19.4)
    if (name == "rotten_flesh") { set(false, true, false, 4.0f, 0.8f); return f; }
    if (name == "spider_eye") { set(false, true, false, 2.0f, 3.2f); return f; }
    if (name == "pufferfish") { set(false, true, false, 1.0f, 0.2f); return f; }
    if (name == "poisonous_potato") { set(false, true, false, 2.0f, 1.2f); return f; }
    if (name == "golden_apple") { set(true, false, true, 4.0f, 9.6f); return f; }
    if (name == "enchanted_golden_apple") { set(true, false, true, 4.0f, 9.6f); return f; }
    if (name == "golden_carrot") { set(true, false, true, 6.0f, 14.4f); return f; }

    // Cooked / crafted foods
    if (name == "cooked_beef" || name == "steak") { set(true, false, false, 8.0f, 12.8f); return f; }
    if (name == "cooked_porkchop") { set(true, false, false, 8.0f, 12.8f); return f; }
    if (name == "cooked_mutton") { set(true, false, false, 6.0f, 9.6f); return f; }
    if (name == "cooked_salmon") { set(true, false, false, 6.0f, 9.6f); return f; }
    if (name == "cooked_chicken") { set(true, false, false, 6.0f, 7.2f); return f; }
    if (name == "cooked_cod") { set(true, false, false, 5.0f, 6.0f); return f; }
    if (name == "cooked_rabbit") { set(true, false, false, 5.0f, 6.0f); return f; }
    if (name == "baked_potato") { set(true, false, false, 5.0f, 6.0f); return f; }
    if (name == "bread") { set(true, false, false, 5.0f, 6.0f); return f; }
    if (name == "pumpkin_pie") { set(true, false, false, 8.0f, 4.8f); return f; }
    if (name == "mushroom_stew" || name == "beetroot_soup") { set(true, false, false, 6.0f, 7.2f); return f; }
    if (name == "rabbit_stew") { set(true, false, false, 10.0f, 12.0f); return f; }
    if (name == "suspicious_stew") { set(true, true, false, 6.0f, 7.2f); return f; }
    if (name == "honey_bottle") { set(true, false, false, 6.0f, 1.2f); return f; }
    if (name == "cookie") { set(true, false, false, 2.0f, 0.4f); return f; }
    if (name == "dried_kelp") { set(true, false, false, 1.0f, 0.6f); return f; }

    // Raw / simple foods
    if (name == "apple") { set(false, false, false, 4.0f, 2.4f); return f; }
    if (name == "carrot") { set(false, false, false, 3.0f, 3.6f); return f; }
    if (name == "melon_slice") { set(false, false, false, 2.0f, 1.2f); return f; }
    if (name == "sweet_berries" || name == "glow_berries") { set(false, false, false, 2.0f, 0.4f); return f; }
    if (name == "beef" || name == "porkchop") { set(false, false, false, 3.0f, 1.8f); return f; }
    if (name == "chicken") { set(false, true, false, 2.0f, 1.2f); return f; }
    if (name == "potato") { set(false, false, false, 1.0f, 0.6f); return f; }
    if (name == "beetroot") { set(false, false, false, 1.0f, 1.2f); return f; }

    return f;
}

PotionInfo ItemClassifier::inferPotionInfo(const ItemStackData& item) {
    if (item.potion.isPotionOrTipped) return item.potion;
    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    PotionInfo p{};
    if (name == "potion") {
        p.isPotionOrTipped = true;
        p.form = PotionForm::Regular;
    } else if (name == "splash_potion") {
        p.isPotionOrTipped = true;
        p.form = PotionForm::Splash;
    } else if (name == "lingering_potion") {
        p.isPotionOrTipped = true;
        p.form = PotionForm::Lingering;
    } else if (name == "tipped_arrow" || (name == "arrow" && item.auxValue > 0)) {
        p.isPotionOrTipped = true;
        p.form = PotionForm::TippedArrow;
    }
    if (p.isPotionOrTipped && p.primaryEffect.empty()) {
        p.primaryEffect = "aux_" + std::to_string(item.auxValue);
    }
    return p;
}

BucketInfo ItemClassifier::inferBucketInfo(const ItemStackData& item) {
    if (item.bucket.isBucket) return item.bucket;
    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    BucketInfo b{};
    if (name == "bucket") {
        b.isBucket = true;
        b.isEmpty = true;
    } else if (name == "water_bucket") {
        b.isBucket = true;
        b.fluidType = "water";
    } else if (name == "lava_bucket") {
        b.isBucket = true;
        b.fluidType = "lava";
    } else if (name == "milk_bucket") {
        b.isBucket = true;
        b.fluidType = "milk";
    } else if (name == "powder_snow_bucket") {
        b.isBucket = true;
        b.fluidType = "powder_snow";
    } else if (endsWith(name, "_bucket")) {
        b.isBucket = true;
        b.fluidType = "water";
        b.mobType = std::string(name.substr(0, name.size() - 7));
    }
    return b;
}

bool ItemClassifier::isBedrockOffhandAllowed(const ItemStackData& item) {
    if (item.offhandAllowed) return true;
    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);
    // Bedrock Edition allows only specific items in Offhand (Section 23)
    return name == "shield" ||
           name == "totem_of_undying" ||
           name == "arrow" ||
           name == "tipped_arrow" ||
           name == "firework_rocket" ||
           name == "nautilus_shell" ||
           name == "filled_map" ||
           name == "map" ||
           name == "empty_map";
}

bool ItemClassifier::isToolSaveEligible(const ItemStackData& item) {
    if (item.isEmpty() || !item.hasDurability()) return false;
    auto tool = inferToolArchetype(item);
    auto weapon = inferWeaponArchetype(item);
    if (tool == ToolArchetype::None && weapon == WeaponArchetype::None) return false;
    // Section 17.4: Tool Save applies ONLY if enchanted OR maxDurability >= 200
    return item.isEnchanted() || item.maxDurability >= 200;
}

bool ItemClassifier::isBelowToolSaveThreshold(
    const ItemStackData& item, int minDurability, double minPercent) noexcept {
    if (item.isEmpty() || !item.hasDurability()) return false;
    const int32_t rem = item.remainingDurability();
    const double ratio = item.remainingDurabilityRatio();
    return rem <= minDurability || ratio <= minPercent;
}

ClassifiedItem ItemClassifier::classify(const ItemStackData& item) {
    ClassifiedItem c{};
    if (item.isEmpty()) return c;

    const std::string norm = normalizeId(item.itemId);
    const std::string_view name = stripNamespace(norm);

    c.materialTier = inferMaterialTier(item);
    c.miningEnchantClass = classifyMiningEnchants(item);
    c.toolArchetype = inferToolArchetype(item);
    c.weaponArchetype = inferWeaponArchetype(item);
    c.isDurableEquipment = item.hasDurability() && (c.toolArchetype != ToolArchetype::None || c.weaponArchetype != WeaponArchetype::None);
    c.isStackable = item.maxStackSize > 1 && !item.hasDurability();
    c.offhandAllowedByBedrock = isBedrockOffhandAllowed(item);

    if (item.isShulker || isShulkerBoxId(norm)) {
        c.category = ItemCategory::ShulkerBox;
        c.isStackable = false;
        return c;
    }

    if (name == "glass_bottle" || name == "bowl") {
        c.category = ItemCategory::EmptyContainer;
        c.isEmptyContainer = true;
        return c;
    }

    auto bucket = inferBucketInfo(item);
    if (bucket.isBucket) {
        if (bucket.isEmpty) {
            c.category = ItemCategory::EmptyContainer;
            c.isEmptyContainer = true;
        } else {
            c.category = ItemCategory::Bucket;
            c.isConsumableLeavingContainer = true;
            c.emptyContainerResultId = "minecraft:bucket";
        }
        return c;
    }

    auto potion = inferPotionInfo(item);
    if (potion.isPotionOrTipped) {
        if (potion.form == PotionForm::TippedArrow) {
            c.category = ItemCategory::TippedArrow;
        } else {
            c.category = ItemCategory::Potion;
            if (potion.form == PotionForm::Regular) {
                c.isConsumableLeavingContainer = true;
                c.emptyContainerResultId = "minecraft:glass_bottle";
            }
        }
        return c;
    }

    if (c.toolArchetype != ToolArchetype::None) {
        c.category = ItemCategory::Tool;
        return c;
    }

    if (c.weaponArchetype == WeaponArchetype::Shield) {
        c.category = ItemCategory::Shield;
        return c;
    }

    if (c.weaponArchetype != WeaponArchetype::None) {
        c.category = ItemCategory::Weapon;
        return c;
    }

    if (endsWith(name, "_helmet") || endsWith(name, "_chestplate") ||
        endsWith(name, "_leggings") || endsWith(name, "_boots") || name == "elytra") {
        c.category = ItemCategory::Armor;
        c.isStackable = false;
        return c;
    }

    auto food = inferFoodInfo(item);
    if (food.isFood) {
        c.category = ItemCategory::Food;
        if (name == "honey_bottle") {
            c.isConsumableLeavingContainer = true;
            c.emptyContainerResultId = "minecraft:glass_bottle";
        } else if (endsWith(name, "_stew") || endsWith(name, "_soup")) {
            c.isConsumableLeavingContainer = true;
            c.emptyContainerResultId = "minecraft:bowl";
        }
        return c;
    }

    if (name == "ender_pearl" || name == "firework_rocket" || name == "egg" ||
        name == "snowball" || name == "torch" || name == "soul_torch" ||
        name == "arrow" || endsWith(name, "_seeds") || name == "wheat_seeds" ||
        name == "bone_meal" || name == "experience_bottle") {
        c.category = ItemCategory::ConsumableUtility;
        return c;
    }

    if (name == "redstone" || name == "repeater" || name == "comparator" ||
        name == "observer" || name == "piston" || name == "sticky_piston" ||
        name == "hopper" || name == "dropper" || name == "dispenser" ||
        name == "lever" || endsWith(name, "_button") || endsWith(name, "_pressure_plate") ||
        name == "redstone_torch" || name == "redstone_lamp" || name == "redstone_block") {
        c.category = ItemCategory::Redstone;
        return c;
    }

    // Default stackable items treated as building blocks
    c.category = ItemCategory::BuildingBlock;
    return c;
}

} // namespace smartinv::inventory
