#include "smartinv/core/ModuleManager.hpp"

#include "smartinv/localization/Localization.hpp"
#include "smartinv/modules/autotool/BlockClassifier.hpp"
#include "smartinv/modules/autotool/ToolSelector.hpp"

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

modules::shulker::ShulkerContentProvider ModuleManager::makeShulkerProvider() const {
    return [this](int slot, const inventory::ItemStackData&) {
        modules::shulker::ShulkerContents out{};
        (void)mAdapter.readShulkerContentsAtSlot(slot, out);
        return out;
    };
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

    // Immediately mirror authoritative ServerPlayer slot updates to LocalPlayer (0-tick visual sync)
    {
        std::vector<int> syncSlots;
        {
            std::lock_guard lock(mPullMutex);
            if (!mPendingClientSyncSlots.empty()) {
                syncSlots.swap(mPendingClientSyncSlots);
            }
        }
        if (!syncSlots.empty()) {
            mAdapter.syncSlotsFromServerToLocal(syncSlots);
        }
    }

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    // Apply any pending hotbar selection after a server-thread Main-Inventory tool pull
    const int pendingSel = mPendingSelectHotbarSlot.exchange(-1, std::memory_order_acq_rel);
    if (inventory::isHotbarSlot(pendingSel) && pendingSel != snap.player.selectedHotbarSlot) {
        (void)mExecutor.selectHotbarSlot(
            snap, pendingSel,
            inventory::ActionSource::SmartAutoTool,
            inventory::ActionPriority::SmartAutoTool);
        (void)mAdapter.readAuthoritativeSnapshot(snap);
    }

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

    // Live Read-Only Shulker Preview when holding a Shulker box in Mainhand
    if (cfg.shulker.enabled && cfg.shulker.previewEnabled && !snap.player.guiOpen) {
        const auto& held = snap.getHand(inventory::HandType::Mainhand);
        if (held.isShulker) {
            (void)mShulker.previewShulker(cfg.shulker, snap, snap.player.selectedHotbarSlot, makeShulkerProvider());
        } else {
            mShulker.closePreview();
        }
    } else {
        mShulker.closePreview();
    }

    // Update HUD overlay
    mHudOverlay.render(cfg.general.hudNotifications, mShulker.activePreview(), cfg.shulker.showItemMetadata);
}

