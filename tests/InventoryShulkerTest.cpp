#include "TestFramework.hpp"

#include "smartinv/modules/shulker/InventoryShulker.hpp"
#include "smartinv/modules/shulker/ShulkerRecognizer.hpp"

using namespace smartinv;
using namespace smartinv::inventory;
using namespace smartinv::modules::shulker;
using namespace smartinv::test;

SMARTINV_TEST(RecognizesAllColorsAndRenamedShulkers) {
    auto undyed = makeItem("minecraft:shulker_box");
    auto red = makeItem("minecraft:red_shulker_box");
    red.customName = "Mining Kit";
    auto lightBlue = makeItem("minecraft:light_blue_shulker_box");
    auto chest = makeItem("minecraft:chest");

    CHECK(ShulkerRecognizer::isShulkerBox(undyed));
    CHECK(ShulkerRecognizer::detectColor(undyed) == "undyed");
    CHECK(ShulkerRecognizer::isShulkerBox(red));
    CHECK(ShulkerRecognizer::detectColor(red) == "red");
    CHECK(ShulkerRecognizer::isShulkerBox(lightBlue));
    CHECK(ShulkerRecognizer::detectColor(lightBlue) == "light_blue");
    CHECK(!ShulkerRecognizer::isShulkerBox(chest));

    // Never allow nesting a Shulker inside a Shulker
    CHECK(!ShulkerRecognizer::canInsertIntoShulker(red));
    CHECK(ShulkerRecognizer::canInsertIntoShulker(makeItem("minecraft:diamond", 16)));
}

SMARTINV_TEST(DistinguishesEmptyVsNoDataAndReadOnlyPreview) {
    MockInventoryBackend backend;
    backend.state.slots[10] = makeItem("minecraft:purple_shulker_box");
    backend.state.slots[10].shulkerDataHash = "h_empty";
    backend.state.slots[11] = makeItem("minecraft:blue_shulker_box");
    backend.state.slots[11].shulkerDataHash = "h_nodata";

    events::EventBus bus;
    InventoryShulker shulker(bus, ShulkerAccessCapability::ReadOnly);
    config::ShulkerConfig cfg{};

    ShulkerContentProvider provider = [](int slot, const ItemStackData& item) {
        ShulkerContents c{};
        c.color = item.shulkerColor;
        c.dataHash = item.shulkerDataHash;
        if (slot == 10) {
            c.status = ShulkerDataStatus::Empty;
        } else {
            c.status = ShulkerDataStatus::NoData;
        }
        return c;
    };

    auto pEmpty = shulker.previewShulker(cfg, backend.state, 10, provider);
    CHECK(pEmpty.active && pEmpty.contents.status == ShulkerDataStatus::Empty);
    CHECK(pEmpty.capability == ShulkerAccessCapability::ReadOnly);

    auto pNoData = shulker.previewShulker(cfg, backend.state, 11, provider);
    CHECK(pNoData.active && pNoData.contents.status == ShulkerDataStatus::NoData);
    CHECK(!pNoData.contents.hasValidData());
    // Preview must never execute any inventory transaction
    CHECK(backend.executedOps == 0);
}

SMARTINV_TEST(ShulkerSearchByItemAndEnchantmentWithCacheInvalidation) {
    MockInventoryBackend backend;
    backend.state.slots[12] = makeItem("minecraft:yellow_shulker_box");
    backend.state.slots[12].customName = "Tools";
    backend.state.slots[12].shulkerDataHash = "v1";

    events::EventBus bus;
    InventoryShulker shulker(bus, ShulkerAccessCapability::ReadOnly);
    config::ShulkerConfig cfg{};

    int providerCalls = 0;
    ShulkerContentProvider provider = [&](int, const ItemStackData& item) {
        ++providerCalls;
        ShulkerContents c{};
        c.status = ShulkerDataStatus::HasItems;
        c.customName = item.customName;
        c.color = item.shulkerColor;
        c.dataHash = item.shulkerDataHash;
        c.slots[3] = makeItem("minecraft:diamond_pickaxe", 1, 20, 1561, {{EnchantId::Fortune, 3}});
        c.slots[7] = makeItem("minecraft:cooked_beef", 64);
        c.usedSlots = 2;
        return c;
    };

    auto r1 = shulker.search(cfg, backend.state, "Fortune III", provider);
    CHECK(r1.size() == 1);
    CHECK(r1[0].inventorySlot == 12 && r1[0].shulkerSlot == 3);
    CHECK(r1[0].shulkerName == "Tools");
    CHECK(r1[0].capability == ShulkerAccessCapability::ReadOnly);
    CHECK(providerCalls == 1);

    // Second search on same revision hits cache!
    auto r2 = shulker.search(cfg, backend.state, "food", provider);
    CHECK(r2.size() == 1 && r2[0].shulkerSlot == 7);
    CHECK(providerCalls == 1);

    // Revision changes -> cache invalidates
    ++backend.state.revision;
    auto r3 = shulker.search(cfg, backend.state, "pickaxe", provider);
    CHECK(r3.size() == 1);
    CHECK(providerCalls == 2);
}

SMARTINV_TEST(SafetyRulesRefuseReadOnlyAndStaleShulkerMutations) {
    MockInventoryBackend backend;
    backend.state.slots[10] = makeItem("minecraft:red_shulker_box");
    backend.state.slots[10].shulkerDataHash = "hashA";

    ShulkerContents contents{};
    contents.status = ShulkerDataStatus::HasItems;
    contents.slots[0] = makeItem("minecraft:diamond", 16);
    contents.usedSlots = 1;

    events::EventBus bus;
    // Capability A (ReadOnly) MUST refuse transfer
    InventoryShulker ro(bus, ShulkerAccessCapability::ReadOnly);
    auto resRo = ro.validateDirectTransfer(backend.state, 10, 0, 11, false, "hashA", contents);
    CHECK(!resRo.allowed);

    // Capability B (ReadAndWrite) validates stale hash & moved shulker
    InventoryShulker rw(bus, ShulkerAccessCapability::ReadAndWrite);
    auto resStale = rw.validateDirectTransfer(backend.state, 10, 0, 11, false, "hashOLD", contents);
    CHECK(!resStale.allowed);

    auto resOk = rw.validateDirectTransfer(backend.state, 10, 0, 11, false, "hashA", contents);
    CHECK(resOk.allowed);

    // Shulker removed from slot -> refused
    backend.state.slots[10] = ItemStackData{};
    auto resMissing = rw.validateDirectTransfer(backend.state, 10, 0, 11, false, "hashA", contents);
    CHECK(!resMissing.allowed);
}

int main() {
    return runAllTests("InventoryShulkerTest");
}
