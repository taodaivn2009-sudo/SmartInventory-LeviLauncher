#include "smartinv/core/Lifecycle.hpp"

#include "smartinv/hooks/NativeHooks.hpp"
#include "smartinv/localization/Localization.hpp"
#include "smartinv/utils/Logger.hpp"

namespace smartinv::core {

Lifecycle& Lifecycle::instance() {
    static Lifecycle inst;
    return inst;
}

bool Lifecycle::onLoad() {
    if (mLoaded) return true;
    mLoaded = true;
    utils::Logger::info("Smart Inventory loading for Minecraft %s ARM64", sdk::kTargetMinecraftVersion);
    return true;
}

bool Lifecycle::onEnable(const std::string& modId, const std::filesystem::path& configDir) {
    if (mEnabled) return true;
    if (!mLoaded) onLoad();

    mConfigPath = configDir / "config.json";
    if (!mConfig.loadFromFile(mConfigPath)) {
        mConfig.resetToDefaults();
        (void)mConfig.saveToFile(mConfigPath);
    }
    localization::Localization::instance().setLanguage(mConfig.general.language);
    utils::Logger::setDebugEnabled(mConfig.general.debugLogging || mConfig.advanced.diagnosticLogging);

    (void)mAdapter.initialize();
    mModules = std::make_unique<ModuleManager>(mAdapter);
    mModules->setConfig(mConfig);

    hooks::HookCallbacks cbs{};
    cbs.onLocalPlayerTick = [this](void*, uint64_t tick) {
        if (mModules) mModules->onPlayerTick(tick);
    };
    cbs.onServerPlayerTick = [this](void*, uint64_t tick) {
        if (mModules) mModules->onServerPlayerTick(tick);
    };
    cbs.onStartDestroyBlock = [this](void* gm, const void* blockPos, uint8_t, uint64_t) {
        if (!mModules) return;
        sdk::BlockContext block{};
        if (mAdapter.readBlockContextFromGameMode(gm, blockPos, block)) {
            mModules->onStartDestroyBlock(block);
        }
    };
    cbs.onContinueDestroyBlock = [this](void* gm, const void* blockPos, uint8_t, uint64_t) {
        if (!mModules) return;
        sdk::BlockContext block{};
        if (mAdapter.readBlockContextFromGameMode(gm, blockPos, block)) {
            mModules->onStartDestroyBlock(block);
        }
    };
    cbs.onStopDestroyBlock = [this](uint64_t tick) {
        if (mModules) mModules->onStopDestroyBlock(tick);
    };
    cbs.onUseItem = [this]() {
        if (mModules) mModules->onUseItem(false, events::ConsumptionAction::ItemUse);
    };
    cbs.onUseItemOn = [this]() {
        if (mModules) mModules->onUseItem(false, events::ConsumptionAction::PlaceBlock);
    };
    cbs.onAttack = [this]() {
        if (mModules) {
            mModules->onPlayerAttack(false, false);
            mModules->onUseItem(false, events::ConsumptionAction::Attack);
        }
    };
    cbs.onDimensionChange = [this]() {
        if (mModules) mModules->onLifecycleReset();
    };

    (void)hooks::NativeHooks::instance().install(mAdapter, std::move(cbs));

    (void)mModMenu.registerModules(
        modId,
        configDir,
        mConfig,
        mAdapter.capabilities(),
        [this](const config::ModConfig& updated) {
            if (mModules) mModules->setConfig(updated);
        },
        [this]() {
            if (mModules) mModules->onManualAutoToolButton();
        });

    mEnabled = true;
    utils::Logger::info("Smart Inventory enabled (%s)", mAdapter.capabilities().summary().c_str());
    return true;
}

bool Lifecycle::onDisable() {
    if (!mEnabled) return true;
    mEnabled = false;
    mModMenu.unregisterModules();
    hooks::NativeHooks::instance().uninstall();
    if (mModules) {
        mModules->onLifecycleReset();
        mModules.reset();
    }
    mAdapter.shutdown();
    utils::Logger::info("Smart Inventory disabled cleanly.");
    return true;
}

bool Lifecycle::onUnload() {
    (void)onDisable();
    mLoaded = false;
    return true;
}

} // namespace smartinv::core
