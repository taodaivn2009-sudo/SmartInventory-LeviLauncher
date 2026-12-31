#include "TestFramework.hpp"

#include "smartinv/modules/autorefill/SmartAutoRefill.hpp"

using namespace smartinv;
using namespace smartinv::inventory;
using namespace smartinv::modules::autorefill;
using namespace smartinv::test;

SMARTINV_TEST(Trigger1DepletionAndEventBackedGuard) {
    MockInventoryBackend backend;
    backend.state.slots[0] = makeItem("minecraft:cobblestone", 1);
    backend.state.slots[15] = makeItem("minecraft:cobblestone", 64);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoRefill refill(tx, exec, bus);
    AutoRefillConfig cfg{};

    auto provider = [&](InventorySnapshot& s) { return backend.readAuthoritativeSnapshot(s); };

    // Initial tick tracks cobblestone in slot 0
    (void)refill.onTick(cfg, backend.state, provider);

    // Tick 2: disappears WITHOUT valid consumption flag (e.g., manual drop / resync) -> MUST NOT refill
    backend.state.player.tick = 2;
    backend.state.slots[0] = ItemStackData{};
    auto repNoFlag = refill.onTick(cfg, backend.state, provider);
    CHECK(!repNoFlag.mainhandActed);
    CHECK(backend.state.slots[0].isEmpty());

    // Reset with valid consumption flag
    backend.state.player.tick = 5;
    backend.state.slots[0] = makeItem("minecraft:cobblestone", 1);
    (void)refill.onTick(cfg, backend.state, provider);

    refill.onConsumptionEvent(events::ItemConsumptionEvent{
        .action = events::ConsumptionAction::PlaceBlock,
        .isOffhand = false,
        .slotIndex = 0,
        .itemId = "minecraft:cobblestone",
        .tick = 6,
    });
    backend.state.player.tick = 6;
    backend.state.slots[0] = ItemStackData{};
    auto repOk = refill.onTick(cfg, backend.state, provider);
    CHECK(repOk.mainhandActed);
    CHECK(backend.state.slots[0].itemId == "minecraft:cobblestone");
    CHECK(backend.state.slots[0].count == 64);
    CHECK(backend.state.slots[15].isEmpty());
}

SMARTINV_TEST(Trigger2ConsumableContainersAndBucketGuard) {
    MockInventoryBackend backend;
    auto provider = [&](InventorySnapshot& s) { return backend.readAuthoritativeSnapshot(s); };

    // Default config: refillEmptyBuckets MUST be false!
    AutoRefillConfig cfg{};
    CHECK(cfg.refillEmptyBuckets == false);
    CHECK(cfg.refillConsumableContainers == true);

    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoRefill refill(tx, exec, bus);

    // Water Bucket -> Bucket when refillEmptyBuckets == false MUST STOP at Tier 1
    backend.state.slots[0] = makeItem("minecraft:water_bucket", 1, 0, 0, {}, 1);
    backend.state.slots[10] = makeItem("minecraft:water_bucket", 1, 0, 0, {}, 1);
    (void)refill.onTick(cfg, backend.state, provider);

    refill.onConsumptionEvent({events::ConsumptionAction::ItemUse, false, 0, "minecraft:water_bucket", 2});
    backend.state.player.tick = 2;
    backend.state.slots[0] = makeItem("minecraft:bucket", 1, 0, 0, {}, 16);
    auto repBucketOff = refill.onTick(cfg, backend.state, provider);
    CHECK(!repBucketOff.mainhandActed);
    CHECK(backend.state.slots[0].itemId == "minecraft:bucket");

    // Now test Honey Bottle -> Glass Bottle with Priority 1 Merge into existing Glass Bottle stack!
    backend.state.player.tick = 10;
    backend.state.slots[0] = makeItem("minecraft:honey_bottle", 1, 0, 0, {}, 16);
    backend.state.slots[20] = makeItem("minecraft:glass_bottle", 4, 0, 0, {}, 64);
    backend.state.slots[25] = makeItem("minecraft:honey_bottle", 3, 0, 0, {}, 16);
    (void)refill.onTick(cfg, backend.state, provider);

    refill.onConsumptionEvent({events::ConsumptionAction::ItemCompleteUse, false, 0, "minecraft:honey_bottle", 11});
    backend.state.player.tick = 11;
    backend.state.slots[0] = makeItem("minecraft:glass_bottle", 1, 0, 0, {}, 64);
    auto repBottle = refill.onTick(cfg, backend.state, provider);
    CHECK(repBottle.mainhandActed);
    CHECK(backend.state.slots[0].itemId == "minecraft:honey_bottle");
    CHECK(backend.state.slots[20].itemId == "minecraft:glass_bottle");
    CHECK(backend.state.slots[20].count == 5); // Merged! Zero bottle loss!
    CHECK(backend.state.slots[25].isEmpty());
}

