#pragma once

#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"
#include "smartinv/modules/autorefill/ConsumptionEventTracker.hpp"
#include "smartinv/modules/autorefill/HandStateTracker.hpp"

namespace smartinv::modules::autorefill {

struct DetectedTrigger {
    TriggerKind kind = TriggerKind::None;
    inventory::HandType hand = inventory::HandType::Mainhand;
    int handLogicalSlot = 0;
    inventory::ItemStackData referenceItem{}; // prevItem for depletion/break/transform; currItem for ToolSave
    bool requiresConsumptionFlag = false;
    std::string reason;
};

class TriggerDetector {
public:
    [[nodiscard]] static DetectedTrigger detect(
        const AutoRefillConfig& cfg,
        inventory::HandType hand,
        const TrackedHandState& state,
        const ConsumptionEventTracker& consumptionTracker,
        uint64_t currentTick);
};

} // namespace smartinv::modules::autorefill
