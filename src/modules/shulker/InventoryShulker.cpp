#include "smartinv/modules/shulker/InventoryShulker.hpp"

#include "smartinv/modules/shulker/ShulkerRecognizer.hpp"

namespace smartinv::modules::shulker {

InventoryShulker::InventoryShulker(events::EventBus& eventBus, ShulkerAccessCapability capability)
    : mEventBus(eventBus), mCapability(capability), mSearch(mCache) {}

ShulkerPreviewState InventoryShulker::previewShulker(
    const config::ShulkerConfig& cfg,
    const inventory::InventorySnapshot& snap,
    int inventorySlot,
    const ShulkerContentProvider& provider) {
    mPreview = ShulkerPreviewState{};
    if (!cfg.enabled || !cfg.previewEnabled || !snap.valid) return mPreview;

    const auto* item = snap.getSlot(inventorySlot);
    if (!item || !ShulkerRecognizer::isShulkerBox(*item)) return mPreview;

    mCache.invalidateIfRevisionChanged(snap.revision);
    ShulkerContents contents{};
    if (auto cached = mCache.get(inventorySlot, snap.revision, item->shulkerDataHash)) {
        contents = *cached;
    } else if (provider) {
        contents = provider(inventorySlot, *item);
        if (contents.color.empty()) contents.color = ShulkerRecognizer::detectColor(*item);
        if (contents.customName.empty()) contents.customName = item->customName;
        if (contents.dataHash.empty()) contents.dataHash = item->shulkerDataHash;
        mCache.put(inventorySlot, snap.revision, item->shulkerDataHash, contents);
    } else {
        // No provider / no synced data -> strictly mark NoData (NEVER treat as Empty!)
        contents.status = ShulkerDataStatus::NoData;
        contents.color = ShulkerRecognizer::detectColor(*item);
        contents.customName = item->customName;
    }

    mPreview.active = true;
    mPreview.inventorySlot = inventorySlot;
    mPreview.capability = mCapability;
    mPreview.contents = std::move(contents);
    return mPreview;
}

void InventoryShulker::closePreview() noexcept {
    mPreview = ShulkerPreviewState{};
}

std::vector<ShulkerSearchResult> InventoryShulker::search(
    const config::ShulkerConfig& cfg,
    const inventory::InventorySnapshot& snap,
    std::string_view query,
    const ShulkerContentProvider& provider) {
    if (!cfg.enabled || !cfg.searchEnabled) return {};
    return mSearch.searchByQuery(snap, query, mCapability, provider);
}

std::vector<ShulkerSearchResult> InventoryShulker::searchToolsForAutoTool(
    const config::ShulkerConfig& cfg,
    const inventory::InventorySnapshot& snap,
    const std::function<bool(const inventory::ItemStackData&)>& toolPredicate,
    const ShulkerContentProvider& provider) {
    if (!cfg.enabled || !cfg.allowAutoToolSearch) return {};
    return mSearch.searchByPredicate(snap, toolPredicate, mCapability, provider);
}

ShulkerMutationResult InventoryShulker::validateDirectTransfer(
    const inventory::InventorySnapshot& snap,
    int shulkerInventorySlot,
    int shulkerInnerSlot,
    int targetPlayerSlot,
    bool isInsert,
    const std::string& expectedShulkerHash,
    const ShulkerContents& currentContents) const {
    // Section 28: Capability A (Read Only) MUST refuse all write mutations
    if (mCapability != ShulkerAccessCapability::ReadAndWrite) {
        return {false, false, "Read Only: Minecraft Bedrock 1.26.71.1 does not expose a vanilla direct-shulker write transaction"};
    }
    if (!snap.valid || !snap.player.playerValid || !snap.player.inventorySynced) {
        return {false, false, "Inventory snapshot is invalid or unsynced"};
    }
    if (shulkerInnerSlot < 0 || shulkerInnerSlot >= kShulkerSlotCount) {
        return {false, false, "Shulker inner slot out of range"};
    }
    if (shulkerInventorySlot == targetPlayerSlot) {
        return {false, false, "Cannot transfer to/from the Shulker box's own slot"};
    }

    // 1 & 2. Verify Shulker still exists at the exact slot
    const auto* shulkerItem = snap.getSlot(shulkerInventorySlot);
    if (!shulkerItem || !ShulkerRecognizer::isShulkerBox(*shulkerItem)) {
        return {false, false, "Shulker box moved or removed from inventory slot"};
    }

    // 3. Verify Shulker content hash has not changed
    if (!expectedShulkerHash.empty() && shulkerItem->shulkerDataHash != expectedShulkerHash) {
        return {false, false, "Shulker contents changed since GUI opened (stale cache)"};
    }
    if (!currentContents.hasValidData()) {
        return {false, false, "Shulker content data is missing"};
    }

    const auto* playerItem = snap.getSlot(targetPlayerSlot);
    if (!playerItem) {
        return {false, false, "Target player slot out of range"};
    }
    const auto& innerItem = currentContents.slots[static_cast<size_t>(shulkerInnerSlot)];

    if (isInsert) {
        if (playerItem->isEmpty()) {
            return {false, false, "Source player slot is empty"};
        }
        // 8. Container rules: NEVER nest Shulker inside Shulker
        if (!ShulkerRecognizer::canInsertIntoShulker(*playerItem)) {
            return {false, false, "Item cannot be inserted into a Shulker box"};
        }
        if (!innerItem.isEmpty()) {
            if (innerItem.itemId != playerItem->itemId) {
                return {false, false, "Shulker destination slot occupied by different item"};
            }
            if (static_cast<int>(innerItem.count) + static_cast<int>(playerItem->count) >
                static_cast<int>(innerItem.maxStackSize)) {
                return {false, false, "Transfer would exceed max stack size"};
            }
        }
    } else {
        if (innerItem.isEmpty()) {
            return {false, false, "Shulker source slot is empty"};
        }
        if (!playerItem->isEmpty()) {
            if (playerItem->itemId != innerItem.itemId) {
                return {false, false, "Player destination slot occupied by different item"};
            }
            if (static_cast<int>(playerItem->count) + static_cast<int>(innerItem.count) >
                static_cast<int>(playerItem->maxStackSize)) {
                return {false, false, "Extraction would exceed max stack size"};
            }
        }
    }

    return {true, false, "Validated for Capability B transaction"};
}

void InventoryShulker::onInventoryRevisionChanged(uint64_t newRevision) {
    mCache.invalidateIfRevisionChanged(newRevision);
}

void InventoryShulker::onLifecycleReset() {
    mCache.clear();
    mPreview = ShulkerPreviewState{};
}

} // namespace smartinv::modules::shulker
