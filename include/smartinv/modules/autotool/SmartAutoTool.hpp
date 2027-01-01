#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/AtomicSlotExecutor.hpp"
#include "smartinv/modules/autotool/BlockClassifier.hpp"
#include "smartinv/modules/autotool/ToolSelector.hpp"
#include "smartinv/modules/shulker/InventoryShulker.hpp"
#include "smartinv/sdk/BlockAdapter.hpp"

#include <cstdint>

namespace smartinv::modules::autotool {

struct AutoToolResult {
    bool switched = false;
    int fromSlot = -1;
    int toSlot = -1;
    bool notifiedShulker = false;
    std::string reason;
};

class SmartAutoTool {
public:
    SmartAutoTool(
        inventory::AtomicSlotExecutor& executor,
        events::EventBus& eventBus,
        shulker::InventoryShulker* shulkerModule = nullptr);

    [[nodiscard]] AutoToolResult onStartBreakBlock(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const sdk::BlockContext& block,
        const shulker::ShulkerContentProvider* shulkerProvider = nullptr);

    [[nodiscard]] AutoToolResult onTargetBlock(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const sdk::BlockContext& block,
        const shulker::ShulkerContentProvider* shulkerProvider = nullptr);

    [[nodiscard]] AutoToolResult onManualTrigger(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const sdk::BlockContext& block,
        const shulker::ShulkerContentProvider* shulkerProvider = nullptr);

    void onStopBreakBlock(uint64_t currentTick);
    void onTick(const config::ModConfig& cfg, const inventory::InventorySnapshot& snap);

    [[nodiscard]] AutoToolResult onPlayerAttack(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap,
        bool targetIsUndead,
        bool targetIsArthropod);

    void onManualSlotSelected(int newSlot);
    void beginExternalMiningSession(int originalHotbarSlot) noexcept {
        if (!mMiningSessionActive) {
            mManualOverrideActive = false;
            mOriginalHotbarSlot = originalHotbarSlot;
            mMiningSessionActive = true;
        }
        mSwitchBackPending = false;
    }
    void onLifecycleReset();

    [[nodiscard]] bool hasPendingSwitchBack() const noexcept { return mSwitchBackPending; }
    [[nodiscard]] int rememberedOriginalSlot() const noexcept { return mOriginalHotbarSlot; }

private:
    [[nodiscard]] AutoToolResult evaluateAndSwitch(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const sdk::BlockContext& block,
        const shulker::ShulkerContentProvider* shulkerProvider);

    [[nodiscard]] int findHotbarSlotForMainInvTool(
        const config::ModConfig& cfg,
        const inventory::InventorySnapshot& snap) const noexcept;

    inventory::AtomicSlotExecutor& mExecutor;
    events::EventBus& mEventBus;
    shulker::InventoryShulker* mShulker;
    BlockClassifier mBlockClassifier;

    bool mMiningSessionActive = false;
    bool mSwitchBackPending = false;
    bool mManualOverrideActive = false;
    int mOriginalHotbarSlot = -1;
    uint64_t mStopBreakTick = 0;
    uint64_t mLastSwitchTick = 0;
};

} // namespace smartinv::modules::autotool
