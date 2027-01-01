#include "smartinv/config/ModConfig.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace smartinv::config {

void ModConfig::resetToDefaults() noexcept {
    *this = ModConfig{};
}

void ModConfig::sanitize() noexcept {
    if (schemaVersion < 1) {
        schemaVersion = kCurrentConfigSchemaVersion;
    }

    // Only OnBreak (0) and Manual (2) are active; disable OnTarget (1) so looking at a block never switches tools
    if (autoTool.activationMode == AutoToolActivationMode::OnTarget) {
        autoTool.activationMode = AutoToolActivationMode::OnBreak;
    }
    autoTool.switchBackDelayMs = std::clamp(autoTool.switchBackDelayMs, 0, 10000);

    // Auto Refill bounds
    autoRefill.toolSaveMinDurability = std::clamp(autoRefill.toolSaveMinDurability, 1, 500);
    if (!std::isfinite(autoRefill.toolSaveMinPercent)) {
        autoRefill.toolSaveMinPercent = 0.05;
    }
    autoRefill.toolSaveMinPercent = std::clamp(autoRefill.toolSaveMinPercent, 0.01, 0.50);
    autoRefill.refillCooldownTicks = std::clamp(autoRefill.refillCooldownTicks, 0, 40);

    // Advanced bounds
    advanced.transactionTimeoutMs = std::clamp(advanced.transactionTimeoutMs, 250, 10000);
    advanced.switchingCooldownMs = std::clamp(advanced.switchingCooldownMs, 0, 2000);
    advanced.protectedHotbarMask &= 0x01FFu; // 9 hotbar slots
}

std::string ModConfig::toJsonString() const {
    nlohmann::json j;
    j["schemaVersion"] = schemaVersion;

    j["general"] = {
        {"enabled", general.enabled},
        {"language", general.language == Language::Vietnamese ? "vi_VN" : "en_US"},
        {"hudNotifications", general.hudNotifications},
        {"debugLogging", general.debugLogging},
    };

    j["autoTool"] = {
        {"enabled", autoTool.enabled},
        {"activationMode", static_cast<int>(autoTool.activationMode)},
        {"selectionMode", static_cast<int>(autoTool.selectionMode)},
        {"searchScope", static_cast<int>(autoTool.searchScope)},
        {"switchBack", autoTool.switchBack},
        {"switchBackDelayMs", autoTool.switchBackDelayMs},
        {"useEmptyHand", autoTool.useEmptyHand},
        {"protectSword", autoTool.protectSword},
        {"autoWeapon", autoTool.autoWeapon},
    };

    // Exact Section 16 keys and default values
    j["autoRefill"] = {
        {"autoRefillEnabled", autoRefill.autoRefillEnabled},
        {"refillConsumableContainers", autoRefill.refillConsumableContainers},
        {"refillEmptyBuckets", autoRefill.refillEmptyBuckets},
        {"toolSaveEnabled", autoRefill.toolSaveEnabled},
        {"toolSaveMinDurability", autoRefill.toolSaveMinDurability},
        {"toolSaveMinPercent", autoRefill.toolSaveMinPercent},
        {"preferSmallestStack", autoRefill.preferSmallestStack},
        {"refillCooldownTicks", autoRefill.refillCooldownTicks},
    };

    j["shulker"] = {
        {"enabled", shulker.enabled},
        {"previewEnabled", shulker.previewEnabled},
        {"openInInventory", shulker.openInInventory},
        {"searchEnabled", shulker.searchEnabled},
        {"allowAutoToolSearch", shulker.allowAutoToolSearch},
        {"showItemMetadata", shulker.showItemMetadata},
    };

    j["advanced"] = {
        {"transactionTimeoutMs", advanced.transactionTimeoutMs},
        {"switchingCooldownMs", advanced.switchingCooldownMs},
        {"protectedHotbarMask", advanced.protectedHotbarMask},
        {"diagnosticLogging", advanced.diagnosticLogging},
    };

    return j.dump(2);
}