SMARTINV_TEST(Tier2StrictSearchScopeNeverTouchesHotbarOrOppositeHand) {
    MockInventoryBackend backend;
    backend.state.slots[1] = makeItem("minecraft:oak_planks", 64); // Inactive hotbar slot!
    backend.state.offhand = makeItem("minecraft:arrow", 64);       // Opposite hand!

    AutoRefillConfig cfg{};
    auto refBlock = makeItem("minecraft:oak_planks", 1);
    auto cands = ItemMatcher::findCandidates(cfg, backend.state, refBlock, HandType::Mainhand);
    CHECK(cands.empty()); // Must NEVER take from hotbar 0..8!

    auto refArrow = makeItem("minecraft:arrow", 1);
    auto candsArrow = ItemMatcher::findCandidates(cfg, backend.state, refArrow, HandType::Mainhand);
    CHECK(candsArrow.empty()); // Must NEVER take from opposite hand!
}

SMARTINV_TEST(Tier3MatchingRulesIsolationAndFoodExclusions) {
    AutoRefillConfig cfg{};

    // Building blocks: exact only
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:oak_planks"), makeItem("minecraft:birch_planks"), HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:red_concrete"), makeItem("minecraft:blue_concrete"), HandType::Mainhand) == MatchLevel::None);

    // Tools: Silk Touch / Fortune strict isolation
    auto diaFort = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561, {{EnchantId::Fortune, 3}});
    auto ironFort = makeItem("minecraft:iron_pickaxe", 1, 0, 250, {{EnchantId::Fortune, 1}});
    auto diaSilk = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561, {{EnchantId::SilkTouch, 1}});
    auto diaPlain = makeItem("minecraft:diamond_pickaxe", 1, 0, 1561);
    auto diaAxe = makeItem("minecraft:diamond_axe", 1, 0, 1561, {{EnchantId::Fortune, 3}});

    CHECK(ItemMatcher::matchItem(cfg, diaFort, ironFort, HandType::Mainhand) == MatchLevel::Level2Fallback);
    CHECK(ItemMatcher::matchItem(cfg, diaFort, diaSilk, HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, diaFort, diaPlain, HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, diaFort, diaAxe, HandType::Mainhand) == MatchLevel::None);

    // Weapons: Sword != Axe, Bow != Crossbow
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:diamond_sword", 1, 0, 1561),
                                 makeItem("minecraft:diamond_axe", 1, 0, 1561), HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:bow", 1, 0, 384),
                                 makeItem("minecraft:crossbow", 1, 0, 465), HandType::Mainhand) == MatchLevel::None);

    // Food: Cooked Beef -> Cooked Chicken allowed; Bread -> Golden Apple / Rotten Flesh forbidden; Golden Apple -> Golden Apple allowed!
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:cooked_beef"), makeItem("minecraft:cooked_chicken"), HandType::Mainhand) == MatchLevel::Level2Fallback);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:bread"), makeItem("minecraft:golden_apple"), HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:bread"), makeItem("minecraft:rotten_flesh"), HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:golden_apple"), makeItem("minecraft:golden_apple"), HandType::Mainhand) == MatchLevel::Level1Exact);
    CHECK(ItemMatcher::matchItem(cfg, makeItem("minecraft:golden_apple"), makeItem("minecraft:enchanted_golden_apple"), HandType::Mainhand) == MatchLevel::None);

    // Potions: Healing II -> Healing I allowed; Regular -> Splash forbidden; Healing -> Poison forbidden
    auto heal2 = makeItem("minecraft:potion", 1, 0, 0, {}, 1);
    heal2.potion = {true, PotionForm::Regular, "healing", 2, false, ""};
    auto heal1 = makeItem("minecraft:potion", 1, 0, 0, {}, 1);
    heal1.potion = {true, PotionForm::Regular, "healing", 1, false, ""};
    auto splashHeal = makeItem("minecraft:splash_potion", 1, 0, 0, {}, 1);
    splashHeal.potion = {true, PotionForm::Splash, "healing", 2, false, ""};
    auto poison = makeItem("minecraft:potion", 1, 0, 0, {}, 1);
    poison.potion = {true, PotionForm::Regular, "poison", 1, false, ""};

    CHECK(ItemMatcher::matchItem(cfg, heal2, heal1, HandType::Mainhand) == MatchLevel::Level2Fallback);
    CHECK(ItemMatcher::matchItem(cfg, heal2, splashHeal, HandType::Mainhand) == MatchLevel::None);
    CHECK(ItemMatcher::matchItem(cfg, heal2, poison, HandType::Mainhand) == MatchLevel::None);
}

