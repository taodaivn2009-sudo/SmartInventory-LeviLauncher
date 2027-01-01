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
    mServerPlayer = nullptr;
    mActiveScreen = nullptr;
    mLocalPlayerName.clear();
    mLastTick = 0;
    ++mRevision;
}

void MinecraftAdapter::updateCurrentLocalPlayer(void* localPlayer, uint64_t tick) {
    std::lock_guard lock(mMutex);
    mLocalPlayer = localPlayer;
    mLastTick = tick;
    if (isValidPtr(localPlayer)) {
        const auto& nameRef = *reinterpret_cast<const std::string*>(
            static_cast<const unsigned char*>(localPlayer) + VersionAdapter::offsets().playerName);
        if (!nameRef.empty() && nameRef.size() <= 64) {
            mLocalPlayerName = nameRef;
        }
    }
    ++mRevision;
}

void MinecraftAdapter::updateCurrentServerPlayer(void* serverPlayer, uint64_t tick) {
    std::lock_guard lock(mMutex);
    mServerPlayer = serverPlayer;
    if (tick > mLastTick) mLastTick = tick;
    ++mRevision;
}

bool MinecraftAdapter::hasAuthoritativeServerPlayer() const noexcept {
    std::lock_guard lock(mMutex);
    return mServerPlayer != nullptr && mCapabilities.canExecuteGameplaySlotTransaction;
}

bool MinecraftAdapter::isHostServerPlayer(void* candidateServerPlayer) const {
    if (!isValidPtr(candidateServerPlayer)) return false;
    std::lock_guard lock(mMutex);
    if (mLocalPlayerName.empty()) return true; // Fallback if local name not yet read
    const auto& candName = *reinterpret_cast<const std::string*>(
        static_cast<const unsigned char*>(candidateServerPlayer) + VersionAdapter::offsets().playerName);
    if (candName.empty() || candName.size() > 64) return false;
    return candName == mLocalPlayerName;
}

void MinecraftAdapter::updateActiveContainerScreen(void* screen) {
    std::lock_guard lock(mMutex);
    mActiveScreen = screen;
    ++mRevision;
}

void MinecraftAdapter::clearSessionState() {
    std::lock_guard lock(mMutex);
    mLocalPlayer = nullptr;
    mServerPlayer = nullptr;
    mActiveScreen = nullptr;
    mLocalPlayerName.clear();
    ++mRevision;
}

bool MinecraftAdapter::canSelectHotbarSlot() const noexcept {
    return mCapabilities.canSelectHotbarSlot;
}

bool MinecraftAdapter::canExecuteSlotOperation(const inventory::SlotOperation& op) const noexcept {
    if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) {
        return mCapabilities.canSelectHotbarSlot;
    }
    return hasAuthoritativeServerPlayer();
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

bool MinecraftAdapter::readServerPlayerSnapshot(inventory::InventorySnapshot& out) {
    std::lock_guard lock(mMutex);
    if (!mServerPlayer || !mCapabilities.canReadInventory) {
        out.valid = false;
        return false;
    }
    const bool ok = mInventoryAdapter.readPlayerInventory(mServerPlayer, out);
    if (ok) {
        out.player.tick = mLastTick;
        out.player.guiOpen = (mActiveScreen != nullptr);
        out.player.containerOpen = (mActiveScreen != nullptr);
        out.revision = mRevision;
    }
    return ok;
}

bool MinecraftAdapter::readAuthoritativeSnapshot(inventory::InventorySnapshot& out) {
    std::lock_guard lock(mMutex);
    void* targetPlayer = mServerPlayer ? mServerPlayer : mLocalPlayer;
    if (!targetPlayer || !mCapabilities.canReadInventory) {
        out.valid = false;
        return false;
    }
    const bool ok = mInventoryAdapter.readPlayerInventory(targetPlayer, out);
    if (ok) {
        // Client-side PlayerInventory::selectSlot updates mLocalPlayer immediately,
        // while mServerPlayer lags by 1 tick over MobEquipmentPacket.
        // Always reflect mLocalPlayer's selectedHotbarSlot when available so
        // SelectHotbarSlot verification and Auto Tool stay in sync.
        if (isValidPtr(mLocalPlayer)) {
            const auto& off = VersionAdapter::offsets();
            const void* localProxy = readField<const void*>(mLocalPlayer, off.playerInventoryProxy);
            if (isValidPtr(localProxy)) {
                const int32_t localSel = readField<int32_t>(localProxy, off.playerInventorySelectedSlot);
                if (localSel >= 0 && localSel < inventory::kHotbarEnd) {
                    out.player.selectedHotbarSlot = localSel;
                }
            }
        }
        out.player.tick = mLastTick;
        out.player.guiOpen = (mActiveScreen != nullptr);
        out.player.containerOpen = (mActiveScreen != nullptr);
        out.revision = mRevision;
    }
    return ok;
}

