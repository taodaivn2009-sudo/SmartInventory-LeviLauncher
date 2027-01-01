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
    uint64_t expectedPostPrologue = 0; // Bytes at +0x18 (unaffected by 16-byte ARM64 hook trampolines)
};

struct VersionOffsets {
    // Player / Inventory layout (verified 1.26.71.1 ARM64)
    size_t playerName = 0xB40;                       // std::string Player::mName
    size_t playerInventoryProxy = 0x5A8;
    size_t playerInventorySelectedSlot = 0x10;         // int32_t mSelected (0..8)
    size_t playerInventorySelectedContainerId = 0xB0;  // uint8_t mSelectedContainerId (0 = Inventory)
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

    // GameMode & Block layout (verified 1.26.71.1 ARM64)
    size_t gameModePlayer = 0x08;            // Player* GameMode::mPlayer
    size_t blockLegacyPtr = 0x68;            // const BlockLegacy* Block::mLegacyBlock
    size_t blockLegacyFullName = 0xD0;       // HashedString BlockLegacy::mNameInfo.mFullName

    // CompoundTag / NBT tree layout (verified 1.26.71.1 ARM64)
    size_t compoundTagTreeRoot = 0x08;
    size_t compoundTagTreeEnd = 0x10;
    size_t nbtNodePayload = 0x38;
    size_t nbtNodeNumericValue = 0x40;
    size_t nbtNodeType = 0x60;

