#include "smartinv/sdk/MinecraftAdapter.hpp"

#include "smartinv/utils/Logger.hpp"

#include <cstring>
#include <string_view>

namespace smartinv::sdk {

namespace {

template <typename T>
T readField(const void* base, size_t offset) noexcept {
    T v{};
    std::memcpy(&v, static_cast<const unsigned char*>(base) + offset, sizeof(T));
    return v;
}

bool isValidPtr(const void* p) noexcept {
    const auto addr = reinterpret_cast<uintptr_t>(p);
    return addr >= 65536u && (addr % 8u) == 0u;
}

} // namespace

MinecraftAdapter::MinecraftAdapter()
    : mInventoryAdapter(mSymbols) {}

bool MinecraftAdapter::initialize() {
    std::lock_guard lock(mMutex);
    mSymbols = VersionAdapter::resolveForCurrentProcess();
    mCapabilities = VersionAdapter::evaluateCapabilities(mSymbols);
    utils::Logger::info("MinecraftAdapter initialized: %s", mCapabilities.summary().c_str());
    return mCapabilities.buildIdMatched;
}

void MinecraftAdapter::shutdown() {
    std::lock_guard lock(mMutex);
    mLocalPlayer = nullptr;
    mActiveScreen = nullptr;
    mLastTick = 0;
    ++mRevision;
}

void MinecraftAdapter::updateCurrentLocalPlayer(void* localPlayer, uint64_t tick) {
    std::lock_guard lock(mMutex);
    mLocalPlayer = localPlayer;
    mLastTick = tick;
    ++mRevision;
}

void MinecraftAdapter::updateActiveContainerScreen(void* screen) {
    std::lock_guard lock(mMutex);
    mActiveScreen = screen;
    ++mRevision;
}

void MinecraftAdapter::clearSessionState() {
    std::lock_guard lock(mMutex);
    mLocalPlayer = nullptr;
    mActiveScreen = nullptr;
    ++mRevision;
}

bool MinecraftAdapter::canSelectHotbarSlot() const noexcept {
    return mCapabilities.canSelectHotbarSlot;
}

bool MinecraftAdapter::canExecuteSlotOperation(const inventory::SlotOperation& op) const noexcept {
    if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) {
        return mCapabilities.canSelectHotbarSlot;
    }
    return mCapabilities.canExecuteGameplaySlotTransaction;
}

bool MinecraftAdapter::readBlockContextFromGameMode(
    void* gameMode, const void* blockPos, BlockContext& out) const {
    out = BlockContext{};
    if (!mCapabilities.canReadBlock || !isValidPtr(gameMode) || !isValidPtr(blockPos)) {
        return false;
    }

    const auto& off = VersionAdapter::offsets();
    void* player = readField<void*>(gameMode, off.gameModePlayer);
    if (!isValidPtr(player)) return false;

    using GetBlockSourceFn = void* (*)(void*);
    void* blockSource = reinterpret_cast<GetBlockSourceFn>(mSymbols.actorGetDimensionBlockSource)(player);
    if (!isValidPtr(blockSource)) return false;

    using GetBlockFn = const void* (*)(void*, const void*);
    const void* block = reinterpret_cast<GetBlockFn>(mSymbols.blockSourceGetBlock)(blockSource, blockPos);
    if (!isValidPtr(block)) return false;

    if (mSymbols.blockIsAir) {
        using IsAirFn = bool (*)(const void*);
        if (reinterpret_cast<IsAirFn>(mSymbols.blockIsAir)(block)) {
            return false;
        }
    }

    const void* legacy = readField<const void*>(block, off.blockLegacyPtr);
    if (!isValidPtr(legacy)) return false;

    const void* hashedName = static_cast<const unsigned char*>(legacy) + off.blockLegacyFullName;
    using GetStringViewFn = std::string_view (*)(const void*);
    std::string_view rawName = reinterpret_cast<GetStringViewFn>(mSymbols.hashedStringGetStringView)(hashedName);
    if (rawName.empty() || rawName.size() > 192) {
        return false;
    }

    out = BlockAdapter::inferFromBlockId(rawName);
    utils::Logger::debug("readBlockContextFromGameMode: block=%s", out.blockId.c_str());
    if (mSymbols.blockGetDestroySpeed) {
        using GetHardnessFn = float (*)(const void*);
        const float hardness = reinterpret_cast<GetHardnessFn>(mSymbols.blockGetDestroySpeed)(block);
        out.hardness = hardness;
        if (hardness < 0.0f) {
            out.unbreakable = true;
        } else if (hardness == 0.0f) {
            out.instantBreak = true;
        }
    }
    return true;
}

bool MinecraftAdapter::readAuthoritativeSnapshot(inventory::InventorySnapshot& out) {
    std::lock_guard lock(mMutex);
    if (!mLocalPlayer || !mCapabilities.canReadInventory) {
        out.valid = false;
        return false;
    }
    const bool ok = mInventoryAdapter.readPlayerInventory(mLocalPlayer, out);
    if (ok) {
        out.player.tick = mLastTick;
        out.player.guiOpen = (mActiveScreen != nullptr);
        out.player.containerOpen = (mActiveScreen != nullptr);
        out.revision = mRevision;
    }
    return ok;
}

bool MinecraftAdapter::executeOperation(const inventory::SlotOperation& op) {
    if (!canExecuteSlotOperation(op)) {
        return false;
    }

    if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) {
        if (!inventory::isHotbarSlot(op.toSlot)) return false;
        void* player = nullptr;
        {
            std::lock_guard lock(mMutex);
            player = mLocalPlayer;
        }
        if (!isValidPtr(player) || !mSymbols.playerInventorySelectSlot) return false;

        const auto& off = VersionAdapter::offsets();
        void* proxy = readField<void*>(player, off.playerInventoryProxy);
        if (!isValidPtr(proxy)) return false;

        // Verified 1.26.71.1 ARM64: bool PlayerInventory::selectSlot(int slot, uint8_t containerId)
        // Updates mSelected (+0x10) and sends MobEquipmentPacket to keep client & server in sync.
        using SelectSlotFn = bool (*)(void*, int, uint8_t);
        const bool ok = reinterpret_cast<SelectSlotFn>(mSymbols.playerInventorySelectSlot)(
            proxy, op.toSlot, 0 /* ContainerID::Inventory */);
        if (ok) {
            std::lock_guard lock(mMutex);
            ++mRevision;
        }
        return ok;
    }

    // Strictly refuse unverified outside-container slot mutations (Zero Item Loss / Zero Duplication).
    return false;
}

} // namespace smartinv::sdk
