#include "smartinv/hooks/NativeHooks.hpp"

#include "smartinv/utils/Logger.hpp"

#include <atomic>

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <pl/memory/Hook.hpp>
#endif

namespace smartinv::hooks {

namespace {

std::atomic<uint64_t> gTickCounter{0};

#if defined(SMARTINV_PRELOADER_ENABLED)
pl::memory::HookHandle gPlayerTickHook;
pl::memory::HookHandle gBasePlayerTickHook;
pl::memory::HookHandle gScreenTickHook;
pl::memory::HookHandle gScreenLeaveHook;
pl::memory::HookHandle gScreenDtorHook;
pl::memory::HookHandle gStartDestroyHook;
pl::memory::HookHandle gContinueDestroyHook;
pl::memory::HookHandle gStopDestroyHook;
pl::memory::HookHandle gUseItemHook;
pl::memory::HookHandle gUseItemOnHook;
pl::memory::HookHandle gAttackHook;
pl::memory::HookHandle gChangeDimHook;

void* gOrigPlayerTick = nullptr;
void* gOrigBasePlayerTick = nullptr;
void* gOrigScreenTick = nullptr;
void* gOrigScreenLeave = nullptr;
void* gOrigScreenDtor = nullptr;
void* gOrigStartDestroy = nullptr;
void* gOrigContinueDestroy = nullptr;
void* gOrigStopDestroy = nullptr;
void* gOrigUseItem = nullptr;
void* gOrigUseItemOn = nullptr;
void* gOrigAttack = nullptr;
void* gOrigChangeDim = nullptr;

HookCallbacks* gCallbacks = nullptr;
sdk::MinecraftAdapter* gAdapter = nullptr;

void detourPlayerTick(void* localPlayer) {
    reinterpret_cast<void (*)(void*)>(gOrigPlayerTick)(localPlayer);
    const uint64_t tick = gTickCounter.fetch_add(1, std::memory_order_relaxed) + 1;
    if (gAdapter) gAdapter->updateCurrentLocalPlayer(localPlayer, tick);
    if (gCallbacks && gCallbacks->onLocalPlayerTick) {
        try { gCallbacks->onLocalPlayerTick(localPlayer, tick); } catch (...) {}
    }
}

void detourBasePlayerTick(void* player) {
    reinterpret_cast<void (*)(void*)>(gOrigBasePlayerTick)(player);
    if (!player || !gAdapter) return;
    const auto& syms = gAdapter->symbols();
    if (!syms.actorIsClientSide) return;
    using IsClientSideFn = bool (*)(const void*);
    if (reinterpret_cast<IsClientSideFn>(syms.actorIsClientSide)(player)) {
        return; // Client-side LocalPlayer — handled by detourPlayerTick
    }
    // Authoritative ServerPlayer (Singleplayer / LAN Host) — verify matches Host player name
    if (!gAdapter->isHostServerPlayer(player)) return;
    const uint64_t tick = gTickCounter.load(std::memory_order_relaxed);
    gAdapter->updateCurrentServerPlayer(player, tick);
    if (gCallbacks && gCallbacks->onServerPlayerTick) {
        try { gCallbacks->onServerPlayerTick(player, tick); } catch (...) {}
    }
}

uint32_t detourScreenTick(void* screen) {
    auto res = reinterpret_cast<uint32_t (*)(void*)>(gOrigScreenTick)(screen);
    if (gAdapter) gAdapter->updateActiveContainerScreen(screen);
    if (gCallbacks && gCallbacks->onContainerScreenOpenOrTick) {
        try { gCallbacks->onContainerScreenOpenOrTick(screen); } catch (...) {}
    }
    return res;
}

void detourScreenLeave(void* screen) {
    if (gAdapter) gAdapter->updateActiveContainerScreen(nullptr);
    if (gCallbacks && gCallbacks->onContainerScreenClose) {
        try { gCallbacks->onContainerScreenClose(screen); } catch (...) {}
    }
    reinterpret_cast<void (*)(void*)>(gOrigScreenLeave)(screen);
}

void* detourScreenDtor(void* screen, void* b, void* c, void* d, void* e, void* f, void* g, void* h) {
    if (gAdapter) gAdapter->updateActiveContainerScreen(nullptr);
    if (gCallbacks && gCallbacks->onContainerScreenClose) {
        try { gCallbacks->onContainerScreenClose(screen); } catch (...) {}
    }
    return reinterpret_cast<void* (*)(void*, void*, void*, void*, void*, void*, void*, void*)>(gOrigScreenDtor)(
        screen, b, c, d, e, f, g, h);
}

bool detourStartDestroy(void* gm, const void* blockPos, uint8_t face, bool& hasDestroyed) {
    // Switch tool BEFORE game starts breaking block (Requirement 6)
    if (gCallbacks && gCallbacks->onStartDestroyBlock && gm && blockPos) {
        const uint64_t tick = gTickCounter.load(std::memory_order_relaxed);
        if (gAdapter) {
            gAdapter->updateActiveContainerScreen(nullptr);
            void* player = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(gm) + sdk::VersionAdapter::offsets().gameModePlayer);
            if (player) gAdapter->updateCurrentLocalPlayer(player, tick);
        }
        try { gCallbacks->onStartDestroyBlock(gm, blockPos, face, tick); } catch (...) {}
    }
    return reinterpret_cast<bool (*)(void*, const void*, uint8_t, bool&)>(gOrigStartDestroy)(
        gm, blockPos, face, hasDestroyed);
}

bool detourContinueDestroy(void* gm, const void* blockPos, uint8_t face, const void* playerPos, bool& hasDestroyed) {
    // Switch tool BEFORE game continues breaking a new block in continuous mining
    if (gCallbacks && gCallbacks->onContinueDestroyBlock && gm && blockPos) {
        const uint64_t tick = gTickCounter.load(std::memory_order_relaxed);
        if (gAdapter) {
            gAdapter->updateActiveContainerScreen(nullptr);
            void* player = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(gm) + sdk::VersionAdapter::offsets().gameModePlayer);
            if (player) gAdapter->updateCurrentLocalPlayer(player, tick);
        }
        try { gCallbacks->onContinueDestroyBlock(gm, blockPos, face, tick); } catch (...) {}
    }
    return reinterpret_cast<bool (*)(void*, const void*, uint8_t, const void*, bool&)>(gOrigContinueDestroy)(
        gm, blockPos, face, playerPos, hasDestroyed);
}