    // Verified function RVAs + 64-bit prologues (+0x00) & post-trampoline words (+0x18) for 1.26.71.1 ARM64
    VerifiedTarget localPlayerNormalTick{0x0a4f8d0c, 0xa9017bfdfc190fe8ULL, 0x910043fda9064ff4ULL};
    VerifiedTarget playerNormalTick{0x0fc275d8, 0xa9016ffca9ba7bfdULL, 0xd108c3ff910003fdULL};
    VerifiedTarget actorIsClientSide{0x0f590280, 0xb4000080f940f800ULL, 0xf9411808d65f03c0ULL};
    VerifiedTarget itemStackCopyCtor{0x1000aae4, 0xf9000bf5a9bd7bfdULL, 0xf001f48897fffe11ULL};
    VerifiedTarget itemStackFromTag{0x1000c358, 0xa90b7bfdd103c3ffULL, 0xaa0803f3d53bd055ULL};
    VerifiedTarget itemStackSetCount{0x1000e690, 0xa9047bfdd101c3ffULL, 0x2a0103f4aa0003f3ULL};
    VerifiedTarget itemStackDtor{0x100185d4, 0xf9000bf5a9bd7bfdULL, 0x91390108f001f408ULL};
    uintptr_t emptyItemRva = 0x1431b398;             // ItemStack::EMPTY_ITEM
    VerifiedTarget playerInventorySelectSlot{0x0fb024c4, 0xa90167fca9bb7bfdULL, 0xd53bd056d109c3ffULL};
    VerifiedTarget actorGetDimensionBlockSource{0x0f585cfc, 0xa9014ff4a9be7bfdULL, 0xaa0003f4f940f273ULL};
    VerifiedTarget actorGetOffhandSlot{0x0f59eb58, 0x910003fda9bf7bfdULL, 0xa8c17bfd52800021ULL};
    VerifiedTarget blockSourceGetBlock{0x0fcc5b6c, 0xa9017bfdd10103ffULL, 0xf90007e8f94016c8ULL};
    VerifiedTarget blockIsAir{0x103a490c, 0x17fc52cdf9403400ULL, 0xf9403408d65f03c0ULL};
    VerifiedTarget blockGetDestroySpeed{0x103a5134, 0x141118179101e000ULL, 0xaa0103f39101e000ULL};
    VerifiedTarget hashedStringGetStringView{0x1364d410, 0xa9027bfdd10103ffULL, 0xb9402009f81f83a9ULL};
    VerifiedTarget itemGetMaxDamage{0x0fff3108, 0xb40000c8f9400408ULL, 0x2a1f03e0d61f0020ULL};
    VerifiedTarget itemStackBaseGetDamageValue{0x119a55d0, 0xd65f03c079404000ULL, 0xa9bd7bfdb40002a8ULL};
    VerifiedTarget itemStackBaseGetRawNameId{0x10010420, 0xa9027bfdd10143ffULL, 0xf94016a8aa0803f3ULL};
    VerifiedTarget itemGetDescriptionId{0x0ffec8f8, 0xd65f03c091024000ULL, 0x94d982bfaa0803f3ULL};
    VerifiedTarget gameModeStartDestroyBlock{0x0f9c2b40, 0xa9017bfdd10183ffULL, 0xd53bd059910043fdULL};
    VerifiedTarget gameModeContinueDestroyBlock{0x0f9c3464, 0x6d0723e9d10383ffULL, 0xa90d4ff4a90c57f6ULL};
    VerifiedTarget gameModeStopDestroyBlock{0x0f9c3d58, 0xf9000bf3a9be7bfdULL, 0xf9402508f9400008ULL};
    VerifiedTarget gameModeUseItem{0x0f9c5bac, 0xa9015ffca9bc7bfdULL, 0xaa0003f4d53bd057ULL};
    VerifiedTarget gameModeUseItemOn{0x0f9c4d1c, 0xa9016ffca9ba7bfdULL, 0xd11503ff910003fdULL};
    // GameMode::_attack (0x0f9c27a8) — NOT the 12-byte wrapper GameMode::attack (0x0f9c279c)!
    VerifiedTarget gameModeAttack{0x0f9c27a8, 0xa9187bfdd10743ffULL, 0xd53bd058910603fdULL};
    VerifiedTarget localPlayerChangeDimension{0x0a5006b0, 0xa90a7bfdd10403ffULL, 0x910283fda90f4ff4ULL};
    VerifiedTarget containerScreenTick{0x0921d77c, 0xfd002be8d102c3ffULL, 0x910183fda90a4ff4ULL};
    VerifiedTarget containerTakeAll{0x0921e9c8, 0xa9037bfdd101c3ffULL, 0x2a0203f4d53bd057ULL};
    VerifiedTarget containerPlaceAll{0x0921ecf0, 0xa90c7bfdd10403ffULL, 0x2a0203f4d53bd057ULL};
    VerifiedTarget containerLeave{0x0921e280, 0xf9000bf3a9be7bfdULL, 0x9423f5ad2a1f03e1ULL};
    VerifiedTarget containerTryExit{0x09dd8604, 0xa9097bfdd10303ffULL, 0xf9401688aa0003f3ULL};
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
    bool canReadBlock = false;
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
    void* playerNormalTick = nullptr;
    void* actorIsClientSide = nullptr;
    void* itemStackCopyCtor = nullptr;
    void* itemStackSetCount = nullptr;
    void* itemStackDtor = nullptr;
    const void* emptyItem = nullptr;
    void* playerInventorySelectSlot = nullptr;
    void* actorGetDimensionBlockSource = nullptr;
    void* blockIsAir = nullptr;
    void* blockGetDestroySpeed = nullptr;
    void* hashedStringGetStringView = nullptr;
    void* containerScreenTick = nullptr;
    void* containerScreenGetItemStack = nullptr;
    void* containerScreenDtor = nullptr;
    void* containerTakeAll = nullptr;
    void* containerPlaceAll = nullptr;
    void* containerLeave = nullptr;
    void* containerTryExit = nullptr;
    void* gameCursor = nullptr;

    // Verified direct-RVA / signature-resolved symbols
    void* actorGetOffhandSlot = nullptr;
    void* itemGetMaxDamage = nullptr;
    void* itemStackBaseGetDamageValue = nullptr;
    void* itemStackBaseGetRawNameId = nullptr;
    void* itemGetDescriptionId = nullptr;
    void* nbtTreeFind = nullptr;
    void* itemStackFromTag = nullptr;
    void* gameModeStartDestroyBlock = nullptr;
    void* gameModeContinueDestroyBlock = nullptr;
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
