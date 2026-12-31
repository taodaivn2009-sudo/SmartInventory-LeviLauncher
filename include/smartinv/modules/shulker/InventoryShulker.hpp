#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/events/EventBus.hpp"
#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/modules/shulker/ShulkerCache.hpp"
#include "smartinv/modules/shulker/ShulkerSearch.hpp"
#include "smartinv/modules/shulker/ShulkerTypes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace smartinv::modules::shulker {

struct ShulkerPreviewState {
    bool active = false;
    int inventorySlot = -1;
    ShulkerAccessCapability capability = ShulkerAccessCapability::ReadOnly;
    ShulkerContents contents{};
};

struct ShulkerMutationResult {
    bool allowed = false;
    bool executed = false;
    std::string reason;
};

class InventoryShulker {
public:
    InventoryShulker(events::EventBus& eventBus, ShulkerAccessCapability capability = ShulkerAccessCapability::ReadOnly);

    void setCapability(ShulkerAccessCapability cap) noexcept { mCapability = cap; }
    [[nodiscard]] ShulkerAccessCapability capability() const noexcept { return mCapability; }

    // Read-only preview (NEVER mutates inventory)
    [[nodiscard]] ShulkerPreviewState previewShulker(
        const config::ShulkerConfig& cfg,
        const inventory::InventorySnapshot& snap,
        int inventorySlot,
        const ShulkerContentProvider& provider);

    void closePreview() noexcept;
    [[nodiscard]] const ShulkerPreviewState& activePreview() const noexcept { return mPreview; }

    // Search across all shulkers in player inventory
    [[nodiscard]] std::vector<ShulkerSearchResult> search(
        const config::ShulkerConfig& cfg,
        const inventory::InventorySnapshot& snap,
        std::string_view query,
        const ShulkerContentProvider& provider);

    [[nodiscard]] std::vector<ShulkerSearchResult> searchToolsForAutoTool(
        const config::ShulkerConfig& cfg,
        const inventory::InventorySnapshot& snap,
        const std::function<bool(const inventory::ItemStackData&)>& toolPredicate,
        const ShulkerContentProvider& provider);

    // Validates all safety rules (Section 29) before attempting any direct Shulker transaction.
    // Under Capability A (ReadOnly), always refuses cleanly without modifying client memory.
    [[nodiscard]] ShulkerMutationResult validateDirectTransfer(
        const inventory::InventorySnapshot& snap,
        int shulkerInventorySlot,
        int shulkerInnerSlot,
        int targetPlayerSlot,
        bool isInsert,
        const std::string& expectedShulkerHash,
        const ShulkerContents& currentContents) const;

    void onInventoryRevisionChanged(uint64_t newRevision);
    void onLifecycleReset();

private:
    events::EventBus& mEventBus;
    ShulkerAccessCapability mCapability;
    ShulkerCache mCache;
    ShulkerSearch mSearch;
    ShulkerPreviewState mPreview{};
};

} // namespace smartinv::modules::shulker
