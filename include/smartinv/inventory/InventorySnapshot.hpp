#pragma once

#include "smartinv/inventory/ItemTypes.hpp"

#include <array>
#include <cstdint>

namespace smartinv::inventory {

enum class GameModeType : uint8_t {
    Survival = 0,
    Creative = 1,
    Adventure = 2,
    Spectator = 3,
    Unknown = 255,
};

struct PlayerStateSnapshot {
    bool playerValid = false;
    bool inventorySynced = false;
    bool guiOpen = false;
    bool containerOpen = false;
    bool isDead = false;
    bool justRespawned = false;
    bool isUnderwater = false;
    bool isAirborne = false;
    bool hasAquaAffinity = false;
    int hasteLevel = 0;
    int miningFatigueLevel = 0;
    GameModeType gameMode = GameModeType::Survival;
    int selectedHotbarSlot = 0;
    uint64_t tick = 0;
};

struct InventorySnapshot {
    std::array<ItemStackData, kTotalPlayerSlots> slots{};
    ItemStackData offhand{};
    ItemStackData cursor{};
    PlayerStateSnapshot player{};
    uint64_t revision = 0;
    bool valid = false;

    [[nodiscard]] const ItemStackData& mainhand() const noexcept {
        int idx = player.selectedHotbarSlot;
        if (idx < 0 || idx >= kHotbarEnd) idx = 0;
        return slots[static_cast<size_t>(idx)];
    }

    [[nodiscard]] const ItemStackData& getHand(HandType hand) const noexcept {
        return hand == HandType::Mainhand ? mainhand() : offhand;
    }

    [[nodiscard]] int handLogicalSlot(HandType hand) const noexcept {
        return hand == HandType::Mainhand ? player.selectedHotbarSlot : kOffhandSlotIndex;
    }

    [[nodiscard]] const ItemStackData* getSlot(int logicalSlot) const noexcept;
    [[nodiscard]] ItemStackData* getSlotMutable(int logicalSlot) noexcept;
};

} // namespace smartinv::inventory
