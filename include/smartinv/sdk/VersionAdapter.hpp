#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace smartinv::sdk {

inline constexpr const char* kTargetMinecraftVersion = "1.26.71.1";

// Verified GNU Build-ID for Minecraft Bedrock Edition 1.26.71.1 ARM64-v8a
inline constexpr std::array<unsigned char, 20> kExpectedBuildId_1_26_71_1 = {
    0xfe, 0x42, 0xaf, 0x05, 0x77, 0x97, 0x17, 0x40, 0xc9, 0x2f,
    0xf1, 0x8c, 0xd3, 0x29, 0x78, 0xef, 0x42, 0x87, 0xd8, 0x24
};

struct VerifiedTarget {
    uintptr_t rva = 0;
    uint64_t expectedPrologue = 0;
};

struct VersionOffsets {
    // Player / Inventory layout (verified 1.26.71.1 ARM64)
    size_t playerInventoryProxy = 0x5A8;
    size_t playerInventoryContainer = 0xB8;
    size_t fillingContainerItemsBegin = 0x140;
    size_t fillingContainerItemsEnd = 0x148;
    size_t itemStackSize = 0x98;
    size_t itemStackItemCounter = 0x08;
    size_t itemStackUserData = 0x10;
    size_t itemStackCount = 0x22;
    size_t itemStackValid = 0x23;
    size_t itemNumericId = 0x8A;
    size_t itemDescriptionId = 0x90;

    // CompoundTag / NBT tree layout (verified 1.26.71.1 ARM64)
    size_t compoundTagTreeRoot = 0x08;
    size_t compoundTagTreeEnd = 0x10;
    size_t nbtNodePayload = 0x38;
    size_t nbtNodeNumericValue = 0x40;
    size_t nbtNodeType = 0x60;

    // Verified function RVAs + prologues for 1.26.71.1 ARM64
    VerifiedTarget localPlayerNormalTick{0x0a4f8d0c, 0xa9017bfdfc190fe8ULL};
    VerifiedTarget containerScreenTick{0x0921d77c, 0xfd002be8d102c3ffULL};
    VerifiedTarget containerTakeAll{0x0921e9c8, 0xa9037bfdd101c3ffULL};
    VerifiedTarget containerPlaceAll{0x0921ecf0, 0xa90c7bfdd10403ffULL};
    VerifiedTarget containerLeave{0x0921e280, 0xf9000bf3a9be7bfdULL};
    VerifiedTarget containerTryExit{0x09dd8604, 0xa9097bfdd10303ffULL};
    uintptr_t gameCursorRva = 0x141b0030;
};

struct RuntimeCapabilities {
    bool buildIdMatched = false;
    bool playerTickHooked = false;
    bool containerScreenHooked = false;
    bool canReadInventory = false;
    bool canReadOffhand = false;
    bool canReadItemNbt = false;
    bool canReadDurability = false;
    bool canHookGameMode = false;
    bool canReadShulkerNbt = false;
    bool canSelectHotbarSlot = false;
    bool canExecuteContainerTransaction = false;
    bool canExecuteGameplaySlotTransaction = false;
    bool canMutateShulkerDirect = false; // Capability B: false in vanilla Bedrock 1.26.71.1

    [[nodiscard]] std::string summary() const;
};

struct ResolvedSymbols {
    uintptr_t imageBase = 0;
    bool buildIdMatched = false;

    void* localPlayerNormalTick = nullptr;
    void* containerScreenTick = nullptr;
    void* containerScreenGetItemStack = nullptr;
    void* containerScreenDtor = nullptr;
    void* containerTakeAll = nullptr;
    void* containerPlaceAll = nullptr;
    void* containerLeave = nullptr;
    void* containerTryExit = nullptr;
    void* gameCursor = nullptr;

    // Signature-resolved symbols (resolved via pl::memory::resolveSignatures)
    void* actorGetOffhandSlot = nullptr;
    void* itemGetMaxDamage = nullptr;
    void* itemStackBaseGetDamageValue = nullptr;
    void* itemStackBaseGetRawNameId = nullptr;
    void* itemGetDescriptionId = nullptr;
    void* nbtTreeFind = nullptr;
    void* itemStackFromTag = nullptr;
    void* itemStackDtor = nullptr;
    void* gameModeStartDestroyBlock = nullptr;
    void* gameModeStopDestroyBlock = nullptr;
    void* gameModeUseItem = nullptr;
    void* gameModeUseItemOn = nullptr;
    void* gameModeStartBuildBlock = nullptr;
    void* gameModeAttack = nullptr;
    void* blockSourceGetBlock = nullptr;
    void* localPlayerChangeDimension = nullptr;
};

class VersionAdapter {
public:
    static const VersionOffsets& offsets() noexcept;
    static ResolvedSymbols resolveForCurrentProcess();
    static RuntimeCapabilities evaluateCapabilities(const ResolvedSymbols& syms) noexcept;
};

} // namespace smartinv::sdk
