#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/modules/shulker/ShulkerCache.hpp"
#include "smartinv/modules/shulker/ShulkerTypes.hpp"

#include <functional>
#include <string_view>
#include <vector>

namespace smartinv::modules::shulker {

using ShulkerContentProvider = std::function<ShulkerContents(int inventorySlot, const inventory::ItemStackData& shulkerItem)>;

class ShulkerSearch {
public:
    explicit ShulkerSearch(ShulkerCache& cache);

    [[nodiscard]] std::vector<ShulkerSearchResult> searchByQuery(
        const inventory::InventorySnapshot& snap,
        std::string_view query,
        ShulkerAccessCapability capability,
        const ShulkerContentProvider& provider);

    [[nodiscard]] std::vector<ShulkerSearchResult> searchByPredicate(
        const inventory::InventorySnapshot& snap,
        const std::function<bool(const inventory::ItemStackData&)>& predicate,
        ShulkerAccessCapability capability,
        const ShulkerContentProvider& provider);

private:
    ShulkerContents resolveContents(
        int slot,
        const inventory::ItemStackData& item,
        uint64_t revision,
        const ShulkerContentProvider& provider);

    ShulkerCache& mCache;
};

} // namespace smartinv::modules::shulker
