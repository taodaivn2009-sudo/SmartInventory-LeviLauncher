#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/inventory/SlotLockManager.hpp"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace smartinv::inventory {

// Mandatory Transaction State Machine (Section 5.2)
enum class TransactionState : uint8_t {
    IDLE = 0,
    PREPARING,
    VALIDATING,
    EXECUTING,
    WAITING_CONFIRMATION,
    VERIFYING,
    COMPLETED,
    FAILED,
    CANCELLED,
};

enum class SlotOperationKind : uint8_t {
    MoveToEmpty = 0,
    SwapSlots,
    MergeStack,
    SelectHotbarSlot,
};

struct SlotOperation {
    SlotOperationKind kind = SlotOperationKind::MoveToEmpty;
    int fromSlot = -1;
    int toSlot = -1;
    std::string expectedFromItemId;
    uint8_t expectedFromCount = 0;
    std::string expectedToItemId;
    uint8_t expectedToCount = 0;
};

struct TransactionRequest {
    ActionSource source = ActionSource::External;
    ActionPriority priority = ActionPriority::AutoRefill;
    std::vector<SlotOperation> operations;
    uint64_t createdAtTick = 0;
    uint64_t timeoutTicks = 40; // ~2000ms at 20 TPS
};

struct TransactionResult {
    bool success = false;
    TransactionState finalState = TransactionState::IDLE;
    uint64_t transactionId = 0;
    std::string reason;
};

// Abstract backend interface implemented by MinecraftAdapter (and MockBackend in tests)
class IInventoryTransactionBackend {
public:
    virtual ~IInventoryTransactionBackend() = default;

    [[nodiscard]] virtual bool canSelectHotbarSlot() const noexcept = 0;
    [[nodiscard]] virtual bool canExecuteSlotOperation(const SlotOperation& op) const noexcept = 0;
    [[nodiscard]] virtual bool readAuthoritativeSnapshot(InventorySnapshot& out) = 0;
    [[nodiscard]] virtual bool executeOperation(const SlotOperation& op) = 0;
};

class TransactionManager {
public:
    explicit TransactionManager(IInventoryTransactionBackend& backend);

    [[nodiscard]] TransactionResult execute(const TransactionRequest& request, const InventorySnapshot& snapshot);
    void cancelActive(std::string_view reason);
    void onServerRejection();
    void onLifecycleReset();

    [[nodiscard]] TransactionState state() const noexcept { return mState; }
    [[nodiscard]] bool isBusy() const noexcept;
    [[nodiscard]] bool wasRecentInternalChange(uint64_t currentTick, int slot) const noexcept;
    [[nodiscard]] ActionSource lastInternalSource() const noexcept { return mLastInternalSource; }

    SlotLockManager& locks() noexcept { return mLocks; }
    const SlotLockManager& locks() const noexcept { return mLocks; }

private:
    bool validateRequest(const TransactionRequest& req, const InventorySnapshot& snap, std::string& err) const;
    bool verifyResult(const SlotOperation& op, const InventorySnapshot& before, const InventorySnapshot& after) const;
    void recordInternalSlotTouch(int slot, uint64_t tick, ActionSource source);

    IInventoryTransactionBackend& mBackend;
    mutable std::recursive_mutex mMutex;
    SlotLockManager mLocks;
    TransactionState mState{TransactionState::IDLE};
    uint64_t mNextTxId{1};
    uint64_t mActiveTxId{0};
    ActionSource mLastInternalSource{ActionSource::External};

    struct InternalTouch {
        int slot = -1;
        uint64_t tick = 0;
    };
    std::vector<InternalTouch> mRecentInternalTouches;
};

} // namespace smartinv::inventory
