#include "smartinv/ui/ModMenuIntegration.hpp"

#include "smartinv/localization/Localization.hpp"
#include "smartinv/utils/Logger.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <pl/ModMenu.hpp>
#endif

namespace smartinv::ui {

namespace {

bool parseBool(std::string_view v) noexcept {
    return v == "true" || v == "1";
}

int parseInt(std::string_view v, int fallback) noexcept {
    int out = fallback;
    auto res = std::from_chars(v.data(), v.data() + v.size(), out);
    if (res.ec == std::errc{} && res.ptr == v.data() + v.size()) {
        return out;
    }
    // LeviLauncher SliderInt may serialize values as decimal strings (e.g. "2.000000")
    std::string tmp(v);
    char* end = nullptr;
    double d = std::strtod(tmp.c_str(), &end);
    if (end && end != tmp.c_str() && std::isfinite(d)) {
        return static_cast<int>(std::lround(d));
    }
    return fallback;
}

double parseDouble(std::string_view v, double fallback) noexcept {
    std::string tmp(v);
    char* end = nullptr;
    double d = std::strtod(tmp.c_str(), &end);
    return (end && *end == '\0' && std::isfinite(d)) ? d : fallback;
}

} // namespace

bool ModMenuIntegration::registerModules(
    const std::string& modId,
    const std::filesystem::path& configDir,
    config::ModConfig& config,
    const sdk::RuntimeCapabilities& caps,
    ConfigChangedCallback onConfigChanged,
    ManualTriggerCallback onManualAutoTool) {
#if defined(SMARTINV_PRELOADER_ENABLED)
    using namespace pl::modmenu;
    const auto cfgFile = configDir / "config.json";

    auto saveAndNotify = [&, cfgFile, onConfigChanged]() {
        config.sanitize();
        localization::Localization::instance().setLanguage(config.general.language);
        utils::Logger::setDebugEnabled(config.general.debugLogging || config.advanced.diagnosticLogging);
        (void)config.saveToFile(cfgFile);
        if (onConfigChanged) onConfigChanged(config);
    };

    // 1. General & Advanced Module
    {
        ModuleBuilder b("smartinv.general", "Smart Inventory — General");
        b.modId(modId)
            .description(std::string(localization::tr("mod.desc")))
            .defaultEnabled(config.general.enabled)
            .config("language", std::string(localization::tr("general.language")),
                    ConfigType::SliderInt, config.general.language == config::Language::Vietnamese ? "1" : "0", "0", "1")
            .config("hudNotifications", std::string(localization::tr("general.hud")),
                    ConfigType::Toggle, config.general.hudNotifications ? "true" : "false")
            .config("debugLogging", std::string(localization::tr("general.debug")),
                    ConfigType::Toggle, config.general.debugLogging ? "true" : "false")
            .config("transactionTimeoutMs", std::string(localization::tr("advanced.timeout")),
                    ConfigType::SliderInt, std::to_string(config.advanced.transactionTimeoutMs), "250", "10000")
            .config("switchingCooldownMs", std::string(localization::tr("advanced.switch_cooldown")),
                    ConfigType::SliderInt, std::to_string(config.advanced.switchingCooldownMs), "0", "2000")
            .config("protectedHotbarMask", std::string(localization::tr("advanced.protected_slots")),
                    ConfigType::SliderInt, std::to_string(config.advanced.protectedHotbarMask), "0", "511")
            .config("diagnosticLogging", std::string(localization::tr("advanced.diagnostic")),
                    ConfigType::Toggle, config.advanced.diagnosticLogging ? "true" : "false")
            .config("compatInfo", std::string(localization::tr("advanced.compat")),
                    ConfigType::Text, caps.summary())
            .config("resetSettings", std::string(localization::tr("general.reset")),
                    ConfigType::Button, "Reset")
            .onToggle([&, saveAndNotify](std::string_view, bool on) {
                config.general.enabled = on;
                saveAndNotify();
            })
            .onConfigChanged([&, saveAndNotify](std::string_view, std::string_view key, std::string_view val) {
                if (key == "language") {
                    config.general.language = parseInt(val, 0) == 1 ? config::Language::Vietnamese : config::Language::English;
                } else if (key == "hudNotifications") {
                    config.general.hudNotifications = parseBool(val);
                } else if (key == "debugLogging") {
                    config.general.debugLogging = parseBool(val);
                } else if (key == "transactionTimeoutMs") {
                    config.advanced.transactionTimeoutMs = parseInt(val, 2000);
                } else if (key == "switchingCooldownMs") {
                    config.advanced.switchingCooldownMs = parseInt(val, 50);
                } else if (key == "protectedHotbarMask") {
                    config.advanced.protectedHotbarMask = static_cast<uint16_t>(std::clamp(parseInt(val, 0), 0, 511));
                } else if (key == "diagnosticLogging") {
                    config.advanced.diagnosticLogging = parseBool(val);
                } else if (key == "resetSettings") {
                    config.resetToDefaults();
                }
                saveAndNotify();
            });
        if (!b.registerModule()) return false;
    }

    // 2. Smart Auto Tool Module
    {
        std::string desc = caps.canSelectHotbarSlot
            ? "Automatically switches to the optimal mining tool."
            : "Hotbar switching symbol unverified for MC 1.26.71.1 runtime (Read-Only / Diagnostic mode).";
        ModuleBuilder b("smartinv.autotool", "Smart Auto Tool");
        b.modId(modId)
            .description(desc)
            .defaultEnabled(config.autoTool.enabled && caps.canSelectHotbarSlot)
            .config("activationMode", std::string(localization::tr("autotool.activation")),
                    ConfigType::SliderInt, std::to_string(static_cast<int>(config.autoTool.activationMode)), "0", "2")
            .config("selectionMode", std::string(localization::tr("autotool.selection")),
                    ConfigType::SliderInt, std::to_string(static_cast<int>(config.autoTool.selectionMode)), "0", "4")
            .config("searchScope", std::string(localization::tr("autotool.scope")),
                    ConfigType::SliderInt, std::to_string(static_cast<int>(config.autoTool.searchScope)), "0", "2")
            .config("switchBack", std::string(localization::tr("autotool.switchback")),
                    ConfigType::Toggle, config.autoTool.switchBack ? "true" : "false")
            .config("switchBackDelayMs", std::string(localization::tr("autotool.switchback_delay")),
                    ConfigType::SliderInt, std::to_string(config.autoTool.switchBackDelayMs), "0", "10000")
            .config("useEmptyHand", std::string(localization::tr("autotool.empty_hand")),
                    ConfigType::Toggle, config.autoTool.useEmptyHand ? "true" : "false")
            .config("protectSword", std::string(localization::tr("autotool.protect_sword")),
                    ConfigType::Toggle, config.autoTool.protectSword ? "true" : "false")
            .config("autoWeapon", std::string(localization::tr("autotool.auto_weapon")),
                    ConfigType::Toggle, config.autoTool.autoWeapon ? "true" : "false")
            .onToggle([&, saveAndNotify](std::string_view, bool on) {
                config.autoTool.enabled = on;
                saveAndNotify();
            })
            .onConfigChanged([&, saveAndNotify](std::string_view, std::string_view key, std::string_view val) {
                if (key == "activationMode") {
                    config.autoTool.activationMode = static_cast<config::AutoToolActivationMode>(std::clamp(parseInt(val, 0), 0, 2));
                } else if (key == "selectionMode") {
                    config.autoTool.selectionMode = static_cast<config::ToolSelectionMode>(std::clamp(parseInt(val, 0), 0, 4));
                } else if (key == "searchScope") {
                    config.autoTool.searchScope = static_cast<config::AutoToolSearchScope>(std::clamp(parseInt(val, 0), 0, 2));
                } else if (key == "switchBack") {
                    config.autoTool.switchBack = parseBool(val);
                } else if (key == "switchBackDelayMs") {
                    config.autoTool.switchBackDelayMs = parseInt(val, 5000);
                } else if (key == "useEmptyHand") {
                    config.autoTool.useEmptyHand = parseBool(val);
                } else if (key == "protectSword") {
                    config.autoTool.protectSword = parseBool(val);
                } else if (key == "autoWeapon") {
                    config.autoTool.autoWeapon = parseBool(val);
                }
                saveAndNotify();
            });
        (void)b.registerModule();
    }

    // 3. Smart Auto Refill Module (IPN 5-Tier)
    {
        std::string desc = caps.canExecuteGameplaySlotTransaction
            ? "IPN-style 5-Tier Auto Refill (Mainhand & Offhand from Main Inventory 9-35, Singleplayer / LAN Host)."
            : "Gameplay slot-swap transaction unverified for MC 1.26.71.1 runtime (Safe Guarded mode).";
        ModuleBuilder b("smartinv.autorefill", "Smart Auto Refill");
        b.modId(modId)
            .description(desc)
            .defaultEnabled(config.autoRefill.autoRefillEnabled && caps.canExecuteGameplaySlotTransaction)
            .config("refillConsumableContainers", std::string(localization::tr("autorefill.containers")),
                    ConfigType::Toggle, config.autoRefill.refillConsumableContainers ? "true" : "false")
            .config("refillEmptyBuckets", std::string(localization::tr("autorefill.buckets")),
                    ConfigType::Toggle, config.autoRefill.refillEmptyBuckets ? "true" : "false")
            .config("toolSaveEnabled", std::string(localization::tr("autorefill.toolsave")),
                    ConfigType::Toggle, config.autoRefill.toolSaveEnabled ? "true" : "false")
            .config("toolSaveMinDurability", std::string(localization::tr("autorefill.min_durability")),
                    ConfigType::SliderInt, std::to_string(config.autoRefill.toolSaveMinDurability), "1", "100")
            .config("toolSaveMinPercent", std::string(localization::tr("autorefill.min_percent")),
                    ConfigType::SliderInt, std::to_string(static_cast<int>(std::lround(config.autoRefill.toolSaveMinPercent * 100.0))), "1", "50")
            .config("preferSmallestStack", std::string(localization::tr("autorefill.smallest_stack")),
                    ConfigType::Toggle, config.autoRefill.preferSmallestStack ? "true" : "false")
            .config("refillCooldownTicks", std::string(localization::tr("autorefill.cooldown")),
                    ConfigType::SliderInt, std::to_string(config.autoRefill.refillCooldownTicks), "0", "40")
            .onToggle([&, saveAndNotify](std::string_view, bool on) {
                config.autoRefill.autoRefillEnabled = on;
                saveAndNotify();
            })
            .onConfigChanged([&, saveAndNotify](std::string_view, std::string_view key, std::string_view val) {
                if (key == "refillConsumableContainers") {
                    config.autoRefill.refillConsumableContainers = parseBool(val);
                } else if (key == "refillEmptyBuckets") {
                    config.autoRefill.refillEmptyBuckets = parseBool(val);
                } else if (key == "toolSaveEnabled") {
                    config.autoRefill.toolSaveEnabled = parseBool(val);
                } else if (key == "toolSaveMinDurability") {
                    config.autoRefill.toolSaveMinDurability = parseInt(val, 10);
                } else if (key == "toolSaveMinPercent") {
                    double d = parseDouble(val, 5.0);
                    config.autoRefill.toolSaveMinPercent = (d > 1.0) ? (d / 100.0) : d;
                } else if (key == "preferSmallestStack") {
                    config.autoRefill.preferSmallestStack = parseBool(val);
                } else if (key == "refillCooldownTicks") {
                    config.autoRefill.refillCooldownTicks = parseInt(val, 3);
                }
                saveAndNotify();
            });
        (void)b.registerModule();
    }

    // 4. Inventory Shulker Module
    {
        std::string capStatus = caps.canMutateShulkerDirect
            ? std::string(localization::tr("shulker.read_write"))
            : (caps.canReadShulkerNbt ? std::string(localization::tr("shulker.read_only"))
                                      : std::string(localization::tr("status.unsupported")));
        ModuleBuilder b("smartinv.shulker", "Inventory Shulker");
        b.modId(modId)
            .description("Shulker Preview & Search. Direct tool extraction active in Singleplayer / LAN Host (Read Only on remote servers).")
            .defaultEnabled(config.shulker.enabled)
            .config("previewEnabled", std::string(localization::tr("shulker.preview")),
                    ConfigType::Toggle, config.shulker.previewEnabled ? "true" : "false")
            .config("openInInventory", std::string(localization::tr("shulker.open")),
                    ConfigType::Toggle, config.shulker.openInInventory ? "true" : "false")
            .config("searchEnabled", std::string(localization::tr("shulker.search")),
                    ConfigType::Toggle, config.shulker.searchEnabled ? "true" : "false")
            .config("allowAutoToolSearch", std::string(localization::tr("shulker.autotool_search")),
                    ConfigType::Toggle, config.shulker.allowAutoToolSearch ? "true" : "false")
            .config("showItemMetadata", std::string(localization::tr("shulker.metadata")),
                    ConfigType::Toggle, config.shulker.showItemMetadata ? "true" : "false")
            .config("capabilityStatus", std::string(localization::tr("shulker.status")),
                    ConfigType::Text, capStatus)
            .onToggle([&, saveAndNotify](std::string_view, bool on) {
                config.shulker.enabled = on;
                saveAndNotify();
            })
            .onConfigChanged([&, saveAndNotify](std::string_view, std::string_view key, std::string_view val) {
                if (key == "previewEnabled") config.shulker.previewEnabled = parseBool(val);
                else if (key == "openInInventory") config.shulker.openInInventory = parseBool(val);
                else if (key == "searchEnabled") config.shulker.searchEnabled = parseBool(val);
                else if (key == "allowAutoToolSearch") config.shulker.allowAutoToolSearch = parseBool(val);
                else if (key == "showItemMetadata") config.shulker.showItemMetadata = parseBool(val);
                saveAndNotify();
            });
        (void)b.registerModule();
    }

    // On-screen button for Manual Auto Tool trigger (Section 11 Android Touch Controls)
    if (onManualAutoTool) {
        ButtonBuilder btn("smartinv.manual_tool", "Auto Tool");
        btn.moduleId("smartinv.autotool")
            .modId(modId)
            .label("Tool")
            .behavior(ButtonBehavior::Click)
            .defaultVisible(config.autoTool.activationMode == config::AutoToolActivationMode::Manual)
            .onEvent([onManualAutoTool](std::string_view, ButtonEvent ev, float) {
                if (ev == ButtonEvent::Click) onManualAutoTool();
            });
        (void)btn.registerButton();
    }

    mRegistered = true;
    return true;
#else
    (void)modId; (void)configDir; (void)config; (void)caps; (void)onConfigChanged; (void)onManualAutoTool;
    mRegistered = true;
    return true;
#endif
}

void ModMenuIntegration::unregisterModules() {
    if (!mRegistered) return;
#if defined(SMARTINV_PRELOADER_ENABLED)
    pl::modmenu::unregisterButton("smartinv.manual_tool");
    pl::modmenu::unregisterModule("smartinv.shulker");
    pl::modmenu::unregisterModule("smartinv.autorefill");
    pl::modmenu::unregisterModule("smartinv.autotool");
    pl::modmenu::unregisterModule("smartinv.general");
#endif
    mRegistered = false;
}

} // namespace smartinv::ui
