#include "smartinv/inventory/InventorySnapshot.hpp"

namespace smartinv::inventory {

const ItemStackData* InventorySnapshot::getSlot(int logicalSlot) const noexcept {
    if (logicalSlot == kOffhandSlotIndex) return &offhand;
    if (logicalSlot == kCursorSlotIndex) return &cursor;
    if (logicalSlot >= 0 && logicalSlot < kTotalPlayerSlots) {
        return &slots[static_cast<size_t>(logicalSlot)];
    }
    return nullptr;
}

ItemStackData* InventorySnapshot::getSlotMutable(int logicalSlot) noexcept {
    if (logicalSlot == kOffhandSlotIndex) return &offhand;
    if (logicalSlot == kCursorSlotIndex) return &cursor;
    if (logicalSlot >= 0 && logicalSlot < kTotalPlayerSlots) {
        return &slots[static_cast<size_t>(logicalSlot)];
    }
    return nullptr;
}

} // namespace smartinv::inventory
