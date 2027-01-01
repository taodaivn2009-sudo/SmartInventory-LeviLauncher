#include "smartinv/sdk/VersionAdapter.hpp"

#include <cstring>
#include <sstream>
#include <string_view>
#include <vector>

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <pl/memory/Signature.hpp>
#endif

namespace smartinv::sdk {

namespace {

template <typename T>
T readUnaligned(const void* ptr, size_t offset = 0) noexcept {
    T val{};
    std::memcpy(&val, static_cast<const unsigned char*>(ptr) + offset, sizeof(T));
    return val;
}

#if defined(SMARTINV_PRELOADER_ENABLED)
bool isInExecutableSegment(const dl_phdr_info* info, uintptr_t rva) noexcept {
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& seg = info->dlpi_phdr[i];
        if (seg.p_type == PT_LOAD && (seg.p_flags & (PF_R | PF_X)) == (PF_R | PF_X)) {
            if (rva >= seg.p_vaddr && rva + 8 <= seg.p_vaddr + seg.p_filesz) {
                return true;
            }
        }
    }
    return false;
}

void* verifyRva(const dl_phdr_info* info, VerifiedTarget target) noexcept {
    if (!target.rva || !isInExecutableSegment(info, target.rva)) return nullptr;
    auto* ptr = reinterpret_cast<void*>(info->dlpi_addr + target.rva);
    // Match either the original prologue (+0x00) OR the post-trampoline word (+0x18)
    // so hook chaining works when another Preloader mod (e.g. BedrockTools) hooked the function first.
    if (readUnaligned<uint64_t>(ptr, 0) == target.expectedPrologue) {
        return ptr;
    }
    if (target.expectedPostPrologue != 0 &&
        isInExecutableSegment(info, target.rva + 0x18) &&
        readUnaligned<uint64_t>(ptr, 0x18) == target.expectedPostPrologue) {
        return ptr;
    }
    return nullptr;
}

int locateMinecraftPhdr(dl_phdr_info* info, size_t, void* dst) {
    if (!info->dlpi_name) return 0;
    std::string_view name(info->dlpi_name);
    if (!name.ends_with("/libminecraftpe.so") && name != "libminecraftpe.so") return 0;

    bool matched = false;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& seg = info->dlpi_phdr[i];
        if (seg.p_type != PT_NOTE || !(seg.p_flags & PF_R)) continue;
        const auto* data = reinterpret_cast<const unsigned char*>(info->dlpi_addr + seg.p_vaddr);
        size_t left = seg.p_filesz;
        while (left >= sizeof(Elf64_Nhdr)) {
            auto nhdr = readUnaligned<Elf64_Nhdr>(data, 0);
            size_t nameLen = (static_cast<size_t>(nhdr.n_namesz) + 3u) & ~size_t(3u);
            size_t descLen = (static_cast<size_t>(nhdr.n_descsz) + 3u) & ~size_t(3u);
            size_t total = sizeof(Elf64_Nhdr) + nameLen + descLen;
            if (total > left) break;
            if (nhdr.n_type == NT_GNU_BUILD_ID &&
                nhdr.n_namesz == 4 &&
                nhdr.n_descsz == kExpectedBuildId_1_26_71_1.size() &&
                std::memcmp(data + sizeof(Elf64_Nhdr), "GNU", 4) == 0 &&
                std::memcmp(data + sizeof(Elf64_Nhdr) + 4, kExpectedBuildId_1_26_71_1.data(),
                            kExpectedBuildId_1_26_71_1.size()) == 0) {
                matched = true;
                break;
            }
            left -= total;
            data += total;
        }
        if (matched) break;
    }

    auto& syms = *static_cast<ResolvedSymbols*>(dst);
    syms.imageBase = info->dlpi_addr;
    syms.buildIdMatched = matched;
    if (!matched) return 1;

