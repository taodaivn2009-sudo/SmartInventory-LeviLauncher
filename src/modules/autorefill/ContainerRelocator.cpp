#include "smartinv/modules/autorefill/ContainerRelocator.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

namespace smartinv::modules::autorefill {

using namespace inventory;

RelocationPlan ContainerRelocator::planRelocation(
    const InventorySnapshot& snap,
    const ItemStackData& emptyContainerInHand,
    int replacementSlot) {
    RelocationPlan plan{};
    if (!snap.valid || emptyContainerInHand.isEmpty() || !isMainInventorySlot(replacementSlot)) {
        return plan;
    }

    const std::string containerId = ItemClassifier::normalizeId(emptyContainerInHand.itemId);
    const int addCount = static_cast<int>(emptyContainerInHand.count);

    // Priority 1 — Merge Existing Container Stack (Section 18.2)
    // Scan Main Inventory 9..35 (from highest index down to match IPN back-of-bag convention)
    for (int slot = kMainInvEnd - 1; slot >= kMainInvBegin; --slot) {
        if (slot == replacementSlot) continue;
        const auto& s = snap.slots[static_cast<size_t>(slot)];
        if (s.isEmpty()) continue;
        if (ItemClassifier::normalizeId(s.itemId) != containerId) continue;
        if (s.auxValue != emptyContainerInHand.auxValue) continue;
        if (s.customName != emptyContainerInHand.customName) continue;
        if (static_cast<int>(s.count) + addCount <= static_cast<int>(s.maxStackSize)) {
            plan.strategy = RelocationStrategy::MergeExistingStack;
            plan.targetMainInvSlot = slot;
            return plan;
        }
    }

    // Priority 2 — Move to Empty Slot (Section 18.2)
    for (int slot = kMainInvEnd - 1; slot >= kMainInvBegin; --slot) {
        if (slot == replacementSlot) continue;
        if (snap.slots[static_cast<size_t>(slot)].isEmpty()) {
            plan.strategy = RelocationStrategy::MoveToEmptySlot;
            plan.targetMainInvSlot = slot;
            return plan;
        }
    }

    // Priority 3 — Direct Atomic Swap when inventory is full (Section 18.2)
    plan.strategy = RelocationStrategy::DirectAtomicSwap;
    plan.targetMainInvSlot = replacementSlot;
    return plan;
}

} // namespace smartinv::modules::autorefill