bool MinecraftAdapter::readShulkerContentsAtSlot(
    int logicalSlot, modules::shulker::ShulkerContents& out) const {
    out = modules::shulker::ShulkerContents{};
    std::lock_guard lock(mMutex);
    void* targetPlayer = mServerPlayer ? mServerPlayer : mLocalPlayer;
    if (!isValidPtr(targetPlayer) || !mCapabilities.canReadShulkerNbt) {
        out.status = modules::shulker::ShulkerDataStatus::NoData;
        return false;
    }

    const auto& off = VersionAdapter::offsets();
    const void* nativeStack = nullptr;
    if (logicalSlot == inventory::kOffhandSlotIndex) {
        if (mSymbols.actorGetOffhandSlot) {
            using OffhandFn = const void* (*)(const void*);
            nativeStack = reinterpret_cast<OffhandFn>(mSymbols.actorGetOffhandSlot)(targetPlayer);
        }
    } else if (logicalSlot >= 0 && logicalSlot < inventory::kTotalPlayerSlots) {
        const void* proxy = readField<const void*>(targetPlayer, off.playerInventoryProxy);
        if (!isValidPtr(proxy)) return false;
        const void* container = readField<const void*>(proxy, off.playerInventoryContainer);
        if (!isValidPtr(container)) return false;
        const unsigned char* begin = readField<const unsigned char*>(container, off.fillingContainerItemsBegin);
        const uintptr_t end = readField<uintptr_t>(container, off.fillingContainerItemsEnd);
        if (!isValidPtr(begin) || end - reinterpret_cast<uintptr_t>(begin) != inventory::kTotalPlayerSlots * off.itemStackSize) {
            return false;
        }
        nativeStack = begin + static_cast<size_t>(logicalSlot) * off.itemStackSize;
    }

    if (!isValidPtr(nativeStack)) {
        out.status = modules::shulker::ShulkerDataStatus::NoData;
        return false;
    }
    return mInventoryAdapter.readShulkerContents(nativeStack, out);
}

