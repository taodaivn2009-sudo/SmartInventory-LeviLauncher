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
    if (readUnaligned<uint64_t>(ptr, 0) != target.expectedPrologue) return nullptr;
    return ptr;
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

    // Verified ARM64 Bedrock 1.26.71.1 signatures (BedrockTools MIT reference + InvPro verified)
    static const std::string kSigGetItemStack =
        "? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? 91 54 D0 3B D5 F3 03 00 AA ? ? ? 91 ? ? ? F9 ? ? ? F8 ? ? ? ? ? ? ? F9 ? ? ? F9 ? ? ? 91 ? ? ? 91";
    static const std::string kSigContainerDtor =
        "? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 56 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F9 ? ? ? ? ? ? ? 91 ? ? ? 39";
    static const std::string kSigActorGetOffhandSlot =
        "? ? ? A9 FD 03 00 91 ? ? ? 91 ? ? ? ? ? ? ? F9 ? ? ? F9 ? ? ? 52 ? ? ? A8 40 00 1F D6 ? ? ? 72";
    static const std::string kSigItemGetMaxDamage =
        "08 04 40 F9 ? ? ? B4 ? ? ? F9 ? ? ? B4 ? ? ? F9 ? ? ? F9 20 00 1F D6 E0 03 1F 2A C0 03 5F D6 ? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 55 D0 3B D5 F3 03 00 AA";
    static const std::string kSigItemStackGetDamage =
        "? ? ? 79 C0 03 5F D6 08 24 21 8B ? ? ? 79 C0 03 5F D6 ? ? ? F9 ? ? ? B4 ? ? ? A9";
    static const std::string kSigItemStackGetRawNameId =
        "? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? 91 55 D0 3B D5 F3 03 08 AA ? ? ? F9 ? ? ? F8 ? ? ? F9 ? ? ? A9 ? ? ? F9 ? ? ? B4 ? ? ? F9";
    static const std::string kSigItemGetDescriptionId =
        "00 40 02 91 C0 03 5F D6 ? ? ? A9 ? ? ? F9 FD 03 00 91 ? ? ? 91 F3 03 08 AA ? ? ? ?";
    static const std::string kSigNbtTreeFind =
        "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 F3 03 00 AA ? ? ? F8 ? ? ? B4 ? ? ? A9 F5 03 13 AA ? ? ? ? F5 03 17 AA ? ? ? F8 ? ? ? B4 ? ? ? 39";
    static const std::string kSigGameModeStartDestroy =
        "? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 59 D0 3B D5 F4 03 00 AA F5 03 03 AA ? ? ? F9 F6 03 02 2A";
    static const std::string kSigGameModeStopDestroy =
        "? ? ? A9 ? ? ? F9 FD 03 00 91 F3 03 00 AA ? ? ? F9 ? ? ? BD ? ? ? F9 ? ? ? F9";
    static const std::string kSigGameModeUseItem =
        "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 ? ? ? D1 57 D0 3B D5 F4 03 00 AA E0 03 00 91 ? ? ? F9";
    static const std::string kSigGameModeUseItemOn =
        "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 ? ? ? D1 ? ? ? B9 F4 03 00 AA";
    static const std::string kSigGameModeAttack =
        "E3 03 02 AA ? ? ? 52 ? ? ? ? ? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? A9";
    static const std::string kSigChangeDimension =
        "? ? ? D1 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 5A D0 3B D5 F6 03 01 AA F3 03 00 AA ? ? ? F9 ? ? ? F8 ? ? ? ? ? ? ? F9 ? ? ? B9";

    const std::vector<std::string> patterns = {
        kSigGetItemStack,
        kSigContainerDtor,
        kSigActorGetOffhandSlot,
        kSigItemGetMaxDamage,
        kSigItemStackGetDamage,
        kSigItemStackGetRawNameId,
        kSigItemGetDescriptionId,
        kSigNbtTreeFind,
        kSigGameModeStartDestroy,
        kSigGameModeStopDestroy,
        kSigGameModeUseItem,
        kSigGameModeUseItemOn,
        kSigGameModeAttack,
        kSigChangeDimension,
    };

    auto resolved = pl::memory::resolveSignatures(patterns, "libminecraftpe.so");
    auto lookup = [&](const std::string& pat) -> void* {
        auto it = resolved.find(pat);
        return (it != resolved.end() && it->second != 0) ? reinterpret_cast<void*>(it->second) : nullptr;
    };

    syms.containerScreenGetItemStack = lookup(kSigGetItemStack);
    syms.containerScreenDtor = lookup(kSigContainerDtor);
    syms.actorGetOffhandSlot = lookup(kSigActorGetOffhandSlot);
    syms.itemGetMaxDamage = lookup(kSigItemGetMaxDamage);
    syms.itemStackBaseGetDamageValue = lookup(kSigItemStackGetDamage);
    syms.itemStackBaseGetRawNameId = lookup(kSigItemStackGetRawNameId);
    syms.itemGetDescriptionId = lookup(kSigItemGetDescriptionId);
    syms.nbtTreeFind = lookup(kSigNbtTreeFind);
    syms.gameModeStartDestroyBlock = lookup(kSigGameModeStartDestroy);
    syms.gameModeStopDestroyBlock = lookup(kSigGameModeStopDestroy);
    syms.gameModeUseItem = lookup(kSigGameModeUseItem);
    syms.gameModeUseItemOn = lookup(kSigGameModeUseItemOn);
    syms.gameModeAttack = lookup(kSigGameModeAttack);
    syms.localPlayerChangeDimension = lookup(kSigChangeDimension);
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
    caps.canReadShulkerNbt = caps.canReadInventory && caps.canReadItemNbt;
    caps.canExecuteContainerTransaction = syms.buildIdMatched &&
                                          syms.containerScreenTick != nullptr &&
                                          syms.containerTakeAll != nullptr &&
                                          syms.containerPlaceAll != nullptr &&
                                          syms.containerScreenGetItemStack != nullptr;

    // Honest capability reporting (Sections 3, 28, 50):
    // Vanilla Minecraft Bedrock 1.26.71.1 does NOT expose a direct-shulker write transaction,
    // and gameplay-time hotbar selection / outside-container slot-swap symbols are not yet statically verified.
    caps.canSelectHotbarSlot = false;
    caps.canExecuteGameplaySlotTransaction = false;
    caps.canMutateShulkerDirect = false;
    return caps;
}

} // namespace smartinv::sdk
