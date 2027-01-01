#include "smartinv/modules/autorefill/ConsumptionEventTracker.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

namespace smartinv::modules::autorefill {

void ConsumptionEventTracker::recordConsumption(
    inventory::HandType hand,
    events::ConsumptionAction action,
    int slotIndex,
    std::string_view itemId,
    uint64_t currentTick) {
    ConsumptionFlag& flag = (hand == inventory::HandType::Mainhand) ? mMainhandFlag : mOffhandFlag;
    flag.valid = (action != events::ConsumptionAction::None);
    flag.action = action;
    flag.slotIndex = slotIndex;
    flag.itemId = inventory::ItemClassifier::normalizeId(itemId);
    flag.createdTick = currentTick;
    // Eating food / drinking potions takes ~32 ticks after ItemUse begins;
    // PlaceBlock uses 8 ticks to absorb client->server packet latency without confusing manual drops
    const uint64_t ttl = (action == events::ConsumptionAction::ItemUse)
        ? 45u
        : ((action == events::ConsumptionAction::PlaceBlock) ? 8u : kMaxFlagLifetimeTicks);
    flag.expiresAtTick = currentTick + ttl;
}

bool ConsumptionEventTracker::hasValidFlag(
    inventory::HandType hand,
    int expectedSlotIndex,
    std::string_view expectedItemId,
    uint64_t currentTick) const noexcept {
    const ConsumptionFlag& flag = (hand == inventory::HandType::Mainhand) ? mMainhandFlag : mOffhandFlag;
    if (!flag.valid) return false;
    if (currentTick > flag.expiresAtTick) return false;
    if (flag.slotIndex != expectedSlotIndex) return false;
    if (!expectedItemId.empty() && !flag.itemId.empty()) {
        if (flag.itemId != inventory::ItemClassifier::normalizeId(expectedItemId)) {
            return false;
        }
    }
    return true;
}

void ConsumptionEventTracker::consumeFlag(inventory::HandType hand) noexcept {
    ConsumptionFlag& flag = (hand == inventory::HandType::Mainhand) ? mMainhandFlag : mOffhandFlag;
    flag = ConsumptionFlag{};
}

void ConsumptionEventTracker::expireOldFlags(uint64_t currentTick) noexcept {
    if (mMainhandFlag.valid && currentTick > mMainhandFlag.expiresAtTick) {
        mMainhandFlag = ConsumptionFlag{};
    }
    if (mOffhandFlag.valid && currentTick > mOffhandFlag.expiresAtTick) {
        mOffhandFlag = ConsumptionFlag{};
    }
}

void ConsumptionEventTracker::clear() noexcept {
    mMainhandFlag = ConsumptionFlag{};
    mOffhandFlag = ConsumptionFlag{};
}

} // namespace smartinv::modules::autorefill
