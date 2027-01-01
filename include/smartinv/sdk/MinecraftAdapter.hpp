#pragma once

#include "smartinv/inventory/TransactionManager.hpp"
#include "smartinv/sdk/BlockAdapter.hpp"
#include "smartinv/sdk/InventoryAdapter.hpp"
#include "smartinv/sdk/VersionAdapter.hpp"

#include <mutex>

namespace smartinv::sdk {

class MinecraftAdapter : public inventory::IInventoryTransactionBackend {
public:
    MinecraftAdapter();

    bool initialize();
    void shutdown();

    void updateCurrentLocalPlayer(void* localPlayer, uint64_t tick);
    void updateCurrentServerPlayer(void* serverPlayer, uint64_t tick);
    void updateActiveContainerScreen(void* screen);
    void clearSessionState();

    [[nodiscard]] bool hasAuthoritativeServerPlayer() const noexcept;
    [[nodiscard]] bool isHostServerPlayer(void* candidateServerPlayer) const;
    [[nodiscard]] bool readServerPlayerSnapshot(inventory::InventorySnapshot& out);

    [[nodiscard]] const ResolvedSymbols& symbols() const noexcept { return mSymbols; }
    [[nodiscard]] const RuntimeCapabilities& capabilities() const noexcept { return mCapabilities; }
    [[nodiscard]] const InventoryAdapter& inventoryAdapter() const noexcept { return mInventoryAdapter; }
    [[nodiscard]] bool readBlockContextFromGameMode(void* gameMode, const void* blockPos, BlockContext& out) const;
    [[nodiscard]] bool readShulkerContentsAtSlot(int logicalSlot, modules::shulker::ShulkerContents& out) const;
    [[nodiscard]] bool canExtractFromShulkerDirect() const noexcept;
    [[nodiscard]] bool extractItemFromShulkerToSlot(
        int shulkerInventorySlot,
        int shulkerInnerSlot,
        int destHotbarSlot,
        int backupMainSlot,
        std::string_view expectedItemId,
        std::string* outError = nullptr);
    void syncSlotsFromServerToLocal(const std::vector<int>& slots);

    // IInventoryTransactionBackend
    [[nodiscard]] bool canSelectHotbarSlot() const noexcept override;
    [[nodiscard]] bool canExecuteSlotOperation(const inventory::SlotOperation& op) const noexcept override;
    [[nodiscard]] bool readAuthoritativeSnapshot(inventory::InventorySnapshot& out) override;
    [[nodiscard]] bool executeOperation(const inventory::SlotOperation& op) override;

private:
    mutable std::mutex mMutex;
    ResolvedSymbols mSymbols{};
    RuntimeCapabilities mCapabilities{};
    InventoryAdapter mInventoryAdapter;
    void* mLocalPlayer = nullptr;
    void* mServerPlayer = nullptr;
    void* mActiveScreen = nullptr;
    std::string mLocalPlayerName;
    uint64_t mLastTick = 0;
    uint64_t mLastScreenTick = 0;
    uint64_t mRevision = 0;
};

} // namespace smartinv::sdk
