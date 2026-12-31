#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace smartinv::inventory {

// Bedrock Edition enchantment IDs (verified from Bedrock Enchant::Type)
enum class EnchantId : int16_t {
    Protection = 0,
    FireProtection = 1,
    FeatherFalling = 2,
    BlastProtection = 3,
    ProjectileProtection = 4,
    Thorns = 5,
    Respiration = 6,
    DepthStrider = 7,
    AquaAffinity = 8,
    Sharpness = 9,
    Smite = 10,
    BaneOfArthropods = 11,
    Knockback = 12,
    FireAspect = 13,
    Looting = 14,
    Efficiency = 15,
    SilkTouch = 16,
    Unbreaking = 17,
    Fortune = 18,
    Power = 19,
    Punch = 20,
    Flame = 21,
    Infinity = 22,
    LuckOfTheSea = 23,
    Lure = 24,
    FrostWalker = 25,
    Mending = 26,
    CurseOfBinding = 27,
    CurseOfVanishing = 28,
    Impaling = 29,
    Riptide = 30,
    Loyalty = 31,
    Channeling = 32,
    Multishot = 33,
    Piercing = 34,
    QuickCharge = 35,
    SoulSpeed = 36,
    SwiftSneak = 37,
    WindBurst = 38,
    Density = 39,
    Breach = 40,
    Unknown = -1,
};

struct Enchantment {
    EnchantId id = EnchantId::Unknown;
    int16_t level = 0;

    bool operator==(const Enchantment&) const = default;
};

enum class ItemCategory : uint8_t {
    Unknown = 0,
    BuildingBlock,
    Redstone,
    Tool,
    Weapon,
    Shield,
    Food,
    Potion,
    TippedArrow,
    Bucket,
    EmptyContainer,
    ConsumableUtility,
    ShulkerBox,
    Armor,
};

enum class ToolArchetype : uint8_t {
    None = 0,
    Pickaxe,
    Shovel,
    Axe,
    Hoe,
    Shears,
};

enum class WeaponArchetype : uint8_t {
    None = 0,
    Sword,
    Bow,
    Crossbow,
    Trident,
    Mace,
    Shield,
};

enum class MiningEnchantClass : uint8_t {
    NormalOrOther = 0,
    SilkTouch,
    Fortune,
    Ambiguous, // Unusual conflicting combination (e.g. both Silk Touch and Fortune)
};

// Material Tier descending order for Auto Refill Tier 4 (Section 20.3)
// Higher enum value = higher tier
enum class MaterialTier : uint8_t {
    Other = 0,
    Wood = 1,
    Stone = 2,
    Gold = 3,
    Copper = 4, // Forward-compatible if present
    Iron = 5,
    Diamond = 6,
    Netherite = 7,
};

enum class PotionForm : uint8_t {
    None = 0,
    Regular,
    Splash,
    Lingering,
    TippedArrow,
};

struct FoodInfo {
    bool isFood = false;
    bool isCookedOrCrafted = false;
    bool hasNegativeEffect = false;
    bool isPreciousGolden = false;
    float nutrition = 0.0f;
    float saturation = 0.0f;

    [[nodiscard]] float totalValue() const noexcept {
        return nutrition + saturation;
    }
};

struct PotionInfo {
    bool isPotionOrTipped = false;
    PotionForm form = PotionForm::None;
    std::string primaryEffect;
    int amplifier = 0;
    bool hasMultipleEffects = false;
    std::string customEffectHash;
};

struct BucketInfo {
    bool isBucket = false;
    bool isEmpty = false;
    std::string fluidType;   // water, lava, milk, powder_snow
    std::string mobType;     // cod, salmon, tropical_fish, pufferfish, axolotl, tadpole
    std::string contentData; // extra NBT data if any
};

struct ItemStackData {
    int16_t numericId = 0;
    std::string itemId;       // normalized e.g. "minecraft:diamond_pickaxe"
    std::string customName;   // renamed via anvil
    uint8_t count = 0;
    uint8_t maxStackSize = 64;
    int16_t auxValue = 0;     // metadata/variant/potion aux in Bedrock
    int32_t damage = 0;
    int32_t maxDurability = 0;
    bool valid = false;
    bool offhandAllowed = false;

    std::vector<Enchantment> enchantments;
    std::vector<std::string> itemTags;

    // Optional functional metadata
    FoodInfo food{};
    PotionInfo potion{};
    BucketInfo bucket{};
    int fireworkFlightDuration = 0;
    std::string blockVariantKey; // color/wood/shape/state distinguishing placed block
    std::string extraDataKey;    // arrow type, custom NBT hash, etc.

    // Shulker metadata if item is a shulker box
    bool isShulker = false;
    bool hasShulkerData = false;
    std::string shulkerColor;
    std::string shulkerDataHash;

    [[nodiscard]] bool isEmpty() const noexcept {
        return !valid || count == 0 || itemId.empty();
    }

    [[nodiscard]] bool hasDurability() const noexcept {
        return maxDurability > 0;
    }

    [[nodiscard]] int32_t remainingDurability() const noexcept {
        if (maxDurability <= 0) return 0;
        int32_t rem = maxDurability - damage;
        return rem > 0 ? rem : 0;
    }

    [[nodiscard]] double remainingDurabilityRatio() const noexcept {
        if (maxDurability <= 0) return 1.0;
        return static_cast<double>(remainingDurability()) / static_cast<double>(maxDurability);
    }

    [[nodiscard]] bool isEnchanted() const noexcept {
        return !enchantments.empty();
    }

    [[nodiscard]] int getEnchantLevel(EnchantId id) const noexcept {
        for (const auto& e : enchantments) {
            if (e.id == id) return e.level;
        }
        return 0;
    }

    [[nodiscard]] int totalEnchantmentLevel() const noexcept {
        int total = 0;
        for (const auto& e : enchantments) {
            if (e.level > 0) total += e.level;
        }
        return total;
    }
};

enum class HandType : uint8_t {
    Mainhand = 0,
    Offhand = 1,
};

// Logical slot index conventions:
// 0..8   : Hotbar
// 9..35  : Main Inventory (27 slots)
// -1     : Offhand
// -2     : Cursor
inline constexpr int kHotbarBegin = 0;
inline constexpr int kHotbarEnd = 9;
inline constexpr int kMainInvBegin = 9;
inline constexpr int kMainInvEnd = 36;
inline constexpr int kTotalPlayerSlots = 36;
inline constexpr int kOffhandSlotIndex = -1;
inline constexpr int kCursorSlotIndex = -2;

inline constexpr bool isHotbarSlot(int slot) noexcept {
    return slot >= kHotbarBegin && slot < kHotbarEnd;
}

inline constexpr bool isMainInventorySlot(int slot) noexcept {
    return slot >= kMainInvBegin && slot < kMainInvEnd;
}

} // namespace smartinv::inventory
