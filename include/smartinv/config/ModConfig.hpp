#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace smartinv::config {

inline constexpr int kCurrentConfigSchemaVersion = 3;

enum class Language : uint8_t {
    English = 0,
    Vietnamese = 1,
};

enum class AutoToolActivationMode : uint8_t {
    OnBreak = 0,
    OnTarget = 1,
    Manual = 2,
};

enum class ToolSelectionMode : uint8_t {
    Smart = 0,
    Fastest = 1,
    Fortune = 2,
    SilkTouch = 3,
    PreserveTools = 4,
};

enum class AutoToolSearchScope : uint8_t {
    HotbarOnly = 0,
    HotbarAndMainInventory = 1,
    HotbarMainAndShulker = 2,
};

struct GeneralConfig {
    bool enabled = true;
    Language language = Language::English;
    bool hudNotifications = true;
    bool debugLogging = false;
};

struct AutoToolConfig {
    bool enabled = true;
    AutoToolActivationMode activationMode = AutoToolActivationMode::OnBreak;
    ToolSelectionMode selectionMode = ToolSelectionMode::Smart;
    AutoToolSearchScope searchScope = AutoToolSearchScope::HotbarMainAndShulker;
    bool switchBack = false;
    int switchBackDelayMs = 5000;
    bool useEmptyHand = false;
    bool protectSword = true;
    bool autoWeapon = false;
};

// Exact IPN-style Auto Refill configuration schema and defaults (Section 16)
struct AutoRefillConfig {
    bool autoRefillEnabled = true;
    bool refillConsumableContainers = true;
    bool refillEmptyBuckets = false; // MUST default to false
    bool toolSaveEnabled = true;
    int toolSaveMinDurability = 10;
    double toolSaveMinPercent = 0.05;
    bool preferSmallestStack = true;
    int refillCooldownTicks = 3;
};

struct ShulkerConfig {
    bool enabled = true;
    bool previewEnabled = true;
    bool openInInventory = true;
    bool searchEnabled = true;
    bool allowAutoToolSearch = true;
    bool showItemMetadata = true;
};

struct AdvancedConfig {
    int transactionTimeoutMs = 2000;
    int switchingCooldownMs = 50;
    uint16_t protectedHotbarMask = 0; // bit i = hotbar slot i protected
    bool diagnosticLogging = false;
};

struct ModConfig {
    int schemaVersion = kCurrentConfigSchemaVersion;
    GeneralConfig general{};
    AutoToolConfig autoTool{};
    AutoRefillConfig autoRefill{};
    ShulkerConfig shulker{};
    AdvancedConfig advanced{};

    void sanitize() noexcept;
    void resetToDefaults() noexcept;

    [[nodiscard]] bool isHotbarSlotProtected(int hotbarSlot) const noexcept {
        if (hotbarSlot < 0 || hotbarSlot >= 9) return false;
        return (advanced.protectedHotbarMask & (1u << hotbarSlot)) != 0;
    }

    [[nodiscard]] std::string toJsonString() const;
    [[nodiscard]] bool fromJsonString(std::string_view jsonText);

    [[nodiscard]] bool saveToFile(const std::filesystem::path& path) const;
    [[nodiscard]] bool loadFromFile(const std::filesystem::path& path);
};

} // namespace smartinv::config
