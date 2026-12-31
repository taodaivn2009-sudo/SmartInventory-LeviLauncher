#pragma once

#include "smartinv/inventory/InventorySnapshot.hpp"
#include "smartinv/inventory/ItemClassifier.hpp"
#include "smartinv/inventory/TransactionManager.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace smartinv::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct TestRegistrar {
    TestRegistrar(const char* name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};

#define SMARTINV_TEST(name)                                                       \
    static void test_##name();                                                    \
    static smartinv::test::TestRegistrar reg_##name(#name, test_##name);          \
    static void test_##name()

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond);\
            std::exit(1);                                                         \
        }                                                                         \
    } while (0)

inline int runAllTests(const char* suiteName) {
    int passed = 0;
    for (const auto& t : registry()) {
        t.fn();
        std::printf("[PASS] %s::%s\n", suiteName, t.name.c_str());
        ++passed;
    }
    std::printf("Suite %s: %d/%d tests PASSED.\n", suiteName, passed, passed);
    return 0;
}

// Helper to construct items concisely in tests
inline inventory::ItemStackData makeItem(
    const std::string& id,
    uint8_t count = 1,
    int32_t damage = 0,
    int32_t maxDur = 0,
    std::vector<inventory::Enchantment> ench = {},
    uint8_t maxStack = 64) {
    inventory::ItemStackData it{};
    it.itemId = inventory::ItemClassifier::normalizeId(id);
    it.count = count;
    it.damage = damage;
    it.maxDurability = maxDur;
    it.maxStackSize = maxDur > 0 ? 1 : maxStack;
    it.valid = true;
    it.enchantments = std::move(ench);
    it.offhandAllowed = inventory::ItemClassifier::isBedrockOffhandAllowed(it);
    it.isShulker = inventory::ItemClassifier::isShulkerBoxId(it.itemId);
    if (it.isShulker) {
        it.shulkerColor = inventory::ItemClassifier::extractShulkerColor(it.itemId);
        it.maxStackSize = 1;
    }
    return it;
}

// Authoritative mock backend for testing Zero Item Loss, Zero Duplication, and server rejections
class MockInventoryBackend : public inventory::IInventoryTransactionBackend {
public:
    inventory::InventorySnapshot state{};
    bool allowHotbarSelect = true;
    bool allowSlotOps = true;
    bool rejectNextOperation = false;
    int executedOps = 0;

    MockInventoryBackend() {
        state.valid = true;
        state.player.playerValid = true;
        state.player.inventorySynced = true;
        state.player.gameMode = inventory::GameModeType::Survival;
        state.player.selectedHotbarSlot = 0;
        state.player.tick = 1;
        state.revision = 1;
    }

    bool canSelectHotbarSlot() const noexcept override { return allowHotbarSelect; }
    bool canExecuteSlotOperation(const inventory::SlotOperation& op) const noexcept override {
        if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) return allowHotbarSelect;
        return allowSlotOps;
    }

    bool readAuthoritativeSnapshot(inventory::InventorySnapshot& out) override {
        out = state;
        return state.valid;
    }

    bool executeOperation(const inventory::SlotOperation& op) override {
        if (rejectNextOperation) {
            rejectNextOperation = false;
            return false;
        }
        ++executedOps;
        ++state.revision;
        if (op.kind == inventory::SlotOperationKind::SelectHotbarSlot) {
            state.player.selectedHotbarSlot = op.toSlot;
            return true;
        }
        auto* src = state.getSlotMutable(op.fromSlot);
        auto* dst = state.getSlotMutable(op.toSlot);
        if (!src || !dst) return false;

        if (op.kind == inventory::SlotOperationKind::MoveToEmpty) {
            if (!dst->isEmpty()) return false;
            *dst = *src;
            *src = inventory::ItemStackData{};
            return true;
        }
        if (op.kind == inventory::SlotOperationKind::SwapSlots) {
            std::swap(*src, *dst);
            return true;
        }
        if (op.kind == inventory::SlotOperationKind::MergeStack) {
            if (static_cast<int>(dst->count) + static_cast<int>(src->count) > dst->maxStackSize) return false;
            dst->count = static_cast<uint8_t>(dst->count + src->count);
            *src = inventory::ItemStackData{};
            return true;
        }
        return false;
    }

    int totalItemCount(const std::string& itemId) const {
        const auto norm = inventory::ItemClassifier::normalizeId(itemId);
        int total = 0;
        for (const auto& s : state.slots) {
            if (!s.isEmpty() && inventory::ItemClassifier::normalizeId(s.itemId) == norm) {
                total += s.count;
            }
        }
        if (!state.offhand.isEmpty() && inventory::ItemClassifier::normalizeId(state.offhand.itemId) == norm) {
            total += state.offhand.count;
        }
        return total;
    }
};

} // namespace smartinv::test