void ModuleManager::onServerPlayerTick(uint64_t tick) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled) return;

    // Execute any queued SmartAutoTool Main-Inventory or Shulker pull safely on the server thread
    PendingMainInvPull pull{};
    PendingShulkerToolPull shulkerPull{};
    {
        std::lock_guard lock(mPullMutex);
        if (mPendingPull.active) {
            pull = mPendingPull;
            mPendingPull.active = false;
        }
        if (mPendingShulkerPull.active) {
            shulkerPull = mPendingShulkerPull;
            mPendingShulkerPull.active = false;
        }
    }

    if (pull.active && (tick <= pull.createdTick + 40)) {
        inventory::InventorySnapshot srvSnap{};
        if (mAdapter.readServerPlayerSnapshot(srvSnap)) {
            srvSnap.player.tick = tick;
            if (inventory::isMainInventorySlot(pull.fromMainSlot) &&
                inventory::isHotbarSlot(pull.toHotbarSlot) &&
                !srvSnap.slots[static_cast<size_t>(pull.fromMainSlot)].isEmpty()) {
                const bool destEmpty = srvSnap.slots[static_cast<size_t>(pull.toHotbarSlot)].isEmpty();
                auto moveRes = destEmpty
                    ? mExecutor.moveToEmpty(
                          srvSnap, pull.fromMainSlot, pull.toHotbarSlot,
                          inventory::ActionSource::SmartAutoTool,
                          inventory::ActionPriority::SmartAutoTool)
                    : mExecutor.swapSlots(
                          srvSnap, pull.fromMainSlot, pull.toHotbarSlot,
                          inventory::ActionSource::SmartAutoTool,
                          inventory::ActionPriority::SmartAutoTool);
                if (moveRes.success) {
                    {
                        std::lock_guard lock(mPullMutex);
                        mPendingClientSyncSlots.push_back(pull.fromMainSlot);
                        mPendingClientSyncSlots.push_back(pull.toHotbarSlot);
                    }
                    mPendingSelectHotbarSlot.store(pull.toHotbarSlot, std::memory_order_release);
                }
            }
        }
    } else if (shulkerPull.active && (tick <= shulkerPull.createdTick + 40)) {
        if (mAdapter.extractItemFromShulkerToSlot(
                shulkerPull.shulkerSlot,
                shulkerPull.shulkerInnerSlot,
                shulkerPull.toHotbarSlot,
                shulkerPull.backupMainSlot,
                shulkerPull.expectedItemId)) {
            mShulker.onInventoryRevisionChanged(tick);
            {
                std::lock_guard lock(mPullMutex);
                mPendingClientSyncSlots.push_back(shulkerPull.shulkerSlot);
                mPendingClientSyncSlots.push_back(shulkerPull.toHotbarSlot);
                if (shulkerPull.backupMainSlot >= 0) {
                    mPendingClientSyncSlots.push_back(shulkerPull.backupMainSlot);
                }
            }
            mPendingSelectHotbarSlot.store(shulkerPull.toHotbarSlot, std::memory_order_release);
        }
    }

    if (!cfg.autoRefill.autoRefillEnabled) return;

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readServerPlayerSnapshot(snap)) return;
    snap.player.tick = tick;

    modules::autorefill::SmartAutoRefill::ShulkerRefillFallback shulkerFallback{};
    if (cfg.shulker.enabled && mAdapter.canExtractFromShulkerDirect()) {
        const bool dbg = cfg.general.debugLogging;
        shulkerFallback = [this, tick, dbg](
            const modules::autorefill::AutoRefillConfig& arCfg,
            const inventory::InventorySnapshot& curSnap,
            inventory::HandType hand,
            int handSlot,
            const inventory::ItemStackData& referenceItem,
            modules::autorefill::TriggerKind) -> bool {
            std::vector<modules::autorefill::MatchedCandidate> level1;
            std::vector<modules::autorefill::MatchedCandidate> level2;

            int shulkerCount = 0;
            for (int invSlot = 0; invSlot < inventory::kTotalPlayerSlots; ++invSlot) {
                if (invSlot == handSlot) continue;
                const auto& boxItem = curSnap.slots[static_cast<size_t>(invSlot)];
                if (!boxItem.isShulker) continue;
                ++shulkerCount;

                modules::shulker::ShulkerContents contents{};
                if (!mAdapter.readShulkerContentsAtSlot(invSlot, contents) || !contents.hasValidData()) continue;
                if (contents.status != modules::shulker::ShulkerDataStatus::HasItems) continue;

                for (int innerSlot = 0; innerSlot < modules::shulker::kShulkerSlotCount; ++innerSlot) {
                    const auto& innerItem = contents.slots[static_cast<size_t>(innerSlot)];
                    if (innerItem.isEmpty()) continue;
                    const auto lvl = modules::autorefill::ItemMatcher::matchItem(arCfg, referenceItem, innerItem, hand);
                    if (lvl == modules::autorefill::MatchLevel::Level1Exact) {
                        level1.push_back(modules::autorefill::MatchedCandidate{invSlot * 100 + innerSlot, lvl, innerItem});
                    } else if (lvl == modules::autorefill::MatchLevel::Level2Fallback && level1.empty()) {
                        level2.push_back(modules::autorefill::MatchedCandidate{invSlot * 100 + innerSlot, lvl, innerItem});
                    }
                }
            }

            const auto& pool = !level1.empty() ? level1 : level2;
            if (pool.empty()) {
                if (dbg && shulkerCount > 0) {
                    mEventBus.emitNotification(events::NotificationEvent{
                        .severity = events::NotificationEvent::Severity::Info,
                        .title = "Auto Refill (Shulker)",
                        .message = "No match for " + referenceItem.itemId + " in " + std::to_string(shulkerCount) + " box(es)",
                        .playWarningSound = false,
                    });
                }
                return false;
            }

            auto best = modules::autorefill::CandidateSelector::selectBest(arCfg, referenceItem, pool);
            if (!best.has_value()) return false;

            const int shulkerSlot = best->slotIndex / 100;
            const int innerSlot = best->slotIndex % 100;

            int backupMain = -1;
            const auto& currentHandItem = curSnap.getHand(hand);
            if (!currentHandItem.isEmpty()) {
                for (int i = inventory::kMainInvEnd - 1; i >= inventory::kMainInvBegin; --i) {
                    if (i != shulkerSlot && curSnap.slots[static_cast<size_t>(i)].isEmpty()) {
                        backupMain = i;
                        break;
                    }
                }
                if (backupMain < 0) return false;
            }

            std::string extractErr;
            if (mAdapter.extractItemFromShulkerToSlot(
                    shulkerSlot, innerSlot, handSlot, backupMain, best->item.itemId, &extractErr)) {
                mShulker.onInventoryRevisionChanged(tick);
                {
                    std::lock_guard lock(mPullMutex);
                    mPendingClientSyncSlots.push_back(shulkerSlot);
                    mPendingClientSyncSlots.push_back(handSlot);
                    if (backupMain >= 0) {
                        mPendingClientSyncSlots.push_back(backupMain);
                    }
                }
                return true;
            }
            if (dbg) {
                mEventBus.emitNotification(events::NotificationEvent{
                    .severity = events::NotificationEvent::Severity::Warning,
                    .title = "Auto Refill (Shulker)",
                    .message = "Extract failed: " + (extractErr.empty() ? "unknown" : extractErr),
                    .playWarningSound = false,
                });
            }
            return false;
        };
    }

    std::lock_guard lock(mRefillMutex);
    const auto report = mAutoRefill.onTick(
        cfg.autoRefill,
        snap,
        [this, tick](inventory::InventorySnapshot& fresh) {
            if (!mAdapter.readServerPlayerSnapshot(fresh)) return false;
            fresh.player.tick = tick;
            return true;
        },
        shulkerFallback);
    if (report.mainhandActed || report.offhandActed) {
        std::lock_guard pullLock(mPullMutex);
        if (report.mainhandActed) {
            mPendingClientSyncSlots.push_back(snap.player.selectedHotbarSlot);
        }
        if (report.offhandActed) {
            mPendingClientSyncSlots.push_back(inventory::kOffhandSlotIndex);
        }
    }
}

