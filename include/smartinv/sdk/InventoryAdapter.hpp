#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/modules/shulker/ShulkerTypes.hpp"
#include "smartinv/sdk/VersionAdapter.hpp"

#include <vector>

namespace smartinv::sdk {

class InventoryAdapter {
public:
    explicit InventoryAdapter(const ResolvedSymbols& syms);

    [[nodiscard]] bool readItemStack(const void* nativeStack, inventory::ItemStackData& out) const;
    [[nodiscard]] bool readPlayerInventory(const void* localPlayer, inventory::InventorySnapshot& out) const;
    [[nodiscard]] bool readShulkerContents(const void* nativeStack, modules::shulker::ShulkerContents& out) const;

private:
    bool readEnchantsFromCompound(void* userData, std::vector<inventory::Enchantment>& out) const;
    bool readCustomNameFromCompound(void* userData, std::string& out) const;

    const ResolvedSymbols& mSyms;
};

} // namespace smartinv::sdk