void detourStopDestroy(void* gm, const void* blockPos) {
    reinterpret_cast<void (*)(void*, const void*)>(gOrigStopDestroy)(gm, blockPos);
    if (gCallbacks && gCallbacks->onStopDestroyBlock) {
        const uint64_t tick = gTickCounter.load(std::memory_order_relaxed);
        try { gCallbacks->onStopDestroyBlock(tick); } catch (...) {}
    }
}

// Verified 1.26.71.1 ARM64 ABI: GameMode::useItem uses x0, x1, w2
bool detourUseItem(void* gm, void* itemStack, int arg2) {
    // Capture pre-use itemId/slot BEFORE gOrigUseItem mutates or empties the stack
    if (gCallbacks && gCallbacks->onUseItem) {
        try { gCallbacks->onUseItem(); } catch (...) {}
    }
    return reinterpret_cast<bool (*)(void*, void*, int)>(gOrigUseItem)(gm, itemStack, arg2);
}

// Verified 1.26.71.1 ARM64 ABI: GameMode::useItemOn uses all 8 arg regs x0..x7 and returns InteractionResult (uint32_t) in w0
uint32_t detourUseItemOn(
    void* gm, void* itemStack, const void* blockPos, uint8_t face,
    const void* clickPos, uint32_t arg5, const void* arg6, uint32_t arg7) {
    // Capture pre-use itemId/slot BEFORE gOrigUseItemOn decrements last block to 0 or transforms bucket
    if (gCallbacks && gCallbacks->onUseItemOn) {
        try { gCallbacks->onUseItemOn(); } catch (...) {}
    }
    return reinterpret_cast<uint32_t (*)(
        void*, void*, const void*, uint8_t, const void*, uint32_t, const void*, uint32_t)>(gOrigUseItemOn)(
        gm, itemStack, blockPos, face, clickPos, arg5, arg6, arg7);
}

// Verified 1.26.71.1 ARM64 ABI: GameMode::_attack (0x0f9c27a8) uses x0, x1, w2, x3
bool detourAttack(void* gm, void* entity, bool isMelee, void* arg3) {
    if (gCallbacks && gCallbacks->onAttack && gm && entity) {
        try { gCallbacks->onAttack(); } catch (...) {}
    }
    return reinterpret_cast<bool (*)(void*, void*, bool, void*)>(gOrigAttack)(gm, entity, isMelee, arg3);
}

void detourChangeDimension(void* localPlayer, void* changeReq) {
    if (gAdapter) gAdapter->clearSessionState();
    if (gCallbacks && gCallbacks->onDimensionChange) {
        try { gCallbacks->onDimensionChange(); } catch (...) {}
    }
    reinterpret_cast<void (*)(void*, void*)>(gOrigChangeDim)(localPlayer, changeReq);
}
#endif

} // namespace

NativeHooks& NativeHooks::instance() {
    static NativeHooks inst;
    return inst;
}