void ModuleManager::onStartDestroyBlock(const sdk::BlockContext& block) {
    const auto cfg = getConfig();
    if (!cfg.general.enabled || !cfg.autoTool.enabled) return;
    if (cfg.autoTool.activationMode != config::AutoToolActivationMode::OnBreak) return;

    // Combat guard: never jump to a mining tool right after hitting a mob (750ms = 15 ticks)
    const uint64_t lastAtk = mLastAttackTick.load(std::memory_order_relaxed);
    if (lastAtk > 0 && mCurrentTick <= lastAtk + 15) return;

    // Anti-flicker / anti-ping-pong cooldown between consecutive Auto Tool switches
    const uint64_t minGapTicks = std::max<uint64_t>(
        3u, static_cast<uint64_t>((cfg.advanced.switchingCooldownMs + 49) / 50));
    if (mLastAutoToolSwitchTick > 0 && mCurrentTick < mLastAutoToolSwitchTick + minGapTicks) {
        return;
    }

    inventory::InventorySnapshot snap{};
    if (!mAdapter.readAuthoritativeSnapshot(snap)) return;

    const auto shulkerProvider = makeShulkerProvider();

    // If best tool is in Main Inventory (9-35) or inside a Shulker Box and we have an authoritative
    // ServerPlayer (Singleplayer / LAN Host), defer the slot mutation to onServerPlayerTick.
    if (cfg.autoTool.activationMode == config::AutoToolActivationMode::OnBreak &&
        cfg.autoTool.searchScope != config::AutoToolSearchScope::HotbarOnly &&
        mAdapter.hasAuthoritativeServerPlayer()) {
        modules::autotool::BlockClassifier classifier;
        const auto pref = classifier.classify(block);
        const auto sel = modules::autotool::ToolSelector::selectBestTool(
            cfg.autoTool, cfg.autoRefill, snap, block, pref);

        auto pickDestHotbar = [&]() -> int {
            for (int i = inventory::kHotbarBegin; i < inventory::kHotbarEnd; ++i) {
                if (!cfg.isHotbarSlotProtected(i) && snap.slots[static_cast<size_t>(i)].isEmpty()) {
                    return i;
                }
            }
            int cur = snap.player.selectedHotbarSlot;
            if (inventory::isHotbarSlot(cur) && !cfg.isHotbarSlotProtected(cur)) {
                return cur;
            }
            return -1;
        };

        if (sel.shouldSwitch && sel.foundInMainInventory && inventory::isMainInventorySlot(sel.targetSlot)) {
            const int destHotbar = pickDestHotbar();
            if (destHotbar >= 0) {
                mAutoTool.beginExternalMiningSession(snap.player.selectedHotbarSlot);
                std::lock_guard lock(mPullMutex);
                if (!mPendingPull.active && !mPendingShulkerPull.active) {
                    mLastAutoToolSwitchTick = mCurrentTick;
                    mPendingPull = PendingMainInvPull{
                        .active = true,
                        .fromMainSlot = sel.targetSlot,
                        .toHotbarSlot = destHotbar,
                        .createdTick = snap.player.tick,
                    };
                }
                return;
            }
        } else if (!sel.shouldSwitch && sel.targetSlot < 0 &&
                   cfg.autoTool.searchScope == config::AutoToolSearchScope::HotbarMainAndShulker &&
                   cfg.shulker.enabled && cfg.shulker.allowAutoToolSearch &&
                   mAdapter.canExtractFromShulkerDirect() &&
                   pref.primary != modules::autotool::PreferredToolKind::None &&
                   pref.primary != modules::autotool::PreferredToolKind::Unbreakable) {
            auto hits = mShulker.searchToolsForAutoTool(
                cfg.shulker, snap,
                [&](const inventory::ItemStackData& item) {
                    return modules::autotool::ToolSelector::canItemHarvestBlock(item, pref) &&
                           modules::autotool::ToolSelector::estimateEffectiveBreakSpeed(item, pref, block, snap.player) > 1.0f;
                },
                shulkerProvider);
            if (!hits.empty()) {
                // Pick the fastest harvestable tool across all Shulker boxes
                size_t bestIdx = 0;
                float bestSpeed = modules::autotool::ToolSelector::estimateEffectiveBreakSpeed(
                    hits[0].item, pref, block, snap.player);
                for (size_t i = 1; i < hits.size(); ++i) {
                    float spd = modules::autotool::ToolSelector::estimateEffectiveBreakSpeed(
                        hits[i].item, pref, block, snap.player);
                    if (spd > bestSpeed) {
                        bestSpeed = spd;
                        bestIdx = i;
                    }
                }
                const auto& hit = hits[bestIdx];
                const int destHotbar = pickDestHotbar();
                int backupMain = -1;
                if (destHotbar >= 0 && !snap.slots[static_cast<size_t>(destHotbar)].isEmpty()) {
                    for (int i = inventory::kMainInvEnd - 1; i >= inventory::kMainInvBegin; --i) {
                        if (i != hit.inventorySlot && snap.slots[static_cast<size_t>(i)].isEmpty()) {
                            backupMain = i;
                            break;
                        }
                    }
                }
                const bool canFit = destHotbar >= 0 &&
                                    destHotbar != hit.inventorySlot &&
                                    (snap.slots[static_cast<size_t>(destHotbar)].isEmpty() || backupMain >= 0);
                if (canFit) {
                    mAutoTool.beginExternalMiningSession(snap.player.selectedHotbarSlot);
                    std::lock_guard lock(mPullMutex);
                    if (!mPendingPull.active && !mPendingShulkerPull.active) {
                        mLastAutoToolSwitchTick = mCurrentTick;
                        mPendingShulkerPull = PendingShulkerToolPull{
                            .active = true,
                            .shulkerSlot = hit.inventorySlot,
                            .shulkerInnerSlot = hit.shulkerSlot,
                            .toHotbarSlot = destHotbar,
                            .backupMainSlot = backupMain,
                            .expectedItemId = hit.item.itemId,
                            .createdTick = snap.player.tick,
                        };
                    }
                    return;
                }
            }
        }
    }

    const auto res = mAutoTool.onStartBreakBlock(cfg, snap, block, &shulkerProvider);
    if (res.switched) {
        mLastAutoToolSwitchTick = mCurrentTick;
    }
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
    // Always record combat timestamp so Auto Tool won't jump to a Pickaxe while fighting mobs
    mLastAttackTick.store(mCurrentTick, std::memory_order_relaxed);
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
    mLastAttackTick.store(0, std::memory_order_relaxed);
    mLastAutoToolSwitchTick = 0;
    mPendingSelectHotbarSlot.store(-1, std::memory_order_release);
    {
        std::lock_guard lock(mPullMutex);
        mPendingPull = PendingMainInvPull{};
        mPendingShulkerPull = PendingShulkerToolPull{};
        mPendingClientSyncSlots.clear();
    }
    mTxManager.onLifecycleReset();
    mAutoTool.onLifecycleReset();
    std::lock_guard lock(mRefillMutex);
    mAutoRefill.onLifecycleReset();
    mShulker.onLifecycleReset();
    mHudOverlay.clear();
}

} // namespace smartinv::core
