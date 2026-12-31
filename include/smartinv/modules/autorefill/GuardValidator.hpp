#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/inventory/TransactionManager.hpp"
#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"
#include "smartinv/modules/autorefill/HandStateTracker.hpp"

#include <cstdint>
#include <string>

namespace smartinv::modules::autorefill {

struct GuardContext {
    bool manualDropRecent = false;
    bool manualOffhandSwapRecent = false;
    uint64_t mainhandCooldownUntilTick = 0;
    uint64_t offhandCooldownUntilTick = 0;
};

struct GuardValidationResult {
    bool passed = false;
    std::string blockReason;
};

class GuardValidator {
public:
    [[nodiscard]] static GuardValidationResult validate(
        const AutoRefillConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const HandStateTracker& handTracker,
        const inventory::TransactionManager& txManager,
        const GuardContext& ctx,
        inventory::HandType hand);
};

} // namespace smartinv::modules::autorefill