SMARTINV_TEST(Tier4RankingPreferSmallestStackAndDurableLexicographic) {
    MockInventoryBackend backend;
    AutoRefillConfig cfg{};
    cfg.preferSmallestStack = true;

    backend.state.slots[10] = makeItem("minecraft:stone", 32);
    backend.state.slots[20] = makeItem("minecraft:stone", 16);
    backend.state.slots[30] = makeItem("minecraft:stone", 16); // Higher slot index wins tie!

    auto ref = makeItem("minecraft:stone", 1);
    auto cands = ItemMatcher::findCandidates(cfg, backend.state, ref, HandType::Mainhand);
    auto best = CandidateSelector::selectBest(cfg, ref, cands);
    CHECK(best.has_value() && best->slotIndex == 30);

    // Durable equipment ranking + Anti-Ping-Pong filter
    MockInventoryBackend b2;
    b2.state.slots[10] = makeItem("minecraft:diamond_pickaxe", 1, 1555, 1561); // 6 dur -> REJECTED by Anti-Ping-Pong!
    b2.state.slots[12] = makeItem("minecraft:iron_pickaxe", 1, 0, 250, {{EnchantId::Efficiency, 5}});
    b2.state.slots[15] = makeItem("minecraft:netherite_pickaxe", 1, 0, 2031, {{EnchantId::Efficiency, 1}});

    auto refPick = makeItem("minecraft:diamond_pickaxe", 1, 1555, 1561);
    auto pickCands = ItemMatcher::findCandidates(cfg, b2.state, refPick, HandType::Mainhand);
    // Level 1 Diamond pickaxe was filtered out by Anti-Ping-Pong -> automatically falls back to Level 2!
    CHECK(pickCands.size() == 2);
    auto bestPick = CandidateSelector::selectBest(cfg, refPick, pickCands);
    // Netherite outranks Iron regardless of enchant level (Priority 1 Material Tier)
    CHECK(bestPick.has_value() && bestPick->slotIndex == 15);
}

