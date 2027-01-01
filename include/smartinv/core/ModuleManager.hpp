#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/AtomicSlotExecutor.hpp"
#include "smartinv/inventory/TransactionManager.hpp"
#include "smartinv/modules/autorefill/SmartAutoRefill.hpp"
#include "smartinv/modules/autotool/SmartAutoTool.hpp"
#include "smartinv/modules/shulker/InventoryShulker.hpp"
#include "smartinv/sdk/MinecraftAdapter.hpp"
#include "smartinv/ui/HudOverlay.hpp"

#include <atomic>
#include <mutex>

namespace smartinv::core {

class ModuleManager {
public:
    explicit ModuleManager(sdk::MinecraftAdapter& adapter);

    void setConfig(const config::ModConfig& cfg);
    [[nodiscard]] config::ModConfig getConfig() const;

    void onPlayerTick(uint64_t tick);
    void onServerPlayerTick(uint64_t tick);
    void onStartDestroyBlock(const sdk::BlockContext& block);
    void onStopDestroyBlock(uint64_t tick);
    void onUseItem(bool isOffhand, events::ConsumptionAction action);
    void onPlayerAttack(bool targetIsUndead, bool targetIsArthropod);
    void onManualAction(const events::ManualPlayerActionEvent& ev);
    void onManualAutoToolButton();
    void onLifecycleReset();

    modules::autotool::SmartAutoTool& autoTool() noexcept { return mAutoTool; }
    modules::autorefill::SmartAutoRefill& autoRefill() noexcept { return mAutoRefill; }
    modules::shulker::InventoryShulker& shulker() noexcept { return mShulker; }
    events::EventBus& eventBus() noexcept { return mEventBus; }
    ui::HudOverlay& hudOverlay() noexcept { return mHudOverlay; }

private:
    modules::shulker::ShulkerContentProvider makeShulkerProvider() const;

    struct PendingMainInvPull {
        bool active = false;
        int fromMainSlot = -1;
        int toHotbarSlot = -1;
        uint64_t createdTick = 0;
    };

    struct PendingShulkerToolPull {
        bool active = false;
        int shulkerSlot = -1;
        int shulkerInnerSlot = -1;
        int toHotbarSlot = -1;
        int backupMainSlot = -1;
        std::string expectedItemId;
        uint64_t createdTick = 0;
    };

    sdk::MinecraftAdapter& mAdapter;
    mutable std::mutex mMutex;
    std::mutex mRefillMutex;
    std::mutex mPullMutex;
    config::ModConfig mConfig{};

    events::EventBus mEventBus;
    inventory::TransactionManager mTxManager;
    inventory::AtomicSlotExecutor mExecutor;
    modules::shulker::InventoryShulker mShulker;
    modules::autotool::SmartAutoTool mAutoTool;
    modules::autorefill::SmartAutoRefill mAutoRefill;
    ui::HudOverlay mHudOverlay;

    PendingMainInvPull mPendingPull{};
    PendingShulkerToolPull mPendingShulkerPull{};
    std::vector<int> mPendingClientSyncSlots;
    std::atomic<int> mPendingSelectHotbarSlot{-1};
    std::atomic<uint64_t> mLastAttackTick{0};
    uint64_t mLastAutoToolSwitchTick = 0;
    uint64_t mCurrentTick = 0;
    int mLastObservedHotbarSlot = -1;
};

} // namespace smartinv::core
