#include "smartinv/modules/autorefill/SmartAutoRefill.hpp"

namespace smartinv::modules::autorefill {

using namespace inventory;

SmartAutoRefill::SmartAutoRefill(
    TransactionManager& txManager,
    AtomicSlotExecutor& executor,
    events::EventBus& eventBus)
    : mTxManager(txManager),
      mExecutor(executor),
      mEventBus(eventBus),
      mToolSaveManager(executor, eventBus) {}

void SmartAutoRefill::setCooldown(HandType hand, uint64_t currentTick, int cooldownTicks) noexcept {
    const uint64_t until = currentTick + static_cast<uint64_t>(cooldownTicks < 0 ? 0 : cooldownTicks);
    if (hand == HandType::Mainhand) {
        mGuardCtx.mainhandCooldownUntilTick = until;
    } else {
        mGuardCtx.offhandCooldownUntilTick = until;
    }
}

void SmartAutoRefill::onConsumptionEvent(const events::ItemConsumptionEvent& ev) {
    const HandType hand = ev.isOffhand ? HandType::Offhand : HandType::Mainhand;
    mConsumptionTracker.recordConsumption(hand, ev.action, ev.slotIndex, ev.itemId, ev.tick);
}

void SmartAutoRefill::onManualPlayerAction(const events::ManualPlayerActionEvent& ev) {
    switch (ev.kind) {
        case events::ManualPlayerActionEvent::Kind::ManualDrop:
            mManualDropExpireTick = ev.tick + 2;
            mConsumptionTracker.clear();
            break;
        case events::ManualPlayerActionEvent::Kind::ManualOffhandSwap:
            mManualSwapExpireTick = ev.tick + 2;
            mConsumptionTracker.clear();
            break;
        case events::ManualPlayerActionEvent::Kind::ManualHotbarSelect:
            mToolSaveManager.clearSuppression(HandType::Mainhand);
            break;
        case events::ManualPlayerActionEvent::Kind::PlayerDied:
        case events::ManualPlayerActionEvent::Kind::PlayerRespawned:
        case events::ManualPlayerActionEvent::Kind::DimensionChanged:
        case events::ManualPlayerActionEvent::Kind::WorldLeft:
            onLifecycleReset();
            break;
        default:
            break;
    }
}

void SmartAutoRefill::onLifecycleReset() {
    mHandTracker.reset();
    mConsumptionTracker.clear();
    mToolSaveManager.clearAll();
    mGuardCtx = GuardContext{};
    mManualDropExpireTick = 0;
    mManualSwapExpireTick = 0;
    mMainhandState = AutoRefillState::IDLE;
    mOffhandState = AutoRefillState::IDLE;
}

bool SmartAutoRefill::processHand(
    const AutoRefillConfig& cfg,
    HandType hand,
    const InventorySnapshot& snap,
    const ShulkerRefillFallback& shulkerFallback,
    AutoRefillState& outState,
    std::string& outNote) {
    outState = AutoRefillState::TRACKING;
    const auto& tracked = mHandTracker.get(hand);
    const int handSlot = snap.handLogicalSlot(hand);

    // Refresh Tool Save suppression state (clears on repair, slot change, item replacement)
    mToolSaveManager.refreshSuppression(snap, hand, handSlot, tracked.currItem);

    // Tier 1: Guard validation
    outState = AutoRefillState::GUARD_VALIDATION;
    auto guard = GuardValidator::validate(cfg, snap, mHandTracker, mTxManager, mGuardCtx, hand);
    if (!guard.passed) {
        outState = (snap.player.tick < ((hand == HandType::Mainhand)
                                            ? mGuardCtx.mainhandCooldownUntilTick
                                            : mGuardCtx.offhandCooldownUntilTick))
            ? AutoRefillState::COOLDOWN
            : AutoRefillState::IDLE;
        outNote = guard.blockReason;
        return false;
    }

    // Tier 1: Trigger detection
    auto trigger = TriggerDetector::detect(cfg, hand, tracked, mConsumptionTracker, snap.player.tick);
    if (trigger.kind == TriggerKind::None) {
        outState = AutoRefillState::IDLE;
        return false;
    }
    outState = AutoRefillState::TRIGGER_DETECTED;

    // Consume the consumption flag so it cannot re-fire (Section 17.6)
    if (trigger.requiresConsumptionFlag) {
        mConsumptionTracker.consumeFlag(hand);
    }

    // If Tool Save is already suppressed for this exact tool and slot, skip search/alerts
    if (trigger.kind == TriggerKind::ToolSaveThreshold &&
        mToolSaveManager.isSuppressed(snap, hand, handSlot, trigger.referenceItem)) {
        outState = AutoRefillState::SUPPRESSED;
        outNote = "Tool Save suppressed";
        return false;
    }

    // Tier 2 & 3: Search Main Inventory 9..35 and match Level 1 -> Level 2
    outState = AutoRefillState::SEARCHING;
    outState = AutoRefillState::MATCHING;
    auto candidates = ItemMatcher::findCandidates(cfg, snap, trigger.referenceItem, hand);

    // Tier 4: Candidate selection & deterministic tie-breaking
    outState = AutoRefillState::RANKING;
    auto best = CandidateSelector::selectBest(cfg, trigger.referenceItem, candidates);

    if (!best.has_value()) {
        // Optional Shulker fallback ONLY AFTER Main Inventory (9-35) has zero valid replacements
        if (shulkerFallback && shulkerFallback(cfg, snap, hand, handSlot, trigger.referenceItem, trigger.kind)) {
            setCooldown(hand, snap.player.tick, cfg.refillCooldownTicks);
            outState = AutoRefillState::COOLDOWN;
            outNote = "Auto Refill succeeded from Shulker Box";
            return true;
        }
        // Tier 5: Tool Save Fallback if Trigger 4 fired and no valid replacement exists
        if (trigger.kind == TriggerKind::ToolSaveThreshold) {
            outState = AutoRefillState::PREPARING_TRANSACTION;
            auto fallback = mToolSaveManager.handleNoReplacement(snap, hand, handSlot, trigger.referenceItem);
            if (fallback.movedToInventory) {
                outState = AutoRefillState::COOLDOWN;
                setCooldown(hand, snap.player.tick, cfg.refillCooldownTicks);
                outNote = fallback.reason;
                return true;
            }
            outState = (fallback.suppressedWarningIssued || fallback.alreadySuppressed)
                ? AutoRefillState::SUPPRESSED
                : AutoRefillState::CANCELLED;
            outNote = fallback.reason;
            return false;
        }
        outState = AutoRefillState::IDLE;
        outNote = "No valid replacement found in Main Inventory (9-35)";
        return false;
    }

    // Execute transaction via Shared Inventory Engine
    outState = AutoRefillState::PREPARING_TRANSACTION;
    TransactionResult txRes{};

    if (trigger.kind == TriggerKind::ConsumableContainer || trigger.kind == TriggerKind::EmptyBucket) {
        // Tier 2 Empty-Container Relocation (Priority 1 Merge -> Priority 2 Empty -> Priority 3 Swap)
        auto plan = ContainerRelocator::planRelocation(snap, tracked.currItem, best->slotIndex);
        outState = AutoRefillState::EXECUTING;
        const bool isMerge = (plan.strategy == RelocationStrategy::MergeExistingStack);
        const int targetSlot = (plan.strategy == RelocationStrategy::DirectAtomicSwap)
            ? -1
            : plan.targetMainInvSlot;
        txRes = mExecutor.relocateContainerAndRefill(
            snap, handSlot, best->slotIndex, targetSlot, isMerge,
            ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    } else if (trigger.kind == TriggerKind::ToolSaveThreshold) {
        // Swap endangered tool with healthy replacement atomically
        outState = AutoRefillState::EXECUTING;
        txRes = mExecutor.swapSlots(
            snap, best->slotIndex, handSlot,
            ActionSource::ToolSave, ActionPriority::ToolSave);
    } else {
        // Trigger 1 (Depletion) or Trigger 3 (Equipment Break): hand is empty -> MoveToEmpty
        outState = AutoRefillState::EXECUTING;
        txRes = mExecutor.moveToEmpty(
            snap, best->slotIndex, handSlot,
            ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    }

    outState = AutoRefillState::VERIFYING;
    if (!txRes.success) {
        outState = AutoRefillState::CANCELLED;
        outNote = txRes.reason;
        return false;
    }

    setCooldown(hand, snap.player.tick, cfg.refillCooldownTicks);
    outState = AutoRefillState::COOLDOWN;
    outNote = "Refilled from Main Inventory slot " + std::to_string(best->slotIndex);
    return true;
}

AutoRefillTickReport SmartAutoRefill::onTick(
    const AutoRefillConfig& cfg,
    const InventorySnapshot& initialSnapshot,
    const std::function<bool(InventorySnapshot&)>& snapshotProvider,
    const ShulkerRefillFallback& shulkerFallback) {
    AutoRefillTickReport report{};
    if (!initialSnapshot.valid || !initialSnapshot.player.playerValid) {
        report.mainhandState = AutoRefillState::IDLE;
        report.offhandState = AutoRefillState::IDLE;
        return report;
    }

    const uint64_t tick = initialSnapshot.player.tick;
    mConsumptionTracker.expireOldFlags(tick);
    mGuardCtx.manualDropRecent = (tick <= mManualDropExpireTick);
    mGuardCtx.manualOffhandSwapRecent = (tick <= mManualSwapExpireTick);

    mHandTracker.update(initialSnapshot);

    // Section 17: Process Mainhand FIRST
    InventorySnapshot activeSnap = initialSnapshot;
    report.mainhandActed = processHand(cfg, HandType::Mainhand, activeSnap, shulkerFallback, mMainhandState, report.mainhandNote);
    report.mainhandState = mMainhandState;

    // If Mainhand modified inventory, MUST fetch a fresh snapshot before evaluating Offhand!
    if (report.mainhandActed) {
        InventorySnapshot refreshed{};
        if (snapshotProvider && snapshotProvider(refreshed) && refreshed.valid) {
            activeSnap = refreshed;
            mHandTracker.syncHandAfterInternalChange(HandType::Mainhand, activeSnap);
        } else {
            // Cannot verify fresh snapshot -> abort Offhand safely rather than using stale data
            mOffhandState = AutoRefillState::CANCELLED;
            report.offhandState = mOffhandState;
            report.offhandNote = "Aborted Offhand evaluation: fresh snapshot unavailable";
            return report;
        }
    }

    // Section 17: Process Offhand SECOND
    report.offhandActed = processHand(cfg, HandType::Offhand, activeSnap, shulkerFallback, mOffhandState, report.offhandNote);
    report.offhandState = mOffhandState;
    if (report.offhandActed) {
        InventorySnapshot refreshed{};
        if (snapshotProvider && snapshotProvider(refreshed) && refreshed.valid) {
            mHandTracker.syncHandAfterInternalChange(HandType::Offhand, refreshed);
        }
    }

    return report;
}

} // namespace smartinv::modules::autorefill