bool MinecraftAdapter::executeOperation(const inventory::SlotOperation& op) {
    if (!canExecuteSlotOperation(op)) {
        return false;
    }

    const auto& off = VersionAdapter::offsets();

    if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) {
        if (!inventory::isHotbarSlot(op.toSlot)) return false;
        void* player = nullptr;
        {
            std::lock_guard lock(mMutex);
            player = mLocalPlayer;
        }
        if (!isValidPtr(player) || !mSymbols.playerInventorySelectSlot) return false;

        void* proxy = readField<void*>(player, off.playerInventoryProxy);
        if (!isValidPtr(proxy)) return false;

        // Verified 1.26.71.1 ARM64: bool PlayerInventory::selectSlot(int slot, uint8_t containerId)
        using SelectSlotFn = bool (*)(void*, int, uint8_t);
        const bool ok = reinterpret_cast<SelectSlotFn>(mSymbols.playerInventorySelectSlot)(
            proxy, op.toSlot, 0 /* ContainerID::Inventory */);
        if (ok) {
            std::lock_guard lock(mMutex);
            ++mRevision;
        }
        return ok;
    }

    // Authoritative Singleplayer / LAN Host slot operations on ServerPlayer
    void* srvPlayer = nullptr;
    {
        std::lock_guard lock(mMutex);
        srvPlayer = mServerPlayer;
    }
    if (!isValidPtr(srvPlayer) || !mSymbols.itemStackCopyCtor ||
        !mSymbols.itemStackSetCount || !mSymbols.itemStackDtor || !mSymbols.emptyItem) {
        return false;
    }

    void* proxy = readField<void*>(srvPlayer, off.playerInventoryProxy);
    if (!isValidPtr(proxy)) return false;
    void* inv = readField<void*>(proxy, off.playerInventoryContainer);
    if (!isValidPtr(inv)) return false;

    void* const* invVtable = readField<void* const*>(inv, 0);
    void* const* playerVtable = readField<void* const*>(srvPlayer, 0);
    if (!isValidPtr(invVtable) || !isValidPtr(playerVtable)) return false;

    using GetItemFn = const void* (*)(void*, int);
    using SetItemFn = void (*)(void*, int, const void*);
    using SetChangedFn = void (*)(void*, int);
    using SetOffhandFn = void (*)(void*, const void*);
    using GetOffhandFn = const void* (*)(const void*);
    using CopyCtorFn = void (*)(void*, const void*);
    using SetCountFn = void (*)(void*, int);
    using DtorFn = void (*)(void*);

    auto getItem = reinterpret_cast<GetItemFn>(invVtable[0x40 / sizeof(void*)]);
    auto setItem = reinterpret_cast<SetItemFn>(invVtable[0x68 / sizeof(void*)]);
    auto setChanged = reinterpret_cast<SetChangedFn>(invVtable[0x118 / sizeof(void*)]);
    auto setOffhand = reinterpret_cast<SetOffhandFn>(playerVtable[0x278 / sizeof(void*)]);
    auto getOffhand = reinterpret_cast<GetOffhandFn>(mSymbols.actorGetOffhandSlot);
    auto copyCtor = reinterpret_cast<CopyCtorFn>(mSymbols.itemStackCopyCtor);
    auto setCount = reinterpret_cast<SetCountFn>(mSymbols.itemStackSetCount);
    auto dtor = reinterpret_cast<DtorFn>(mSymbols.itemStackDtor);

    if (!getItem || !setItem || !setChanged || !setOffhand) return false;

    auto readNativeSlot = [&](int slot) -> const void* {
        if (slot == inventory::kOffhandSlotIndex) {
            return getOffhand ? getOffhand(srvPlayer) : nullptr;
        }
        if (slot >= 0 && slot < inventory::kTotalPlayerSlots) {
            return getItem(inv, slot);
        }
        return nullptr;
    };

    auto writeNativeSlot = [&](int slot, const void* stack) {
        if (slot == inventory::kOffhandSlotIndex) {
            setOffhand(srvPlayer, stack);
        } else if (slot >= 0 && slot < inventory::kTotalPlayerSlots) {
            setItem(inv, slot, stack);
            setChanged(inv, slot);
        }
    };

    const void* srcStack = readNativeSlot(op.fromSlot);
    const void* dstStack = readNativeSlot(op.toSlot);
    if (!isValidPtr(srcStack) || !isValidPtr(dstStack)) return false;

    // RAII stack buffer matching exact 1.26.71.1 ItemStack size (0x98)
    struct ScopedItemStack {
        alignas(16) unsigned char buf[0x98]{};
        DtorFn destroy = nullptr;
        ScopedItemStack(CopyCtorFn ctor, DtorFn d, const void* src) : destroy(d) {
            ctor(buf, src);
        }
        ~ScopedItemStack() {
            if (destroy) destroy(buf);
        }
    };

    if (op.kind == inventory::SlotOperationKind::MoveToEmpty) {
        ScopedItemStack copySrc(copyCtor, dtor, srcStack);
        writeNativeSlot(op.toSlot, copySrc.buf);
        writeNativeSlot(op.fromSlot, mSymbols.emptyItem);
    } else if (op.kind == inventory::SlotOperationKind::SwapSlots) {
        ScopedItemStack copySrc(copyCtor, dtor, srcStack);
        ScopedItemStack copyDst(copyCtor, dtor, dstStack);
        writeNativeSlot(op.toSlot, copySrc.buf);
        writeNativeSlot(op.fromSlot, copyDst.buf);
    } else if (op.kind == inventory::SlotOperationKind::MergeStack) {
        const uint8_t srcCount = readField<uint8_t>(srcStack, off.itemStackCount);
        const uint8_t dstCount = readField<uint8_t>(dstStack, off.itemStackCount);
        const int merged = static_cast<int>(srcCount) + static_cast<int>(dstCount);
        if (merged <= 0 || merged > 64) return false;
        ScopedItemStack copyDst(copyCtor, dtor, dstStack);
        setCount(copyDst.buf, merged);
        writeNativeSlot(op.toSlot, copyDst.buf);
        writeNativeSlot(op.fromSlot, mSymbols.emptyItem);
    } else {
        return false;
    }

    {
        std::lock_guard lock(mMutex);
        ++mRevision;
    }
    return true;
}

} // namespace smartinv::sdk
