#include "smartinv/sdk/MinecraftAdapter.hpp"

#include "smartinv/utils/Logger.hpp"

namespace smartinv::sdk {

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
    // Strictly refuse execution if the verified native transaction entry point is unavailable.
    // NEVER write raw ItemStack memory client-side (Zero Item Loss / Zero Duplication).
    if (!canExecuteSlotOperation(op)) {
        return false;
    }
    return false;
}

} // namespace smartinv::sdk
