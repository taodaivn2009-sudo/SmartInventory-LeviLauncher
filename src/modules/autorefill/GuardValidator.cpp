#include "smartinv/modules/autorefill/GuardValidator.hpp"

namespace smartinv::modules::autorefill {

GuardValidationResult GuardValidator::validate(
    const AutoRefillConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const HandStateTracker& handTracker,
    const inventory::TransactionManager& txManager,
    const GuardContext& ctx,
    inventory::HandType hand) {
    // Section 17.5 Mandatory Guard Clauses
    if (!cfg.autoRefillEnabled) {
        return {false, "autoRefillEnabled is false"};
    }
    if (!snap.valid || !snap.player.playerValid) {
        return {false, "LocalPlayer or snapshot invalid"};
    }
    if (!snap.player.inventorySynced) {
        return {false, "Inventory not yet synced"};
    }
    if (snap.player.guiOpen || snap.player.containerOpen) {
        return {false, "GUI or container is open"};
    }
    if (snap.player.isDead) {
        return {false, "Player is dead"};
    }
    if (snap.player.justRespawned) {
        return {false, "Player just respawned"};
    }
    if (snap.player.gameMode == inventory::GameModeType::Creative) {
        return {false, "Player is in Creative mode"};
    }
    if (snap.player.gameMode == inventory::GameModeType::Spectator) {
        return {false, "Player is in Spectator mode"};
    }
    if (hand == inventory::HandType::Mainhand && handTracker.hotbarSlotChanged()) {
        return {false, "Selected hotbar slot changed since previous tick"};
    }
    if (ctx.manualDropRecent) {
        return {false, "Player recently dropped an item manually"};
    }
    if (ctx.manualOffhandSwapRecent) {
        return {false, "Player recently swapped Offhand manually"};
    }

    const uint64_t cooldownUntil = (hand == inventory::HandType::Mainhand)
        ? ctx.mainhandCooldownUntilTick
        : ctx.offhandCooldownUntilTick;
    if (snap.player.tick < cooldownUntil) {
        return {false, "Target hand is in refill cooldown"};
    }

    const int handSlot = snap.handLogicalSlot(hand);
    if (txManager.isBusy() || txManager.locks().isLocked(handSlot, snap.player.tick)) {
        return {false, "Target slot is locked by another transaction"};
    }
    if (txManager.wasRecentInternalChange(snap.player.tick, handSlot)) {
        return {false, "Ignoring self-initiated internal inventory change"};
    }

    return {true, ""};
}

} // namespace smartinv::modules::autorefill
