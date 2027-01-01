#include "smartinv/modules/autorefill/TriggerDetector.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

namespace smartinv::modules::autorefill {

DetectedTrigger TriggerDetector::detect(
    const AutoRefillConfig& cfg,
    inventory::HandType hand,
    const TrackedHandState& state,
    const ConsumptionEventTracker& consumptionTracker,
    uint64_t currentTick) {
    DetectedTrigger out{};
    out.hand = hand;
    out.handLogicalSlot = state.slotIndex;

    if (!state.initialized) return out;

    const auto& prev = state.prevItem;
    const auto& curr = state.currItem;

    // Trigger 4 — Tool Save Threshold (Section 17.4)
    // Evaluated on current item in hand when toolSaveEnabled == true
    if (cfg.toolSaveEnabled && !curr.isEmpty() &&
        inventory::ItemClassifier::isToolSaveEligible(curr) &&
        inventory::ItemClassifier::isBelowToolSaveThreshold(curr, cfg.toolSaveMinDurability, cfg.toolSaveMinPercent)) {
        out.kind = TriggerKind::ToolSaveThreshold;
        out.referenceItem = curr;
        out.requiresConsumptionFlag = false;
        out.reason = "Tool reached Tool Save durability threshold";
        return out;
    }

    if (prev.isEmpty()) return out;

    const auto prevClass = inventory::ItemClassifier::classify(prev);
    const std::string prevNorm = inventory::ItemClassifier::normalizeId(prev.itemId);
    const std::string currNorm = curr.isEmpty() ? std::string{} : inventory::ItemClassifier::normalizeId(curr.itemId);

    // Trigger 2 — Container Transformation (Section 17.2)
    if (!curr.isEmpty() && prevClass.isConsumableLeavingContainer &&
        currNorm == prevClass.emptyContainerResultId) {
        // Must have valid consumption evidence (Section 17.6)
        if (!consumptionTracker.hasValidFlag(hand, state.slotIndex, prev.itemId, currentTick)) {
            return out;
        }
        if (prevClass.category == inventory::ItemCategory::Bucket) {
            // Section 17.2: If refillEmptyBuckets == false, STOP immediately at Tier 1!
            if (!cfg.refillEmptyBuckets) {
                return out;
            }
            out.kind = TriggerKind::EmptyBucket;
            out.referenceItem = prev;
            out.requiresConsumptionFlag = true;
            out.reason = "Bucket emptied via valid consumption";
            return out;
        } else {
            // Consumable Containers: Potion/Honey -> Glass Bottle, Stew/Soup -> Bowl
            if (!cfg.refillConsumableContainers) {
                return out;
            }
            out.kind = TriggerKind::ConsumableContainer;
            out.referenceItem = prev;
            out.requiresConsumptionFlag = true;
            out.reason = "Consumable transformed into empty container";
            return out;
        }
    }

    // Trigger 3 — Equipment Break (Section 17.3)
    if (curr.isEmpty() && prevClass.isDurableEquipment && prev.hasDurability()) {
        // Verify item vanished due to durability exhaustion (was near 0 durability + had valid use/break/attack evidence)
        const bool durabilityExhausted = (prev.remainingDurability() <= 2);
        if (durabilityExhausted &&
            consumptionTracker.hasValidFlag(hand, state.slotIndex, prev.itemId, currentTick)) {
            out.kind = TriggerKind::EquipmentBreak;
            out.referenceItem = prev;
            out.requiresConsumptionFlag = true;
            out.reason = "Durable equipment broke from durability exhaustion";
            return out;
        }
        return out;
    }

    // Trigger 1 — Depletion to Empty (Section 17.1)
    if (curr.isEmpty() && !prevClass.isDurableEquipment && prev.count > 0) {
        // Event-Backed Consumption Guard (Section 17.6):
        // Do NOT trigger on manual drop, server resync, or unknown disappearance!
        if (!consumptionTracker.hasValidFlag(hand, state.slotIndex, prev.itemId, currentTick)) {
            return out;
        }
        // Trigger when stack depleted down to empty from valid consumption (allow <=4 for rapid placement in 1 server tick)
        if (prev.count <= 4) {
            out.kind = TriggerKind::DepletionToEmpty;
            out.referenceItem = prev;
            out.requiresConsumptionFlag = true;
            out.reason = "Item stack depleted to empty via valid consumption";
            return out;
        }
    }

    return out;
}

} // namespace smartinv::modules::autorefill