bool NativeHooks::install(sdk::MinecraftAdapter& adapter, HookCallbacks callbacks) {
    if (mInstalled.load(std::memory_order_acquire)) return true;
    mAdapter = &adapter;
    mCallbacks = std::move(callbacks);

#if defined(SMARTINV_PRELOADER_ENABLED)
    const auto& syms = adapter.symbols();
    if (!syms.buildIdMatched) {
        utils::Logger::warn("Build-ID mismatch for MC %s ARM64; native hooks disabled safely.",
                            sdk::kTargetMinecraftVersion);
        return false;
    }

    gAdapter = &adapter;
    gCallbacks = &mCallbacks;

    if (syms.localPlayerNormalTick) {
        gPlayerTickHook = pl::memory::HookHandle(
            syms.localPlayerNormalTick, reinterpret_cast<void*>(&detourPlayerTick), &gOrigPlayerTick);
    }
    if (syms.playerNormalTick) {
        gBasePlayerTickHook = pl::memory::HookHandle(
            syms.playerNormalTick, reinterpret_cast<void*>(&detourBasePlayerTick), &gOrigBasePlayerTick);
    }
    if (syms.containerScreenTick) {
        gScreenTickHook = pl::memory::HookHandle(
            syms.containerScreenTick, reinterpret_cast<void*>(&detourScreenTick), &gOrigScreenTick);
    }
    if (syms.containerLeave) {
        gScreenLeaveHook = pl::memory::HookHandle(
            syms.containerLeave, reinterpret_cast<void*>(&detourScreenLeave), &gOrigScreenLeave);
    }
    if (syms.containerScreenDtor) {
        gScreenDtorHook = pl::memory::HookHandle(
            syms.containerScreenDtor, reinterpret_cast<void*>(&detourScreenDtor), &gOrigScreenDtor);
    }
    if (syms.gameModeStartDestroyBlock) {
        gStartDestroyHook = pl::memory::HookHandle(
            syms.gameModeStartDestroyBlock, reinterpret_cast<void*>(&detourStartDestroy), &gOrigStartDestroy);
    }
    if (syms.gameModeContinueDestroyBlock) {
        gContinueDestroyHook = pl::memory::HookHandle(
            syms.gameModeContinueDestroyBlock, reinterpret_cast<void*>(&detourContinueDestroy), &gOrigContinueDestroy);
    }
    if (syms.gameModeStopDestroyBlock) {
        gStopDestroyHook = pl::memory::HookHandle(
            syms.gameModeStopDestroyBlock, reinterpret_cast<void*>(&detourStopDestroy), &gOrigStopDestroy);
    }
    if (syms.gameModeUseItem) {
        gUseItemHook = pl::memory::HookHandle(
            syms.gameModeUseItem, reinterpret_cast<void*>(&detourUseItem), &gOrigUseItem);
    }
    if (syms.gameModeUseItemOn) {
        gUseItemOnHook = pl::memory::HookHandle(
            syms.gameModeUseItemOn, reinterpret_cast<void*>(&detourUseItemOn), &gOrigUseItemOn);
    }
    if (syms.gameModeAttack) {
        gAttackHook = pl::memory::HookHandle(
            syms.gameModeAttack, reinterpret_cast<void*>(&detourAttack), &gOrigAttack);
    }
    if (syms.localPlayerChangeDimension) {
        gChangeDimHook = pl::memory::HookHandle(
            syms.localPlayerChangeDimension, reinterpret_cast<void*>(&detourChangeDimension), &gOrigChangeDim);
    }

    mInstalled.store(gPlayerTickHook.installed(), std::memory_order_release);
    utils::Logger::info("NativeHooks installed: playerTick=%d, startDestroy=%d, continueDestroy=%d, stopDestroy=%d, useItem=%d, attack=%d",
                        gPlayerTickHook.installed() ? 1 : 0,
                        gStartDestroyHook.installed() ? 1 : 0,
                        gContinueDestroyHook.installed() ? 1 : 0,
                        gStopDestroyHook.installed() ? 1 : 0,
                        gUseItemHook.installed() ? 1 : 0,
                        gAttackHook.installed() ? 1 : 0);
    return mInstalled.load(std::memory_order_acquire);
#else
    mInstalled.store(true, std::memory_order_release);
    return true;
#endif
}

void NativeHooks::uninstall() {
    mInstalled.store(false, std::memory_order_release);
#if defined(SMARTINV_PRELOADER_ENABLED)
    gChangeDimHook.reset();
    gAttackHook.reset();
    gUseItemOnHook.reset();
    gUseItemHook.reset();
    gStopDestroyHook.reset();
    gContinueDestroyHook.reset();
    gStartDestroyHook.reset();
    gScreenDtorHook.reset();
    gScreenLeaveHook.reset();
    gScreenTickHook.reset();
    gBasePlayerTickHook.reset();
    gPlayerTickHook.reset();
    gCallbacks = nullptr;
    gAdapter = nullptr;
#endif
    mAdapter = nullptr;
    mCallbacks = {};
}

} // namespace smartinv::hooks
