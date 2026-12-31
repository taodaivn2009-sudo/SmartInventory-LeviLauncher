#include "smartinv/modules/autotool/SmartAutoTool.hpp"

#include "smartinv/localization/Localization.hpp"

namespace smartinv::modules::autotool {

SmartAutoTool::SmartAutoTool(
    inventory::AtomicSlotExecutor& executor,
    events::EventBus& eventBus,
    shulker::InventoryShulker* shulkerModule)
    : mExecutor(executor), mEventBus(eventBus), mShulker(shulkerModule) {}

int SmartAutoTool::findHotbarSlotForMainInvTool(
    const config::ModConfig& cfg, const inventory::InventorySnapshot& snap) const noexcept {
    // Prefer an empty unprotected hotbar slot first
    for (int i = inventory::kHotbarBegin; i < inventory::kHotbarEnd; ++i) {
        if (!cfg.isHotbarSlotProtected(i) && snap.slots[static_cast<size_t>(i)].isEmpty()) {
            return i;
        }
    }
    // Otherwise use currently selected hotbar slot if not protected
    int cur = snap.player.selectedHotbarSlot;
    if (inventory::isHotbarSlot(cur) && !cfg.isHotbarSlotProtected(cur)) {
        return cur;
    }
    return -1;
}

AutoToolResult SmartAutoTool::evaluateAndSwitch(
    const config::ModConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const sdk::BlockContext& block,
    const shulker::ShulkerContentProvider* shulkerProvider) {
    AutoToolResult out{};
    if (!cfg.general.enabled || !cfg.autoTool.enabled) {
        out.reason = "Auto Tool disabled";
        return out;
    }
    if (!snap.valid || !snap.player.playerValid || snap.player.guiOpen || snap.player.containerOpen) {
        out.reason = "Invalid player state or GUI open";
        return out;
    }
    if (mManualOverrideActive) {
        out.reason = "Respecting manual hotbar selection for current session";
        return out;
    }

    const auto pref = mBlockClassifier.classify(block);
    const auto selection = ToolSelector::selectBestTool(cfg.autoTool, cfg.autoRefill, snap, block, pref);

    if (!selection.shouldSwitch) {
        // Optional Shulker search when scope includes Shulker and no suitable hotbar/main tool was selected
        if (cfg.autoTool.searchScope == config::AutoToolSearchScope::HotbarMainAndShulker &&
            cfg.shulker.enabled && cfg.shulker.allowAutoToolSearch &&
            mShulker && shulkerProvider && pref.primary != PreferredToolKind::None &&
            pref.primary != PreferredToolKind::Unbreakable && selection.targetSlot < 0) {
            auto found = mShulker->searchToolsForAutoTool(
                cfg.shulker, snap,
                [&](const inventory::ItemStackData& item) {
                    return ToolSelector::canItemHarvestBlock(item, pref) &&
                           ToolSelector::estimateEffectiveBreakSpeed(item, pref, block, snap.player) > 1.0f;
                },
                *shulkerProvider);
            if (!found.empty()) {
                const auto& hit = found.front();
                out.notifiedShulker = true;
                out.reason = "Tool found in Shulker (Read-Only notification)";
                const std::string boxLabel = hit.shulkerName.empty() ? (hit.shulkerColor + " Shulker") : hit.shulkerName;
                mEventBus.emitNotification(events::NotificationEvent{
                    .severity = events::NotificationEvent::Severity::Info,
                    .title = std::string(localization::tr("autotool.name")),
                    .message = localization::Localization::instance().format(
                        "shulker.tool_found", boxLabel, std::to_string(hit.shulkerSlot)),
                    .playWarningSound = false,
                });
            }
        }
        if (out.reason.empty()) out.reason = selection.reason;
        return out;
    }

    const int currentSlot = snap.player.selectedHotbarSlot;

    // Remember initial hotbar slot ONCE per continuous mining session (Section 12)
    if (!mMiningSessionActive) {
        mOriginalHotbarSlot = currentSlot;
        mMiningSessionActive = true;
    }
    mSwitchBackPending = false;

    if (!selection.foundInMainInventory) {
        auto txRes = mExecutor.selectHotbarSlot(
            snap, selection.targetSlot,
            inventory::ActionSource::SmartAutoTool,
            inventory::ActionPriority::SmartAutoTool);
        if (txRes.success) {
            out.switched = true;
            out.fromSlot = currentSlot;
            out.toSlot = selection.targetSlot;
            mLastSwitchTick = snap.player.tick;
            out.reason = "Switched hotbar slot to best tool";
        } else {
            out.reason = txRes.reason;
        }
        return out;
    }

    // Tool found in Main Inventory (9..35): preserve original item via valid transaction (Section 13)
    const int destHotbar = findHotbarSlotForMainInvTool(cfg, snap);
    if (destHotbar < 0) {
        out.reason = "No unprotected hotbar slot available";
        return out;
    }

    const bool destEmpty = snap.slots[static_cast<size_t>(destHotbar)].isEmpty();
    auto moveRes = destEmpty
        ? mExecutor.moveToEmpty(snap, selection.targetSlot, destHotbar,
              inventory::ActionSource::SmartAutoTool, inventory::ActionPriority::SmartAutoTool)
        : mExecutor.swapSlots(snap, selection.targetSlot, destHotbar,
              inventory::ActionSource::SmartAutoTool, inventory::ActionPriority::SmartAutoTool);

    if (!moveRes.success) {
        out.reason = moveRes.reason;
        return out;
    }

    if (destHotbar != currentSlot) {
        inventory::InventorySnapshot afterMove = snap;
        afterMove.slots[static_cast<size_t>(destHotbar)] = snap.slots[static_cast<size_t>(selection.targetSlot)];
        auto selRes = mExecutor.selectHotbarSlot(
            afterMove, destHotbar,
            inventory::ActionSource::SmartAutoTool,
            inventory::ActionPriority::SmartAutoTool);
        if (!selRes.success) {
            out.reason = selRes.reason;
            return out;
        }
    }

    out.switched = true;
    out.fromSlot = currentSlot;
    out.toSlot = destHotbar;
    mLastSwitchTick = snap.player.tick;
    out.reason = "Brought tool from Main Inventory and selected hotbar slot";
    return out;
}

AutoToolResult SmartAutoTool::onStartBreakBlock(
    const config::ModConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const sdk::BlockContext& block,
    const shulker::ShulkerContentProvider* shulkerProvider) {
    // New mining session clears previous manual override
    if (!mMiningSessionActive) {
        mManualOverrideActive = false;
    }
    if (cfg.autoTool.activationMode != config::AutoToolActivationMode::OnBreak) {
        return AutoToolResult{false, -1, -1, false, "Activation mode is not OnBreak"};
    }
    return evaluateAndSwitch(cfg, snap, block, shulkerProvider);
}

AutoToolResult SmartAutoTool::onTargetBlock(
    const config::ModConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const sdk::BlockContext& block,
    const shulker::ShulkerContentProvider* shulkerProvider) {
    if (cfg.autoTool.activationMode != config::AutoToolActivationMode::OnTarget) {
        return AutoToolResult{false, -1, -1, false, "Activation mode is not OnTarget"};
    }
    return evaluateAndSwitch(cfg, snap, block, shulkerProvider);
}

AutoToolResult SmartAutoTool::onManualTrigger(
    const config::ModConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const sdk::BlockContext& block,
    const shulker::ShulkerContentProvider* shulkerProvider) {
    mManualOverrideActive = false;
    return evaluateAndSwitch(cfg, snap, block, shulkerProvider);
}

void SmartAutoTool::onStopBreakBlock(uint64_t currentTick) {
    if (mMiningSessionActive && !mManualOverrideActive) {
        mSwitchBackPending = true;
        mStopBreakTick = currentTick;
    }
    mMiningSessionActive = false;
}

void SmartAutoTool::onTick(const config::ModConfig& cfg, const inventory::InventorySnapshot& snap) {
    if (!mSwitchBackPending || !cfg.autoTool.switchBack || mManualOverrideActive) return;
    if (!snap.valid || !snap.player.playerValid || snap.player.guiOpen || snap.player.containerOpen) {
        return;
    }

    // 1 tick = 50ms
    const uint64_t delayTicks = static_cast<uint64_t>((cfg.autoTool.switchBackDelayMs + 49) / 50);
    if (snap.player.tick >= mStopBreakTick + delayTicks) {
        mSwitchBackPending = false;
        if (inventory::isHotbarSlot(mOriginalHotbarSlot) &&
            mOriginalHotbarSlot != snap.player.selectedHotbarSlot) {
            (void)mExecutor.selectHotbarSlot(
                snap, mOriginalHotbarSlot,
                inventory::ActionSource::SmartAutoTool,
                inventory::ActionPriority::SmartAutoTool);
        }
        mOriginalHotbarSlot = -1;
    }
}

AutoToolResult SmartAutoTool::onPlayerAttack(
    const config::ModConfig& cfg,
    const inventory::InventorySnapshot& snap,
    bool targetIsUndead,
    bool targetIsArthropod) {
    AutoToolResult out{};
    if (!cfg.general.enabled || !cfg.autoTool.enabled || !cfg.autoTool.autoWeapon) {
        out.reason = "Auto Weapon disabled";
        return out;
    }
    auto best = ToolSelector::selectBestWeapon(cfg.autoTool, cfg.autoRefill, snap, targetIsUndead, targetIsArthropod);
    if (!best.has_value()) {
        out.reason = "No better weapon";
        return out;
    }
    auto tx = mExecutor.selectHotbarSlot(
        snap, *best,
        inventory::ActionSource::SmartAutoTool,
        inventory::ActionPriority::SmartAutoTool);
    out.switched = tx.success;
    out.fromSlot = snap.player.selectedHotbarSlot;
    out.toSlot = *best;
    out.reason = tx.success ? "Switched to optimal weapon" : tx.reason;
    return out;
}

void SmartAutoTool::onManualSlotSelected(int) {
    // Section 12: Cancel switch-back and respect manual control until next mining session
    mSwitchBackPending = false;
    mOriginalHotbarSlot = -1;
    mManualOverrideActive = true;
}

void SmartAutoTool::onLifecycleReset() {
    mMiningSessionActive = false;
    mSwitchBackPending = false;
    mManualOverrideActive = false;
    mOriginalHotbarSlot = -1;
    mStopBreakTick = 0;
    mLastSwitchTick = 0;
    mBlockClassifier.clearCache();
}

} // namespace smartinv::modules::autotool
