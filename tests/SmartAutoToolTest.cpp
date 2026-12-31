#include "TestFramework.hpp"

#include "smartinv/modules/autotool/SmartAutoTool.hpp"
#include "smartinv/sdk/BlockAdapter.hpp"

using namespace smartinv;
using namespace smartinv::inventory;
using namespace smartinv::modules::autotool;
using namespace smartinv::test;

SMARTINV_TEST(BasicBlockToToolMappings) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:stick", 1);
    backend.state.slots[1] = makeItem("minecraft:iron_shovel", 1, 0, 250);
    backend.state.slots[2] = makeItem("minecraft:iron_pickaxe", 1, 0, 250);
    backend.state.slots[3] = makeItem("minecraft:iron_axe", 1, 0, 250);
    backend.state.slots[4] = makeItem("minecraft:iron_hoe", 1, 0, 250);
    backend.state.slots[5] = makeItem("minecraft:shears", 1, 0, 238);
    backend.state.slots[6] = makeItem("minecraft:iron_sword", 1, 0, 250);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoTool autoTool(exec, bus);
    config::ModConfig cfg{};

    // 1. Dirt -> Shovel
    backend.state.player.selectedHotbarSlot = 0;
    auto r1 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:dirt"));
    CHECK(r1.switched && r1.toSlot == 1);

    // 2. Stone -> Pickaxe
    backend.state.player.selectedHotbarSlot = 0;
    auto r2 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(r2.switched && r2.toSlot == 2);

    // 3. Wood -> Axe
    backend.state.player.selectedHotbarSlot = 0;
    auto r3 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:oak_log"));
    CHECK(r3.switched && r3.toSlot == 3);

    // 4. Hay Bale -> Hoe
    backend.state.player.selectedHotbarSlot = 0;
    auto r4 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:hay_block"));
    CHECK(r4.switched && r4.toSlot == 4);

    // 5. Wool -> Shears
    backend.state.player.selectedHotbarSlot = 0;
    auto r5 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:white_wool"));
    CHECK(r5.switched && r5.toSlot == 5);

    // 6. Cobweb -> Sword or Shears
    backend.state.player.selectedHotbarSlot = 0;
    auto r6 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:cobweb"));
    CHECK(r6.switched && (r6.toSlot == 5 || r6.toSlot == 6));

    // 7. Concrete Powder -> Shovel vs 8. Concrete -> Pickaxe
    backend.state.player.selectedHotbarSlot = 0;
    auto r7 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:red_concrete_powder"));
    CHECK(r7.switched && r7.toSlot == 1);

    backend.state.player.selectedHotbarSlot = 0;
    auto r8 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:red_concrete"));
    CHECK(r8.switched && r8.toSlot == 2);
}

SMARTINV_TEST(NeverUseGoldPickaxeOnDiamondOre) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:golden_pickaxe", 1, 0, 32, {{EnchantId::Efficiency, 5}});
    backend.state.slots[1] = makeItem("minecraft:iron_pickaxe", 1, 0, 250);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoTool autoTool(exec, bus);
    config::ModConfig cfg{};

    // 9 & 10: Diamond Ore requires Iron+ harvest tier; Gold Pickaxe is faster but CANNOT harvest!
    auto r = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:diamond_ore"));
    CHECK(r.switched && r.toSlot == 1);
}

SMARTINV_TEST(EfficiencyVsUnenchantedAndEnchantModes) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561);
    backend.state.slots[1] = makeItem("minecraft:iron_pickaxe", 1, 0, 250, {{EnchantId::Efficiency, 4}});
    backend.state.slots[2] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561, {{EnchantId::SilkTouch, 1}});
    backend.state.slots[3] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561, {{EnchantId::Fortune, 3}});

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoTool autoTool(exec, bus);
    config::ModConfig cfg{};

    // 11. Iron Efficiency IV (speed 6 + 17 = 23) beats unenchanted Diamond (speed 8) on stone
    auto rEff = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(rEff.switched && rEff.toSlot == 1);

    // 12. Silk Touch Mode on Diamond Ore
    cfg.autoTool.selectionMode = config::ToolSelectionMode::SilkTouch;
    backend.state.player.selectedHotbarSlot = 0;
    auto rSilk = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:diamond_ore"));
    CHECK(rSilk.switched && rSilk.toSlot == 2);

    // 13. Fortune Mode on Diamond Ore
    cfg.autoTool.selectionMode = config::ToolSelectionMode::Fortune;
    backend.state.player.selectedHotbarSlot = 0;
    auto rFort = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:diamond_ore"));
    CHECK(rFort.switched && rFort.toSlot == 3);

    // 14. Keep current if best tool is already held
    backend.state.player.selectedHotbarSlot = 3;
    auto rSame = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:diamond_ore"));
    CHECK(!rSame.switched);
}

