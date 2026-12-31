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
pl::memory::HookHandle gScreenTickHook;
pl::memory::HookHandle gScreenLeaveHook;
pl::memory::HookHandle gScreenDtorHook;
pl::memory::HookHandle gStartDestroyHook;
pl::memory::HookHandle gStopDestroyHook;
pl::memory::HookHandle gUseItemHook;
pl::memory::HookHandle gUseItemOnHook;
pl::memory::HookHandle gAttackHook;
pl::memory::HookHandle gChangeDimHook;

void* gOrigPlayerTick = nullptr;
void* gOrigScreenTick = nullptr;
void* gOrigScreenLeave = nullptr;
void* gOrigScreenDtor = nullptr;
void* gOrigStartDestroy = nullptr;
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
    if (gCallbacks && gCallbacks->onStartDestroyBlock && blockPos) {
        const auto* coords = static_cast<const int32_t*>(blockPos);
        try { gCallbacks->onStartDestroyBlock(coords[0], coords[1], coords[2], face); } catch (...) {}
    }
    return reinterpret_cast<bool (*)(void*, const void*, uint8_t, bool&)>(gOrigStartDestroy)(
        gm, blockPos, face, hasDestroyed);
}

void detourStopDestroy(void* gm, const void* blockPos) {
    reinterpret_cast<void (*)(void*, const void*)>(gOrigStopDestroy)(gm, blockPos);
    if (gCallbacks && gCallbacks->onStopDestroyBlock) {
        try { gCallbacks->onStopDestroyBlock(); } catch (...) {}
    }
}

bool detourUseItem(void* gm, void* itemStack) {
    const bool ok = reinterpret_cast<bool (*)(void*, void*)>(gOrigUseItem)(gm, itemStack);
    if (ok && gCallbacks && gCallbacks->onUseItem) {
        try { gCallbacks->onUseItem(); } catch (...) {}
    }
    return ok;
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
    if (syms.gameModeStopDestroyBlock) {
        gStopDestroyHook = pl::memory::HookHandle(
            syms.gameModeStopDestroyBlock, reinterpret_cast<void*>(&detourStopDestroy), &gOrigStopDestroy);
    }
    if (syms.gameModeUseItem) {
        gUseItemHook = pl::memory::HookHandle(
            syms.gameModeUseItem, reinterpret_cast<void*>(&detourUseItem), &gOrigUseItem);
    }
    if (syms.localPlayerChangeDimension) {
        gChangeDimHook = pl::memory::HookHandle(
            syms.localPlayerChangeDimension, reinterpret_cast<void*>(&detourChangeDimension), &gOrigChangeDim);
    }

    mInstalled.store(gPlayerTickHook.installed(), std::memory_order_release);
    utils::Logger::info("NativeHooks installed: playerTick=%d, screenTick=%d, startDestroy=%d",
                        gPlayerTickHook.installed() ? 1 : 0,
                        gScreenTickHook.installed() ? 1 : 0,
                        gStartDestroyHook.installed() ? 1 : 0);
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
    gStartDestroyHook.reset();
    gScreenDtorHook.reset();
    gScreenLeaveHook.reset();
    gScreenTickHook.reset();
    gPlayerTickHook.reset();
    gCallbacks = nullptr;
    gAdapter = nullptr;
#endif
    mAdapter = nullptr;
    mCallbacks = {};
}

} // namespace smartinv::hooks
