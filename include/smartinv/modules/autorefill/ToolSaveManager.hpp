#pragma once

#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/AtomicSlotExecutor.hpp"
#include "smartinv/inventory/ItemFingerprint.hpp"
#include "smartinv/modules/autorefill/AutoRefillConfig.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace smartinv::modules::autorefill {

struct SuppressedToolEntry {
    bool active = false;
    inventory::ItemFingerprint fingerprint{};
    int slotIndex = -1;
    uint64_t inventoryRevision = 0;
    int32_t recordedDamage = 0;
};

struct ToolSaveFallbackResult {
    bool movedToInventory = false;
    int destinationSlot = -1;
    bool suppressedWarningIssued = false;
    bool alreadySuppressed = false;
    std::string reason;
};

class ToolSaveManager {
public:
    ToolSaveManager(inventory::AtomicSlotExecutor& executor, events::EventBus& eventBus);

    // Tier 5 fallback when Trigger 4 fired and no valid replacement exists
    [[nodiscard]] ToolSaveFallbackResult handleNoReplacement(
        const inventory::InventorySnapshot& snap,
        inventory::HandType hand,
        int handLogicalSlot,
        const inventory::ItemStackData& endangeredTool);

    [[nodiscard]] bool isSuppressed(
        const inventory::InventorySnapshot& snap,
        inventory::HandType hand,
        int handLogicalSlot,
        const inventory::ItemStackData& tool) const noexcept;

    void refreshSuppression(
        const inventory::InventorySnapshot& snap,
        inventory::HandType hand,
        int handLogicalSlot,
        const inventory::ItemStackData& currentItem) noexcept;

    void clearSuppression(inventory::HandType hand) noexcept;
    void clearAll() noexcept;

private:
    SuppressedToolEntry& entryFor(inventory::HandType hand) noexcept {
        return hand == inventory::HandType::Mainhand ? mMainhandSuppressed : mOffhandSuppressed;
    }
    const SuppressedToolEntry& entryFor(inventory::HandType hand) const noexcept {
        return hand == inventory::HandType::Mainhand ? mMainhandSuppressed : mOffhandSuppressed;
    }

    inventory::AtomicSlotExecutor& mExecutor;
    events::EventBus& mEventBus;
    SuppressedToolEntry mMainhandSuppressed{};
    SuppressedToolEntry mOffhandSuppressed{};
};

} // namespace smartinv::modules::autorefill
