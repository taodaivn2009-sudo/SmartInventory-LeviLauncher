#pragma once

#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/ItemTypes.hpp"

#include <cstdint>
#include <string>

namespace smartinv::modules::autorefill {

struct ConsumptionFlag {
    bool valid = false;
    events::ConsumptionAction action = events::ConsumptionAction::None;
    int slotIndex = -1;
    std::string itemId;
    uint64_t createdTick = 0;
    uint64_t expiresAtTick = 0; // max 2-3 ticks per Section 17.6
};

class ConsumptionEventTracker {
public:
    static constexpr uint64_t kMaxFlagLifetimeTicks = 3;

    void recordConsumption(
        inventory::HandType hand,
        events::ConsumptionAction action,
        int slotIndex,
        std::string_view itemId,
        uint64_t currentTick);

    [[nodiscard]] bool hasValidFlag(
        inventory::HandType hand,
        int expectedSlotIndex,
        std::string_view expectedItemId,
        uint64_t currentTick) const noexcept;

    void consumeFlag(inventory::HandType hand) noexcept;
    void expireOldFlags(uint64_t currentTick) noexcept;
    void clear() noexcept;

private:
    ConsumptionFlag mMainhandFlag{};
    ConsumptionFlag mOffhandFlag{};
};

} // namespace smartinv::modules::autorefill
