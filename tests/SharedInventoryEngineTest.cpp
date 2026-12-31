#include "TestFramework.hpp"

#include "smartinv/inventory/AtomicSlotExecutor.hpp"
#include "smartinv/inventory/ItemFingerprint.hpp"

using namespace smartinv::inventory;
using namespace smartinv::test;

SMARTINV_TEST(ZeroItemLossRefuseOverwrite) {
    MockInventoryBackend backend;
    backend.state.slots[9] = makeItem("minecraft:cobblestone", 32);
    backend.state.slots[0] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);

    auto res = exec.moveToEmpty(backend.state, 9, 0, ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    CHECK(!res.success);
    CHECK(res.finalState == TransactionState::FAILED);
    CHECK(backend.state.slots[0].itemId == "minecraft:diamond_pickaxe");
    CHECK(backend.state.slots[9].count == 32);
}

SMARTINV_TEST(AtomicSwapPreservesBothItems) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:glass_bottle", 1);
    backend.state.slots[15] = makeItem("minecraft:honey_bottle", 1);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);

    auto res = exec.swapSlots(backend.state, 15, 0, ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    CHECK(res.success);
    CHECK(res.finalState == TransactionState::COMPLETED);
    CHECK(backend.state.slots[0].itemId == "minecraft:honey_bottle");
    CHECK(backend.state.slots[15].itemId == "minecraft:glass_bottle");
    CHECK(backend.totalItemCount("minecraft:glass_bottle") == 1);
    CHECK(backend.totalItemCount("minecraft:honey_bottle") == 1);
}

SMARTINV_TEST(ServerRejectionCancelsSafelyNoDuplication) {
    MockInventoryBackend backend;
    backend.state.slots[12] = makeItem("minecraft:cooked_beef", 16);
    backend.rejectNextOperation = true;

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);

    auto res = exec.moveToEmpty(backend.state, 12, 0, ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    CHECK(!res.success);
    CHECK(res.finalState == TransactionState::FAILED);
    CHECK(!tx.isBusy());
    CHECK(!tx.locks().hasActiveLocks(backend.state.player.tick));
    CHECK(backend.totalItemCount("minecraft:cooked_beef") == 16);
}

SMARTINV_TEST(BedrockOffhandRestrictionEnforcedInTransactions) {
    MockInventoryBackend backend;
    backend.state.slots[10] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561);
    backend.state.slots[11] = makeItem("minecraft:shield", 1, 0, 336);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);

    auto bad = exec.moveToEmpty(backend.state, 10, kOffhandSlotIndex, ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    CHECK(!bad.success);
    CHECK(backend.state.offhand.isEmpty());

    auto good = exec.moveToEmpty(backend.state, 11, kOffhandSlotIndex, ActionSource::SmartAutoRefill, ActionPriority::AutoRefill);
    CHECK(good.success);
    CHECK(backend.state.offhand.itemId == "minecraft:shield");
}

SMARTINV_TEST(FingerprintDistinguishesIdenticalItemIdByEnchants) {
    auto p1 = makeItem("minecraft:diamond_pickaxe", 1, 10, 1561, {{EnchantId::Fortune, 3}});
    auto p2 = makeItem("minecraft:diamond_pickaxe", 1, 10, 1561, {{EnchantId::SilkTouch, 1}});
    auto fp1 = ItemFingerprint::compute(p1);
    auto fp2 = ItemFingerprint::compute(p2);
    CHECK(!fp1.sameItemIgnoringCountAndDamage(fp2));
}

int main() {
    return runAllTests("SharedInventoryEngineTest");
}
