#include "smartinv/modules/autorefill/HandStateTracker.hpp"

namespace smartinv::modules::autorefill {

void HandStateTracker::update(const inventory::InventorySnapshot& snap) {
    if (!snap.valid || !snap.player.playerValid) return;

    const int selected = snap.player.selectedHotbarSlot;
    if (mCurrHotbarSlot < 0) {
        mPrevHotbarSlot = selected;
        mCurrHotbarSlot = selected;
        mHotbarSlotChanged = false;
    } else {
        mPrevHotbarSlot = mCurrHotbarSlot;
        mCurrHotbarSlot = selected;
        mHotbarSlotChanged = (mPrevHotbarSlot != mCurrHotbarSlot);
    }

    // Update Mainhand
    if (!mMainhand.initialized) {
        mMainhand.initialized = true;
        mMainhand.slotIndex = selected;
        mMainhand.prevItem = snap.mainhand();
        mMainhand.currItem = snap.mainhand();
        mMainhand.lastUpdatedTick = snap.player.tick;
    } else {
        mMainhand.prevItem = mMainhand.currItem;
        mMainhand.currItem = snap.mainhand();
        mMainhand.slotIndex = selected;
        mMainhand.lastUpdatedTick = snap.player.tick;
    }

    // Update Offhand
    if (!mOffhand.initialized) {
        mOffhand.initialized = true;
        mOffhand.slotIndex = inventory::kOffhandSlotIndex;
        mOffhand.prevItem = snap.offhand;
        mOffhand.currItem = snap.offhand;
        mOffhand.lastUpdatedTick = snap.player.tick;
    } else {
        mOffhand.prevItem = mOffhand.currItem;
        mOffhand.currItem = snap.offhand;
        mOffhand.slotIndex = inventory::kOffhandSlotIndex;
        mOffhand.lastUpdatedTick = snap.player.tick;
    }
}

void HandStateTracker::syncHandAfterInternalChange(
    inventory::HandType hand, const inventory::InventorySnapshot& snap) {
    if (!snap.valid) return;
    if (hand == inventory::HandType::Mainhand) {
        mMainhand.slotIndex = snap.player.selectedHotbarSlot;
        mMainhand.prevItem = snap.mainhand();
        mMainhand.currItem = snap.mainhand();
        mMainhand.lastUpdatedTick = snap.player.tick;
    } else {
        mOffhand.slotIndex = inventory::kOffhandSlotIndex;
        mOffhand.prevItem = snap.offhand;
        mOffhand.currItem = snap.offhand;
        mOffhand.lastUpdatedTick = snap.player.tick;
    }
}

void HandStateTracker::reset() {
    mMainhand = TrackedHandState{};
    mOffhand = TrackedHandState{};
    mPrevHotbarSlot = -1;
    mCurrHotbarSlot = -1;
    mHotbarSlotChanged = false;
}

} // namespace smartinv::modules::autorefill
