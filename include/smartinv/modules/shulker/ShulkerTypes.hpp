#pragma once

#include "smartinv/inventory/ItemTypes.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace smartinv::modules::shulker {

inline constexpr int kShulkerSlotCount = 27;

enum class ShulkerAccessCapability : uint8_t {
    ReadOnly = 0,     // Capability A: client can read synced NBT, cannot mutate directly
    ReadAndWrite = 1, // Capability B: verified game/server direct Shulker transaction support
};

enum class ShulkerDataStatus : uint8_t {
    NoData = 0,       // Missing / unsynced NBT — MUST NOT be treated as empty
    Empty = 1,        // Verified valid NBT with 0 items
    HasItems = 2,     // Verified valid NBT with >= 1 item
};

struct ShulkerContents {
    ShulkerDataStatus status = ShulkerDataStatus::NoData;
    std::string customName;
    std::string color;
    std::string dataHash;
    std::array<inventory::ItemStackData, kShulkerSlotCount> slots{};
    int usedSlots = 0;

    [[nodiscard]] bool hasValidData() const noexcept {
        return status != ShulkerDataStatus::NoData;
    }
};

struct ShulkerSearchResult {
    int inventorySlot = -1;
    int shulkerSlot = -1;
    std::string shulkerName;
    std::string shulkerColor;
    inventory::ItemStackData item;
    ShulkerAccessCapability capability = ShulkerAccessCapability::ReadOnly;
};

} // namespace smartinv::modules::shulker
