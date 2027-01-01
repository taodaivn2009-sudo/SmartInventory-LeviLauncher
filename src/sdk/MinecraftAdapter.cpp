#include "smartinv/sdk/MinecraftAdapter.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"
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
    if (screen != nullptr) {
        mLastScreenTick = mLastTick;
    } else {
        mLastScreenTick = 0;
    }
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
        const bool screenOpen = (mActiveScreen != nullptr) && (mLastTick <= mLastScreenTick + 2);
        out.player.tick = mLastTick;
        out.player.guiOpen = screenOpen;
        out.player.containerOpen = screenOpen;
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
        const bool screenOpen = (mActiveScreen != nullptr) && (mLastTick <= mLastScreenTick + 2);
        out.player.tick = mLastTick;
        out.player.guiOpen = screenOpen;
        out.player.containerOpen = screenOpen;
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

bool MinecraftAdapter::canExtractFromShulkerDirect() const noexcept {
    std::lock_guard lock(mMutex);
    return mServerPlayer != nullptr && mCapabilities.canMutateShulkerDirect;
}

bool MinecraftAdapter::extractItemFromShulkerToSlot(
    int shulkerInventorySlot,
    int shulkerInnerSlot,
    int destHotbarSlot,
    int backupMainSlot,
    std::string_view expectedItemId,
    std::string* outError) {
    auto fail = [&](std::string msg) -> bool {
        if (outError) *outError = std::move(msg);
        return false;
    };
    const bool destIsOffhand = (destHotbarSlot == inventory::kOffhandSlotIndex);
    if (shulkerInventorySlot < 0 || shulkerInventorySlot >= inventory::kTotalPlayerSlots) return fail("E_SHULKER_SLOT");
    if (shulkerInnerSlot < 0 || shulkerInnerSlot >= modules::shulker::kShulkerSlotCount) return fail("E_INNER_SLOT");
    if (!destIsOffhand && (!inventory::isHotbarSlot(destHotbarSlot) || shulkerInventorySlot == destHotbarSlot)) return fail("E_DEST_SLOT");

    void* srvPlayer = nullptr;
    {
        std::lock_guard lock(mMutex);
        srvPlayer = mServerPlayer;
    }
    if (!isValidPtr(srvPlayer) || !mCapabilities.canMutateShulkerDirect ||
        !mSymbols.itemStackFromTag || !mSymbols.itemStackCopyCtor ||
        !mSymbols.itemStackDtor || !mSymbols.nbtTreeFind) {
        return fail("E_SYM_OR_SRV");
    }

    const auto& off = VersionAdapter::offsets();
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
    using DtorFn = void (*)(void*);

    auto getItem = reinterpret_cast<GetItemFn>(invVtable[0x40 / sizeof(void*)]);
    auto setItem = reinterpret_cast<SetItemFn>(invVtable[0x68 / sizeof(void*)]);
    auto setChanged = reinterpret_cast<SetChangedFn>(invVtable[0x118 / sizeof(void*)]);
    auto setOffhand = reinterpret_cast<SetOffhandFn>(playerVtable[0x278 / sizeof(void*)]);
    auto getOffhand = reinterpret_cast<GetOffhandFn>(mSymbols.actorGetOffhandSlot);
    auto copyCtor = reinterpret_cast<CopyCtorFn>(mSymbols.itemStackCopyCtor);
    auto dtor = reinterpret_cast<DtorFn>(mSymbols.itemStackDtor);
    if (!getItem || !setItem || !setChanged) return false;
    if (destIsOffhand && (!setOffhand || !getOffhand)) return false;

    const void* shulkerStack = getItem(inv, shulkerInventorySlot);
    if (!isValidPtr(shulkerStack)) return false;

    void* userData = readField<void*>(shulkerStack, off.itemStackUserData);
    if (!isValidPtr(userData)) return false;

    struct NbtTreeKey { const char* data; size_t len; };
    struct ListTagLayout { void* vtable; void* begin; void* end; void* cap; uint8_t type; };
    using NbtTreeFindFn = void* (*)(void*, const NbtTreeKey*);

    auto findNode = [&](void* compound, const char* key, size_t len) -> void* {
        auto* base = static_cast<unsigned char*>(compound);
        NbtTreeKey k{key, len};
        void* node = reinterpret_cast<NbtTreeFindFn>(mSymbols.nbtTreeFind)(base + off.compoundTagTreeRoot, &k);
        return (node && node != base + off.compoundTagTreeEnd) ? node : nullptr;
    };

    void* itemsNode = findNode(userData, "Items", 5);
    if (!itemsNode || readField<uint32_t>(itemsNode, off.nbtNodeType) != 9) return false;

    auto* list = reinterpret_cast<ListTagLayout*>(static_cast<unsigned char*>(itemsNode) + off.nbtNodePayload);
    if (!isValidPtr(list) || !isValidPtr(list->begin) || !isValidPtr(list->end)) return false;

    const uintptr_t beginAddr = reinterpret_cast<uintptr_t>(list->begin);
    const uintptr_t endAddr = reinterpret_cast<uintptr_t>(list->end);
    if (endAddr <= beginAddr) return false;
    const size_t entryCount = (endAddr - beginAddr) / sizeof(void*);
    if (entryCount == 0 || entryCount > 27) return false;

    auto** entries = static_cast<void**>(list->begin);
    size_t matchIndex = entryCount;
    for (size_t i = 0; i < entryCount; ++i) {
        void* comp = entries[i];
        if (!isValidPtr(comp)) continue;
        void* slotNode = findNode(comp, "Slot", 4);
        if (!slotNode) continue;
        const uint32_t t = readField<uint32_t>(slotNode, off.nbtNodeType);
        int slotVal = -1;
        auto* valPtr = static_cast<unsigned char*>(slotNode) + off.nbtNodeNumericValue;
        if (t == 1) slotVal = static_cast<int>(readField<uint8_t>(valPtr, 0));
        else if (t == 2) slotVal = static_cast<int>(readField<int16_t>(valPtr, 0));
        else if (t == 3) slotVal = readField<int32_t>(valPtr, 0);
        if (slotVal == shulkerInnerSlot) {
            matchIndex = i;
            break;
        }
    }
    if (matchIndex >= entryCount) return false;

    void* matchedComp = entries[matchIndex];
    if (!isValidPtr(matchedComp)) return false;

    // Reconstruct full ItemStack (with enchants, durability, custom name) via verified ItemStack::fromTag (0x1000c358)
    struct alignas(16) NativeItemStackStorage {
        unsigned char bytes[0x98];
    };
    using FromTagFn = NativeItemStackStorage (*)(const void*);

    struct ScopedFromTagStack {
        NativeItemStackStorage storage{};
        DtorFn destroy = nullptr;
        ScopedFromTagStack(FromTagFn fn, DtorFn d, const void* comp) : storage(fn(comp)), destroy(d) {}
        ~ScopedFromTagStack() {
            if (destroy) destroy(storage.bytes);
        }
    };

    ScopedFromTagStack extracted(reinterpret_cast<FromTagFn>(mSymbols.itemStackFromTag), dtor, matchedComp);

    inventory::ItemStackData parsedExtracted{};
    if (!mInventoryAdapter.readItemStack(extracted.storage.bytes, parsedExtracted) || parsedExtracted.isEmpty()) {
        return fail("E_FROMTAG_EMPTY");
    }
    if (!expectedItemId.empty() &&
        inventory::ItemClassifier::normalizeId(parsedExtracted.itemId) !=
            inventory::ItemClassifier::normalizeId(expectedItemId)) {
        return fail("E_ID:" + parsedExtracted.itemId + "!=" + std::string(expectedItemId));
    }

    if (destIsOffhand && !inventory::ItemClassifier::isBedrockOffhandAllowed(parsedExtracted)) {
        return fail("E_OFFHAND_DISALLOWED");
    }

    // Verify destination slot (Hotbar or Offhand) and optional backup slot BEFORE mutating anything (Zero Item Loss)
    const void* destStack = destIsOffhand ? getOffhand(srvPlayer) : getItem(inv, destHotbarSlot);
    if (!isValidPtr(destStack)) return fail("E_DEST_PTR");
    inventory::ItemStackData parsedDest{};
    if (!mInventoryAdapter.readItemStack(destStack, parsedDest)) return fail("E_DEST_READ");

    if (!parsedDest.isEmpty()) {
        if (!inventory::isMainInventorySlot(backupMainSlot) || backupMainSlot == shulkerInventorySlot) {
            return fail("E_BACKUP_SLOT");
        }
        const void* backupStack = getItem(inv, backupMainSlot);
        if (!isValidPtr(backupStack)) return fail("E_BACKUP_PTR");
        inventory::ItemStackData parsedBackup{};
        if (!mInventoryAdapter.readItemStack(backupStack, parsedBackup) || !parsedBackup.isEmpty()) {
            return fail("E_BACKUP_NONEMPTY");
        }

        // Preserve existing hand item into empty Main Inventory slot first
        struct ScopedCopy {
            alignas(16) unsigned char buf[0x98]{};
            DtorFn destroy = nullptr;
            ScopedCopy(CopyCtorFn c, DtorFn d, const void* s) : destroy(d) { c(buf, s); }
            ~ScopedCopy() { if (destroy) destroy(buf); }
        };
        ScopedCopy destCopy(copyCtor, dtor, destStack);
        setItem(inv, backupMainSlot, destCopy.buf);
        setChanged(inv, backupMainSlot);
    }

    // Place extracted item into destination slot (Hotbar or Offhand)
    if (destIsOffhand) {
        setOffhand(srvPlayer, extracted.storage.bytes);
    } else {
        setItem(inv, destHotbarSlot, extracted.storage.bytes);
        setChanged(inv, destHotbarSlot);
    }

    // Erase the extracted CompoundTag from Shulker's Items ListTag (vector<unique_ptr<Tag>>::erase)
    void* const* compVtable = readField<void* const*>(matchedComp, 0);
    if (isValidPtr(compVtable)) {
        using TagDeletingDtorFn = void (*)(void*);
        auto tagDelete = reinterpret_cast<TagDeletingDtorFn>(compVtable[1]); // vtable +0x08
        if (tagDelete) {
            tagDelete(matchedComp);
        }
    }
    if (matchIndex + 1 < entryCount) {
        std::memmove(&entries[matchIndex], &entries[matchIndex + 1], (entryCount - matchIndex - 1) * sizeof(void*));
    }
    list->end = reinterpret_cast<void*>(endAddr - sizeof(void*));

    // Notify ServerPlayer inventory so updated Shulker Box syncs to LocalPlayer and persists to world save
    setChanged(inv, shulkerInventorySlot);

    {
        std::lock_guard lock(mMutex);
        ++mRevision;
    }
    utils::Logger::info("Extracted %s from Shulker slot %d (inner #%d) -> hotbar %d",
                        parsedExtracted.itemId.c_str(), shulkerInventorySlot, shulkerInnerSlot, destHotbarSlot);
    return true;
}

