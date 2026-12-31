#pragma once

#include "smartinv/config/ModConfig.hpp"

namespace smartinv::modules::autorefill {

using AutoRefillConfig = config::AutoRefillConfig;

// Mandatory Auto Refill State Machine (Section 22)
enum class AutoRefillState : uint8_t {
    IDLE = 0,
    TRACKING,
    TRIGGER_DETECTED,
    GUARD_VALIDATION,
    SEARCHING,
    MATCHING,
    RANKING,
    PREPARING_TRANSACTION,
    EXECUTING,
    VERIFYING,
    COOLDOWN,
    SUPPRESSED,
    CANCELLED,
};

enum class TriggerKind : uint8_t {
    None = 0,
    DepletionToEmpty,        // Trigger 1
    ConsumableContainer,     // Trigger 2a (Potion/Honey -> Bottle, Stew/Soup -> Bowl)
    EmptyBucket,             // Trigger 2b (Water/Lava/Milk/Snow/Fish/Mob Bucket -> Bucket)
    EquipmentBreak,          // Trigger 3 (Tool/Weapon/Shield broke from durability)
    ToolSaveThreshold,       // Trigger 4 (Remaining durability <= threshold)
};

} // namespace smartinv::modules::autorefill