SMARTINV_TEST(Tier5ToolSaveFallbackEmptySlotAndFullInventorySuppression) {
    MockInventoryBackend backend;
    auto provider = [&](InventorySnapshot& s) { return backend.readAuthoritativeSnapshot(s); };
    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    int warnings = 0;
    bus.subscribeNotification([&](const events::NotificationEvent& ev) {
        if (ev.severity == events::NotificationEvent::Severity::Warning) ++warnings;
    });
    SmartAutoRefill refill(tx, exec, bus);
    AutoRefillConfig cfg{};

    // Case A: Empty slot exists -> move to HIGHEST empty slot in 9..35 (slot 35)
    backend.state.slots[0] = makeItem("minecraft:diamond_pickaxe", 1, 1555, 1561); // 6 durability <= 10
    auto repMove = refill.onTick(cfg, backend.state, provider);
    CHECK(repMove.mainhandActed);
    CHECK(backend.state.slots[0].isEmpty());
    CHECK(backend.state.slots[35].itemId == "minecraft:diamond_pickaxe");

    // Case B: Main Inventory FULL -> NEVER drop, warn ONCE, suppress repeat warnings!
    MockInventoryBackend fullBackend;
    auto fullProvider = [&](InventorySnapshot& s) { return fullBackend.readAuthoritativeSnapshot(s); };
    fullBackend.state.slots[0] = makeItem("minecraft:diamond_pickaxe", 1, 1555, 1561);
    for (int i = 9; i < 36; ++i) {
        fullBackend.state.slots[static_cast<size_t>(i)] = makeItem("minecraft:dirt", 64);
    }

    TransactionManager tx2(fullBackend);
    AtomicSlotExecutor exec2(tx2);
    SmartAutoRefill refill2(tx2, exec2, bus);

    warnings = 0;
    auto r1 = refill2.onTick(cfg, fullBackend.state, fullProvider);
    CHECK(!r1.mainhandActed);
    CHECK(r1.mainhandState == AutoRefillState::SUPPRESSED);
    CHECK(warnings == 1);
    CHECK(fullBackend.state.slots[0].itemId == "minecraft:diamond_pickaxe"); // Kept safely!

    // Next tick: MUST NOT spam warning
    fullBackend.state.player.tick = 2;
    auto r2 = refill2.onTick(cfg, fullBackend.state, fullProvider);
    CHECK(r2.mainhandState == AutoRefillState::SUPPRESSED);
    CHECK(warnings == 1);

    // Repair tool -> suppression clears; damage again -> warns again
    fullBackend.state.player.tick = 3;
    fullBackend.state.slots[0].damage = 0;
    (void)refill2.onTick(cfg, fullBackend.state, fullProvider);
    fullBackend.state.player.tick = 4;
    fullBackend.state.slots[0].damage = 1555;
    (void)refill2.onTick(cfg, fullBackend.state, fullProvider);
    CHECK(warnings == 2);
}

SMARTINV_TEST(MainhandProcessedBeforeOffhandWithFreshSnapshot) {
    MockInventoryBackend backend;
    auto provider = [&](InventorySnapshot& s) { return backend.readAuthoritativeSnapshot(s); };
    TransactionManager tx(backend);
    AtomicSlotExecutor exec(tx);
    events::EventBus bus;
    SmartAutoRefill refill(tx, exec, bus);
    AutoRefillConfig cfg{};

    // Both hands hold arrows; ONLY ONE replacement stack exists in Main Inventory slot 35!
    backend.state.slots[0] = makeItem("minecraft:arrow", 1);
    backend.state.offhand = makeItem("minecraft:arrow", 1);
    backend.state.slots[35] = makeItem("minecraft:arrow", 32);

    (void)refill.onTick(cfg, backend.state, provider);

    refill.onConsumptionEvent({events::ConsumptionAction::Shoot, false, 0, "minecraft:arrow", 2});
    refill.onConsumptionEvent({events::ConsumptionAction::Shoot, true, kOffhandSlotIndex, "minecraft:arrow", 2});
    backend.state.player.tick = 2;
    backend.state.slots[0] = ItemStackData{};
    backend.state.offhand = ItemStackData{};

    auto rep = refill.onTick(cfg, backend.state, provider);
    // Mainhand takes slot 35; Offhand sees fresh snapshot where slot 35 is empty -> ZERO duplication!
    CHECK(rep.mainhandActed);
    CHECK(!rep.offhandActed);
    CHECK(backend.state.slots[0].count == 32);
    CHECK(backend.state.offhand.isEmpty());
    CHECK(backend.totalItemCount("minecraft:arrow") == 32);
}

int main() {
    return runAllTests("AutoRefillTest");
}