bool ModConfig::fromJsonString(std::string_view jsonText) {
    auto parsed = nlohmann::json::parse(jsonText.begin(), jsonText.end(), nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        resetToDefaults();
        return false;
    }

    ModConfig next{};

    if (parsed.contains("schemaVersion") && parsed["schemaVersion"].is_number_integer()) {
        next.schemaVersion = parsed["schemaVersion"].get<int>();
    }

    auto readBool = [](const nlohmann::json& obj, const char* key, bool& dst) {
        if (obj.contains(key) && obj[key].is_boolean()) dst = obj[key].get<bool>();
    };
    auto readInt = [](const nlohmann::json& obj, const char* key, int& dst) {
        if (obj.contains(key) && obj[key].is_number_integer()) dst = obj[key].get<int>();
    };
    auto readDouble = [](const nlohmann::json& obj, const char* key, double& dst) {
        if (obj.contains(key) && obj[key].is_number()) dst = obj[key].get<double>();
    };

    if (parsed.contains("general") && parsed["general"].is_object()) {
        const auto& g = parsed["general"];
        readBool(g, "enabled", next.general.enabled);
        readBool(g, "hudNotifications", next.general.hudNotifications);
        readBool(g, "debugLogging", next.general.debugLogging);
        if (g.contains("language") && g["language"].is_string()) {
            const auto lang = g["language"].get<std::string>();
            next.general.language = (lang == "vi" || lang == "vi_VN") ? Language::Vietnamese : Language::English;
        }
    }

    if (parsed.contains("autoTool") && parsed["autoTool"].is_object()) {
        const auto& at = parsed["autoTool"];
        readBool(at, "enabled", next.autoTool.enabled);
        int act = static_cast<int>(next.autoTool.activationMode);
        readInt(at, "activationMode", act);
        next.autoTool.activationMode = static_cast<AutoToolActivationMode>(std::clamp(act, 0, 2));
        int sel = static_cast<int>(next.autoTool.selectionMode);
        readInt(at, "selectionMode", sel);
        next.autoTool.selectionMode = static_cast<ToolSelectionMode>(std::clamp(sel, 0, 4));
        int scope = static_cast<int>(next.autoTool.searchScope);
        readInt(at, "searchScope", scope);
        next.autoTool.searchScope = static_cast<AutoToolSearchScope>(std::clamp(scope, 0, 2));
        readBool(at, "switchBack", next.autoTool.switchBack);
        readInt(at, "switchBackDelayMs", next.autoTool.switchBackDelayMs);
        readBool(at, "useEmptyHand", next.autoTool.useEmptyHand);
        readBool(at, "protectSword", next.autoTool.protectSword);
        readBool(at, "autoWeapon", next.autoTool.autoWeapon);
    }

    // Support both nested "autoRefill" and top-level Section 16 keys for migration/flexibility
    const nlohmann::json& ar = (parsed.contains("autoRefill") && parsed["autoRefill"].is_object())
        ? parsed["autoRefill"]
        : parsed;
    readBool(ar, "autoRefillEnabled", next.autoRefill.autoRefillEnabled);
    readBool(ar, "refillConsumableContainers", next.autoRefill.refillConsumableContainers);
    readBool(ar, "refillEmptyBuckets", next.autoRefill.refillEmptyBuckets);
    readBool(ar, "toolSaveEnabled", next.autoRefill.toolSaveEnabled);
    readInt(ar, "toolSaveMinDurability", next.autoRefill.toolSaveMinDurability);
    readDouble(ar, "toolSaveMinPercent", next.autoRefill.toolSaveMinPercent);
    readBool(ar, "preferSmallestStack", next.autoRefill.preferSmallestStack);
    readInt(ar, "refillCooldownTicks", next.autoRefill.refillCooldownTicks);

    if (parsed.contains("shulker") && parsed["shulker"].is_object()) {
        const auto& sh = parsed["shulker"];
        readBool(sh, "enabled", next.shulker.enabled);
        readBool(sh, "previewEnabled", next.shulker.previewEnabled);
        readBool(sh, "openInInventory", next.shulker.openInInventory);
        readBool(sh, "searchEnabled", next.shulker.searchEnabled);
        readBool(sh, "allowAutoToolSearch", next.shulker.allowAutoToolSearch);
        readBool(sh, "showItemMetadata", next.shulker.showItemMetadata);
    }

    if (parsed.contains("advanced") && parsed["advanced"].is_object()) {
        const auto& adv = parsed["advanced"];
        readInt(adv, "transactionTimeoutMs", next.advanced.transactionTimeoutMs);
        readInt(adv, "switchingCooldownMs", next.advanced.switchingCooldownMs);
        int mask = next.advanced.protectedHotbarMask;
        readInt(adv, "protectedHotbarMask", mask);
        next.advanced.protectedHotbarMask = static_cast<uint16_t>(std::clamp(mask, 0, 511));
        readBool(adv, "diagnosticLogging", next.advanced.diagnosticLogging);
    }

    // Schema migration:
    // v1 -> v2: upgrade default searchScope from HotbarOnly (0) to HotbarMainAndShulker (2).
    // v2 -> v3: disable switchBack by default (stay on selected tool) and disable OnTarget mode.
    if (next.schemaVersion < 2 && next.autoTool.searchScope == AutoToolSearchScope::HotbarOnly) {
        next.autoTool.searchScope = AutoToolSearchScope::HotbarMainAndShulker;
    }
    if (next.schemaVersion < 3) {
        next.autoTool.switchBack = false;
        if (next.autoTool.activationMode == AutoToolActivationMode::OnTarget) {
            next.autoTool.activationMode = AutoToolActivationMode::OnBreak;
        }
    }
    next.schemaVersion = kCurrentConfigSchemaVersion;
    next.sanitize();
    *this = next;
    return true;
}

bool ModConfig::saveToFile(const std::filesystem::path& path) const {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << toJsonString() << '\n';
    return static_cast<bool>(out);
}

bool ModConfig::loadFromFile(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) {
        resetToDefaults();
        return false;
    }
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return fromJsonString(content);
}

} // namespace smartinv::config
