#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/AtomicSlotExecutor.hpp"
#include "smartinv/inventory/TransactionManager.hpp"
#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"
#include "smartinv/modules/autorefill/CandidateSelector.hpp"
#include "smartinv/modules/autorefill/ConsumptionEventTracker.hpp"
#include "smartinv/modules/autorefill/ContainerRelocator.hpp"
#include "smartinv/modules/autorefill/GuardValidator.hpp"
#include "smartinv/modules/autorefill/HandStateTracker.hpp"
#include "smartinv/modules/autorefill/ItemMatcher.hpp"
#include "smartinv/modules/autorefill/ToolSaveManager.hpp"
#include "smartinv/modules/autorefill/TriggerDetector.hpp"

#include <functional>
#include <string>

namespace smartinv::modules::autorefill {

struct AutoRefillTickReport {
    bool mainhandActed = false;
    bool offhandActed = false;
    AutoRefillState mainhandState = AutoRefillState::IDLE;
    AutoRefillState offhandState = AutoRefillState::IDLE;
    std::string mainhandNote;
    std::string offhandNote;
};

class SmartAutoRefill {
public:
    SmartAutoRefill(
        inventory::TransactionManager& txManager,
        inventory::AtomicSlotExecutor& executor,
        events::EventBus& eventBus);

    // Optional fallback invoked ONLY when Main Inventory (9-35) has zero valid replacements
    // (used on Singleplayer / LAN Host to extract matching blocks/items from Shulker boxes).
    using ShulkerRefillFallback = std::function<bool(
        const AutoRefillConfig& cfg,
        const inventory::InventorySnapshot& snap,
        inventory::HandType hand,
        int handSlot,
        const inventory::ItemStackData& referenceItem,
        TriggerKind triggerKind)>;

    // Processes Mainhand first; if Mainhand mutates inventory, fetches a fresh
    // authoritative snapshot via snapshotProvider before evaluating Offhand!
    [[nodiscard]] AutoRefillTickReport onTick(
        const AutoRefillConfig& cfg,
        const inventory::InventorySnapshot& initialSnapshot,
        const std::function<bool(inventory::InventorySnapshot&)>& snapshotProvider,
        const ShulkerRefillFallback& shulkerFallback = {});

    void onConsumptionEvent(const events::ItemConsumptionEvent& ev);
    void onManualPlayerAction(const events::ManualPlayerActionEvent& ev);
    void onLifecycleReset();

    [[nodiscard]] AutoRefillState state(inventory::HandType hand) const noexcept {
        return hand == inventory::HandType::Mainhand ? mMainhandState : mOffhandState;
    }

private:
    bool processHand(
        const AutoRefillConfig& cfg,
        inventory::HandType hand,
        const inventory::InventorySnapshot& snap,
        const ShulkerRefillFallback& shulkerFallback,
        AutoRefillState& outState,
        std::string& outNote);

    void setCooldown(inventory::HandType hand, uint64_t currentTick, int cooldownTicks) noexcept;

    inventory::TransactionManager& mTxManager;
    inventory::AtomicSlotExecutor& mExecutor;
    events::EventBus& mEventBus;

    HandStateTracker mHandTracker;
    ConsumptionEventTracker mConsumptionTracker;
    ToolSaveManager mToolSaveManager;

    GuardContext mGuardCtx{};
    uint64_t mManualDropExpireTick = 0;
    uint64_t mManualSwapExpireTick = 0;
    AutoRefillState mMainhandState{AutoRefillState::IDLE};
    AutoRefillState mOffhandState{AutoRefillState::IDLE};
};

} // namespace smartinv::modules::autorefill
