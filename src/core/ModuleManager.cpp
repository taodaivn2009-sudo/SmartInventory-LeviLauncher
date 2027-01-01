#include "smartinv/core/ModuleManager.hpp"

#include "smartinv/localization/Localization.hpp"

namespace smartinv::core {

ModuleManager::ModuleManager(sdk::MinecraftAdapter& adapter)
    : mAdapter(adapter),
      mTxManager(adapter),
      mExecutor(mTxManager),
      mShulker(mEventBus, adapter.capabilities().canMutateShulkerDirect
                              ? modules::shulker::ShulkerAccessCapability::ReadAndWrite
                              : modules::shulker::ShulkerAccessCapability::ReadOnly),
      mAutoTool(mExecutor, mEventBus, &mShulker),
      mAutoRefill(mTxManager, mExecutor, mEventBus) {
    mEventBus.subscribeNotification([this](const events::NotificationEvent& ev) {
        mHudOverlay.pushNotification(ev);
    });
}

void ModuleManager::setConfig(const config::ModConfig& cfg) {
    std::lock_guard lock(mMutex);
    mConfig = cfg;
    localization::Localization::instance().setLanguage(cfg.general.language);
}

config::ModConfig ModuleManager::getConfig() const {
    std::lock_guard lock(mMutex);
    return mConfig;
}

void ModuleManager::onPlayerTick(uint64_t tick) {
    const auto cfg = getConfig();
    mCurrentTick = tick;
    if (!cfg.general.enabled) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    // Detect manual hotbar slot changes so Switch Back respects player control
    const int curSlot = snap.player.selectedHotbarSlot;
    if (mLastObservedHotbarSlot >= 0 && curSlot != mLastObservedHotbarSlot &&
        !mTxManager.wasRecentInternalChange(tick, curSlot)) {
        mAutoTool.onManualSlotSelected(curSlot);
    }
    mLastObservedHotbarSlot = curSlot;

    // Auto Tool switch-back tick
    if (cfg.autoTool.enabled) {
        mAutoTool.onTick(cfg, snap);
    }

    // Update HUD overlay
    mHudOverlay.render(cfg.general.hudNotifications, mShulker.activePreview(), cfg.shulker.showItemMetadata);
}

void ModuleManager::onServerPlayerTick(uint64_t tick) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled || !cfg.autoRefill.autoRefillEnabled) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readServerPlayerSnapshot(snap)) return;
    snap.player.tick = tick;

    std::lock_guard lock(mRefillMutex);
    (void)mAutoRefill.onTick(
        cfg.autoRefill,
        snap,
        [this, tick](inventory::InventorySnapshot& fresh) {
            if (!mAdapter.readServerPlayerSnapshot(fresh)) return false;
            fresh.player.tick = tick;
            return true;
        });
}

void ModuleManager::onStartDestroyBlock(const sdk::BlockContext& block) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled || !cfg.autoTool.enabled) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    (void)mAutoTool.onStartBreakBlock(cfg, snap, block, nullptr);
}

void ModuleManager::onStopDestroyBlock(uint64_t tick) {
    mAutoTool.onStopBreakBlock(tick);
}

void ModuleManager::onUseItem(bool isOffhand, events::ConsumptionAction action) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled || !cfg.autoRefill.autoRefillEnabled) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    const auto hand = isOffhand ? inventory::HandType::Offhand : inventory::HandType::Mainhand;
    const auto& item = snap.getHand(hand);
    if (item.isEmpty()) return;

    std::lock_guard lock(mRefillMutex);
    mAutoRefill.onConsumptionEvent(events::ItemConsumptionEvent{
        .action = action,
        .isOffhand = isOffhand,
        .slotIndex = snap.handLogicalSlot(hand),
        .itemId = item.itemId,
        .tick = snap.player.tick,
    });
}

void ModuleManager::onPlayerAttack(bool targetIsUndead, bool targetIsArthropod) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled || !cfg.autoTool.enabled || !cfg.autoTool.autoWeapon) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    (void)mAutoTool.onPlayerAttack(cfg, snap, targetIsUndead, targetIsArthropod);
}

void ModuleManager::onManualAction(const events::ManualPlayerActionEvent& ev) {
    if (ev.kind == events::ManualPlayerActionEvent::Kind::ManualHotbarSelect) {
        mAutoTool.onManualSlotSelected(ev.slotIndex);
    }
    std::lock_guard lock(mRefillMutex);
    mAutoRefill.onManualPlayerAction(ev);
}

void ModuleManager::onManualAutoToolButton() {
    // Manual Auto Tool button pressed on Android HUD
}

void ModuleManager::onLifecycleReset() {
    mLastObservedHotbarSlot = -1;
    mTxManager.onLifecycleReset();
    mAutoTool.onLifecycleReset();
    std::lock_guard lock(mRefillMutex);
    mAutoRefill.onLifecycleReset();
    mShulker.onLifecycleReset();
    mHudOverlay.clear();
}

} // namespace smartinv::core
