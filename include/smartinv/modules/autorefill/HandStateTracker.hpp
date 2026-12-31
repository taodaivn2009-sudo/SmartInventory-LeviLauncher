#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"

#include <cstdint>

namespace smartinv::modules::autorefill {

struct TrackedHandState {
    bool initialized = false;
    int slotIndex = -1;
    inventory::ItemStackData prevItem{};
    inventory::ItemStackData currItem{};
    uint64_t lastUpdatedTick = 0;
};

class HandStateTracker {
public:
    void update(const inventory::InventorySnapshot& snap);
    void syncHandAfterInternalChange(inventory::HandType hand, const inventory::InventorySnapshot& snap);
    void reset();

    [[nodiscard]] const TrackedHandState& get(inventory::HandType hand) const noexcept {
        return hand == inventory::HandType::Mainhand ? mMainhand : mOffhand;
    }

    [[nodiscard]] bool hotbarSlotChanged() const noexcept { return mHotbarSlotChanged; }
    [[nodiscard]] int prevSelectedHotbarSlot() const noexcept { return mPrevHotbarSlot; }
    [[nodiscard]] int currSelectedHotbarSlot() const noexcept { return mCurrHotbarSlot; }

private:
    TrackedHandState mMainhand{};
    TrackedHandState mOffhand{};
    int mPrevHotbarSlot = -1;
    int mCurrHotbarSlot = -1;
    bool mHotbarSlotChanged = false;
};

} // namespace smartinv::modules::autorefill