    const auto& off = VersionAdapter::offsets();
    syms.localPlayerNormalTick = verifyRva(info, off.localPlayerNormalTick);
    syms.playerNormalTick = verifyRva(info, off.playerNormalTick);
    syms.actorIsClientSide = verifyRva(info, off.actorIsClientSide);
    syms.itemStackCopyCtor = verifyRva(info, off.itemStackCopyCtor);
    syms.itemStackFromTag = verifyRva(info, off.itemStackFromTag);
    syms.itemStackSetCount = verifyRva(info, off.itemStackSetCount);
    syms.itemStackDtor = verifyRva(info, off.itemStackDtor);
    if (off.emptyItemRva != 0) {
        syms.emptyItem = reinterpret_cast<const void*>(info->dlpi_addr + off.emptyItemRva);
    }
    syms.playerInventorySelectSlot = verifyRva(info, off.playerInventorySelectSlot);
    syms.actorGetDimensionBlockSource = verifyRva(info, off.actorGetDimensionBlockSource);
    syms.actorGetOffhandSlot = verifyRva(info, off.actorGetOffhandSlot);
    syms.blockSourceGetBlock = verifyRva(info, off.blockSourceGetBlock);
    syms.blockIsAir = verifyRva(info, off.blockIsAir);
    syms.blockGetDestroySpeed = verifyRva(info, off.blockGetDestroySpeed);
    syms.hashedStringGetStringView = verifyRva(info, off.hashedStringGetStringView);
    syms.itemGetMaxDamage = verifyRva(info, off.itemGetMaxDamage);
    syms.itemStackBaseGetDamageValue = verifyRva(info, off.itemStackBaseGetDamageValue);
    syms.itemStackBaseGetRawNameId = verifyRva(info, off.itemStackBaseGetRawNameId);
    syms.itemGetDescriptionId = verifyRva(info, off.itemGetDescriptionId);
    syms.gameModeStartDestroyBlock = verifyRva(info, off.gameModeStartDestroyBlock);
    syms.gameModeContinueDestroyBlock = verifyRva(info, off.gameModeContinueDestroyBlock);
    syms.gameModeStopDestroyBlock = verifyRva(info, off.gameModeStopDestroyBlock);
    syms.gameModeUseItem = verifyRva(info, off.gameModeUseItem);
    syms.gameModeUseItemOn = verifyRva(info, off.gameModeUseItemOn);
    syms.gameModeAttack = verifyRva(info, off.gameModeAttack);
    syms.localPlayerChangeDimension = verifyRva(info, off.localPlayerChangeDimension);
    syms.containerScreenTick = verifyRva(info, off.containerScreenTick);
    syms.containerTakeAll = verifyRva(info, off.containerTakeAll);
    syms.containerPlaceAll = verifyRva(info, off.containerPlaceAll);
    syms.containerLeave = verifyRva(info, off.containerLeave);
    syms.containerTryExit = verifyRva(info, off.containerTryExit);
    if (off.gameCursorRva != 0) {
        syms.gameCursor = reinterpret_cast<void*>(info->dlpi_addr + off.gameCursorRva);
    }
    return 1;
}
#endif

} // namespace

std::string RuntimeCapabilities::summary() const {
    std::ostringstream os;
    os << "MC " << kTargetMinecraftVersion << " ARM64 | "
       << "BuildID=" << (buildIdMatched ? "OK" : "MISMATCH")
       << ", ReadInv=" << (canReadInventory ? "OK" : "NO")
       << ", Offhand=" << (canReadOffhand ? "OK" : "NO")
       << ", NBT=" << (canReadItemNbt ? "OK" : "NO")
       << ", GameMode=" << (canHookGameMode ? "OK" : "NO")
       << ", Block=" << (canReadBlock ? "OK" : "NO")
       << ", Shulker=" << (canMutateShulkerDirect ? "RW" : (canReadShulkerNbt ? "RO" : "NO"))
       << ", HotbarSwitch=" << (canSelectHotbarSlot ? "OK" : "UNSUPPORTED")
       << ", GameplayTx=" << (canExecuteGameplaySlotTransaction ? "OK" : "UNSUPPORTED");
    return os.str();
}

const VersionOffsets& VersionAdapter::offsets() noexcept {
    static const VersionOffsets kOffsets{};
    return kOffsets;
}

