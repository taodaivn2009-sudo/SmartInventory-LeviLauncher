#include "smartinv/modules/autorefill/ToolSaveManager.hpp"

#include "smartinv/localization/Localization.hpp"

namespace smartinv::modules::autorefill {

using namespace inventory;

ToolSaveManager::ToolSaveManager(AtomicSlotExecutor& executor, events::EventBus& eventBus)
    : mExecutor(executor), mEventBus(eventBus) {}

bool ToolSaveManager::isSuppressed(
    const InventorySnapshot& snap,
    HandType hand,
    int handLogicalSlot,
    const ItemStackData& tool) const noexcept {
    const auto& entry = entryFor(hand);
    if (!entry.active) return false;
    if (entry.slotIndex != handLogicalSlot) return false;
    const auto fp = ItemFingerprint::compute(tool);
    if (!entry.fingerprint.sameItemIgnoringCountAndDamage(fp)) return false;
    // If tool was repaired (damage decreased), suppression must clear!
    if (tool.damage < entry.recordedDamage) return false;
    (void)snap;
    return true;
}

void ToolSaveManager::refreshSuppression(
    const InventorySnapshot& snap,
    HandType hand,
    int handLogicalSlot,
    const ItemStackData& currentItem) noexcept {
    auto& entry = entryFor(hand);
    if (!entry.active) return;

    // Clear suppression if slot changed, item removed/replaced, or item repaired (Section 21.2)
    if (entry.slotIndex != handLogicalSlot || currentItem.isEmpty()) {
        entry = SuppressedToolEntry{};
        return;
    }
    const auto fp = ItemFingerprint::compute(currentItem);
    if (!entry.fingerprint.sameItemIgnoringCountAndDamage(fp)) {
        entry = SuppressedToolEntry{};
        return;
    }
    if (currentItem.damage < entry.recordedDamage) {
        entry = SuppressedToolEntry{};
        return;
    }
    (void)snap;
}

void ToolSaveManager::clearSuppression(HandType hand) noexcept {
    entryFor(hand) = SuppressedToolEntry{};
}

void ToolSaveManager::clearAll() noexcept {
    mMainhandSuppressed = SuppressedToolEntry{};
    mOffhandSuppressed = SuppressedToolEntry{};
}

ToolSaveFallbackResult ToolSaveManager::handleNoReplacement(
    const InventorySnapshot& snap,
    HandType hand,
    int handLogicalSlot,
    const ItemStackData& endangeredTool) {
    ToolSaveFallbackResult res{};

    // Section 21.1: Find the LAST (highest index) empty slot in Main Inventory 9..35
    int emptySlot = -1;
    for (int slot = kMainInvEnd - 1; slot >= kMainInvBegin; --slot) {
        if (snap.slots[static_cast<size_t>(slot)].isEmpty()) {
            emptySlot = slot;
            break;
        }
    }

    if (emptySlot >= kMainInvBegin) {
        auto tx = mExecutor.moveToEmpty(
            snap, handLogicalSlot, emptySlot,
            ActionSource::ToolSave, ActionPriority::ToolSave);
        if (tx.success) {
            res.movedToInventory = true;
            res.destinationSlot = emptySlot;
            res.reason = "Moved endangered tool to highest empty Main Inventory slot";
            clearSuppression(hand);
        } else {
            res.reason = tx.reason;
        }
        return res;
    }

    // Section 21.2: Main Inventory is FULL — NEVER drop the tool!
    if (isSuppressed(snap, hand, handLogicalSlot, endangeredTool)) {
        res.alreadySuppressed = true;
        res.reason = "Tool Save warning already suppressed for this tool/slot";
        return res;
    }

    auto& entry = entryFor(hand);
    entry.active = true;
    entry.fingerprint = ItemFingerprint::compute(endangeredTool);
    entry.slotIndex = handLogicalSlot;
    entry.inventoryRevision = snap.revision;
    entry.recordedDamage = endangeredTool.damage;

    const std::string displayName = endangeredTool.customName.empty() ? endangeredTool.itemId : endangeredTool.customName;
    mEventBus.emitNotification(events::NotificationEvent{
        .severity = events::NotificationEvent::Severity::Warning,
        .title = std::string(localization::tr("toolsave.warning_title")),
        .message = localization::Localization::instance().format("toolsave.inv_full", displayName),
        .playWarningSound = true,
    });

    res.suppressedWarningIssued = true;
    res.reason = "Main inventory full; kept tool in hand, warned user, and suppressed repeat alerts";
    return res;
}

} // namespace smartinv::modules::autorefill
