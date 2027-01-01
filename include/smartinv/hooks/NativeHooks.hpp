#pragma once

#include "smartinv/sdk/MinecraftAdapter.hpp"

#include <atomic>
#include <functional>

namespace smartinv::hooks {

struct HookCallbacks {
    std::function<void(void* localPlayer, uint64_t tick)> onLocalPlayerTick;
    std::function<void(void* serverPlayer, uint64_t tick)> onServerPlayerTick;
    std::function<void(void* screen)> onContainerScreenOpenOrTick;
    std::function<void(void* screen)> onContainerScreenClose;
    std::function<void(void* gameMode, const void* blockPos, uint8_t face, uint64_t tick)> onStartDestroyBlock;
    std::function<void(void* gameMode, const void* blockPos, uint8_t face, uint64_t tick)> onContinueDestroyBlock;
    std::function<void(uint64_t tick)> onStopDestroyBlock;
    std::function<void()> onUseItem;
    std::function<void()> onUseItemOn;
    std::function<void()> onAttack;
    std::function<void()> onDimensionChange;
};

class NativeHooks {
public:
    static NativeHooks& instance();

    bool install(sdk::MinecraftAdapter& adapter, HookCallbacks callbacks);
    void uninstall();

    [[nodiscard]] bool isInstalled() const noexcept {
        return mInstalled.load(std::memory_order_acquire);
    }

private:
    NativeHooks() = default;

    std::atomic<bool> mInstalled{false};
    HookCallbacks mCallbacks{};
    sdk::MinecraftAdapter* mAdapter = nullptr;
};

} // namespace smartinv::hooks