SMARTINV_TEST(SwitchBackMultiBlockAndManualOverride) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:torch", 32);
    backend.state.slots[1] = makeItem("minecraft:diamond_shovel", 1, 0, 1561);
    backend.state.slots[2] = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoTool autoTool(exec, bus);
    config::ModConfig cfg{};
    cfg.autoTool.switchBack = true;
    cfg.autoTool.switchBackDelayMs = 200; // 4 ticks

    // 15 & 16. Continuous mining: Dirt -> Stone remembers slot 0 ONCE
    backend.state.player.selectedHotbarSlot = 0;
    auto r1 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:dirt"));
    CHECK(r1.switched && r1.toSlot == 1);
    auto r2 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(r2.switched && r2.toSlot == 2);
    CHECK(autoTool.rememberedOriginalSlot() == 0);

    autoTool.onStopBreakBlock(10);
    backend.state.player.tick = 14;
    autoTool.onTick(cfg, backend.state);
    CHECK(backend.state.player.selectedHotbarSlot == 0);

    // 17. Respect manual slot selection
    auto r3 = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:dirt"));
    CHECK(r3.switched && r3.toSlot == 1);
    autoTool.onManualSlotSelected(2);
    autoTool.onStopBreakBlock(20);
    backend.state.player.selectedHotbarSlot = 2;
    backend.state.player.tick = 30;
    autoTool.onTick(cfg, backend.state);
    CHECK(backend.state.player.selectedHotbarSlot == 2); // did NOT steal control back
}

SMARTINV_TEST(ToolSaveRespectGuiGuardAndNullPlayer) {
    MockInventoryBackend backend;
    // 18. Diamond pickaxe at 5 remaining durability (protected by Tool Save <= 10)
    backend.state.slots[0] = makeItem("minecraft:stick", 1);
    backend.state.slots[1] = makeItem("minecraft:diamond_pickaxe", 1, 1556, 1561);
    backend.state.slots[2] = makeItem("minecraft:iron_pickaxe", 1, 0, 250);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoTool autoTool(exec, bus);
    config::ModConfig cfg{};

    auto r = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(r.switched && r.toSlot == 2); // skipped endangered diamond pickaxe

    // 19. Do not switch when GUI is open
    backend.state.player.selectedHotbarSlot = 0;
    backend.state.player.guiOpen = true;
    auto rGui = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(!rGui.switched);

    // 20. Do not crash when LocalPlayer invalid
    backend.state.player.guiOpen = false;
    backend.state.player.playerValid = false;
    auto rNull = autoTool.onStartBreakBlock(cfg, backend.state, sdk::BlockAdapter::inferFromBlockId("minecraft:stone"));
    CHECK(!rNull.switched);
}

SMARTINV_TEST(ComprehensiveBedrockBlockCoverage) {
    BlockClassifier bc;
    // Pickaxe blocks previously missing or Bedrock-specific
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:lit_furnace")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:cobblestone_stairs")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:stone_brick_slab")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:deepslate_tile_wall")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:waxed_oxidized_copper_bulb")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:iron_bars")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:lantern")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:hopper")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:crafter")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:red_shulker_box")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:lit_deepslate_redstone_ore")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:mud_brick_stairs")).primary == PreferredToolKind::Pickaxe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:tuff_bricks")).primary == PreferredToolKind::Pickaxe);

    // Axe blocks across all wood families & Bedrock names
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:spruce_door")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:bamboo_trapdoor")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:dark_oak_slab")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:pale_oak_log")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:creaking_heart")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:crimson_stairs")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:ladder")).primary == PreferredToolKind::Axe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:trapdoor")).primary == PreferredToolKind::Axe);

    // Shovel blocks (Bedrock-specific + concrete powder disambiguation)
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:top_snow")).primary == PreferredToolKind::Shovel);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:suspicious_gravel")).primary == PreferredToolKind::Shovel);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:dirt_with_roots")).primary == PreferredToolKind::Shovel);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:blue_concrete_powder")).primary == PreferredToolKind::Shovel);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:blue_concrete")).primary == PreferredToolKind::Pickaxe);

    // Hoe & Shears blocks
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:pale_moss_block")).primary == PreferredToolKind::Hoe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:pale_oak_leaves")).primary == PreferredToolKind::Hoe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:moss_carpet")).primary == PreferredToolKind::Hoe);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:red_carpet")).primary == PreferredToolKind::Shears);
    CHECK(bc.classify(sdk::BlockAdapter::inferFromBlockId("minecraft:tallgrass")).primary == PreferredToolKind::Shears);
}

int main() {
    return runAllTests("SmartAutoToolTest");
}