ResolvedSymbols VersionAdapter::resolveForCurrentProcess() {
    ResolvedSymbols syms{};
#if defined(SMARTINV_PRELOADER_ENABLED)
    dl_iterate_phdr(locateMinecraftPhdr, &syms);
    if (!syms.buildIdMatched) {
        return syms;
    }

    // Resolve container UI & NBT tree signatures (other core symbols are already RVA+prologue verified above)
    static const std::string kSigGetItemStack =
        "? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? 91 54 D0 3B D5 F3 03 00 AA ? ? ? 91 ? ? ? F9 ? ? ? F8 ? ? ? ? ? ? ? F9 ? ? ? F9 ? ? ? 91 ? ? ? 91";
    static const std::string kSigContainerDtor =
        "? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 56 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F9 ? ? ? ? ? ? ? 91 ? ? ? 39";
    static const std::string kSigNbtTreeFind =
        "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 F3 03 00 AA ? ? ? F8 ? ? ? B4 ? ? ? A9 F5 03 13 AA ? ? ? ? F5 03 17 AA ? ? ? F8 ? ? ? B4 ? ? ? 39";

    const std::vector<std::string> patterns = {
        kSigGetItemStack,
        kSigContainerDtor,
        kSigNbtTreeFind,
    };

    auto resolved = pl::memory::resolveSignatures(patterns, "libminecraftpe.so");
    auto lookup = [&](const std::string& pat) -> void* {
        auto it = resolved.find(pat);
        return (it != resolved.end() && it->second != 0) ? reinterpret_cast<void*>(it->second) : nullptr;
    };

    syms.containerScreenGetItemStack = lookup(kSigGetItemStack);
    syms.containerScreenDtor = lookup(kSigContainerDtor);
    syms.nbtTreeFind = lookup(kSigNbtTreeFind);
#endif
    return syms;
}

RuntimeCapabilities VersionAdapter::evaluateCapabilities(const ResolvedSymbols& syms) noexcept {
    RuntimeCapabilities caps{};
    caps.buildIdMatched = syms.buildIdMatched;
    caps.canReadInventory = syms.buildIdMatched && syms.localPlayerNormalTick != nullptr;
    caps.canReadOffhand = caps.canReadInventory && syms.actorGetOffhandSlot != nullptr;
    caps.canReadItemNbt = syms.buildIdMatched && syms.nbtTreeFind != nullptr;
    caps.canReadDurability = syms.buildIdMatched && syms.itemGetMaxDamage != nullptr && syms.itemStackBaseGetDamageValue != nullptr;
    caps.canHookGameMode = syms.buildIdMatched &&
                           syms.gameModeStartDestroyBlock != nullptr &&
                           syms.gameModeStopDestroyBlock != nullptr;
    caps.canReadBlock = syms.buildIdMatched &&
                        syms.actorGetDimensionBlockSource != nullptr &&
                        syms.blockSourceGetBlock != nullptr &&
                        syms.hashedStringGetStringView != nullptr;
    caps.canReadShulkerNbt = caps.canReadInventory && caps.canReadItemNbt;
    caps.canExecuteContainerTransaction = syms.buildIdMatched &&
                                          syms.containerScreenTick != nullptr &&
                                          syms.containerTakeAll != nullptr &&
                                          syms.containerPlaceAll != nullptr &&
                                          syms.containerScreenGetItemStack != nullptr;

    // Verified in MC 1.26.71.1 ARM64: PlayerInventory::selectSlot(int, ContainerID)
    // updates mSelected (+0x10) and dispatches MobEquipmentPacket for client-server sync.
    caps.canSelectHotbarSlot = syms.buildIdMatched && syms.playerInventorySelectSlot != nullptr;

    // Verified in MC 1.26.71.1 ARM64: Authoritative Singleplayer / LAN Host slot operations
    // executed on ServerPlayer::normalTick using Inventory::setItem + setContainerChanged + Player::setOffhandSlot.
    caps.canExecuteGameplaySlotTransaction =
        syms.buildIdMatched &&
        syms.playerNormalTick != nullptr &&
        syms.actorIsClientSide != nullptr &&
        syms.itemStackCopyCtor != nullptr &&
        syms.itemStackSetCount != nullptr &&
        syms.itemStackDtor != nullptr &&
        syms.emptyItem != nullptr;

    // Verified in MC 1.26.71.1 ARM64: Direct Shulker extraction in Singleplayer / LAN Host
    // via ItemStack::fromTag (0x1000c358) + ServerPlayer NBT mutation + setContainerChanged.
    // Remote multiplayer servers automatically fall back to Read Only when no ServerPlayer exists.
    caps.canMutateShulkerDirect =
        caps.canExecuteGameplaySlotTransaction &&
        caps.canReadShulkerNbt &&
        syms.itemStackFromTag != nullptr;
    return caps;
}

} // namespace smartinv::sdk