void MinecraftAdapter::syncSlotsFromServerToLocal(const std::vector<int>& slots) {
    if (slots.empty()) return;
    void* srvPlayer = nullptr;
    void* locPlayer = nullptr;
    {
        std::lock_guard lock(mMutex);
        srvPlayer = mServerPlayer;
        locPlayer = mLocalPlayer;
    }
    if (!isValidPtr(srvPlayer) || !isValidPtr(locPlayer) ||
        !mSymbols.itemStackCopyCtor || !mSymbols.itemStackDtor) {
        return;
    }

    const auto& off = VersionAdapter::offsets();
    void* srvProxy = readField<void*>(srvPlayer, off.playerInventoryProxy);
    void* locProxy = readField<void*>(locPlayer, off.playerInventoryProxy);
    if (!isValidPtr(srvProxy) || !isValidPtr(locProxy)) return;

    void* srvInv = readField<void*>(srvProxy, off.playerInventoryContainer);
    void* locInv = readField<void*>(locProxy, off.playerInventoryContainer);
    if (!isValidPtr(srvInv) || !isValidPtr(locInv)) return;

    void* const* srvInvVt = readField<void* const*>(srvInv, 0);
    void* const* locInvVt = readField<void* const*>(locInv, 0);
    void* const* locPlayerVt = readField<void* const*>(locPlayer, 0);
    if (!isValidPtr(srvInvVt) || !isValidPtr(locInvVt) || !isValidPtr(locPlayerVt)) return;

    using GetItemFn = const void* (*)(void*, int);
    using SetItemFn = void (*)(void*, int, const void*);
    using SetOffhandFn = void (*)(void*, const void*);
    using GetOffhandFn = const void* (*)(const void*);
    using CopyCtorFn = void (*)(void*, const void*);
    using DtorFn = void (*)(void*);

    auto srvGetItem = reinterpret_cast<GetItemFn>(srvInvVt[0x40 / sizeof(void*)]);
    auto locSetItem = reinterpret_cast<SetItemFn>(locInvVt[0x68 / sizeof(void*)]);
    auto locSetOffhand = reinterpret_cast<SetOffhandFn>(locPlayerVt[0x278 / sizeof(void*)]);
    auto getOffhand = reinterpret_cast<GetOffhandFn>(mSymbols.actorGetOffhandSlot);
    auto copyCtor = reinterpret_cast<CopyCtorFn>(mSymbols.itemStackCopyCtor);
    auto dtor = reinterpret_cast<DtorFn>(mSymbols.itemStackDtor);
    if (!srvGetItem || !locSetItem) return;

    struct ScopedCopy {
        alignas(16) unsigned char buf[0x98]{};
        DtorFn destroy = nullptr;
        ScopedCopy(CopyCtorFn c, DtorFn d, const void* s) : destroy(d) { c(buf, s); }
        ~ScopedCopy() { if (destroy) destroy(buf); }
    };

    for (int slot : slots) {
        if (slot == inventory::kOffhandSlotIndex) {
            if (!getOffhand || !locSetOffhand) continue;
            const void* srvStack = getOffhand(srvPlayer);
            if (!isValidPtr(srvStack)) continue;
            ScopedCopy copy(copyCtor, dtor, srvStack);
            locSetOffhand(locPlayer, copy.buf);
        } else if (slot >= 0 && slot < inventory::kTotalPlayerSlots) {
            const void* srvStack = srvGetItem(srvInv, slot);
            if (!isValidPtr(srvStack)) continue;
            ScopedCopy copy(copyCtor, dtor, srvStack);
            locSetItem(locInv, slot, copy.buf);
        }
    }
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
