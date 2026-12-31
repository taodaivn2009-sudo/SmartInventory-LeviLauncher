#include "smartinv/sdk/BlockAdapter.hpp"

#include <algorithm>
#include <cctype>

namespace smartinv::sdk {

namespace {

bool endsWith(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

bool contains(std::string_view s, std::string_view needle) {
    return s.find(needle) != std::string_view::npos;
}

} // namespace

std::string BlockAdapter::normalizeBlockId(std::string_view raw) {
    std::string out;
    out.reserve(raw.size() + 10);
    for (char c : raw) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (out.starts_with("tile.")) out.erase(0, 5);
    if (out.ends_with(".name")) out.erase(out.size() - 5);
    if (!out.empty() && out.find(':') == std::string::npos) {
        out.insert(0, "minecraft:");
    }
    return out;
}

BlockContext BlockAdapter::inferFromBlockId(std::string_view rawBlockId) {
    BlockContext ctx{};
    ctx.blockId = normalizeBlockId(rawBlockId);
    std::string_view name = ctx.blockId;
    if (name.starts_with("minecraft:")) name.remove_prefix(10);

    // Unbreakable blocks (Section 7.8)
    if (name == "bedrock" || name == "barrier" || name == "command_block" ||
        name == "chain_command_block" || name == "repeating_command_block" ||
        name == "structure_block" || name == "structure_void" || name == "jigsaw" ||
        name == "end_portal_frame" || name == "end_portal" || name == "end_gateway" ||
        name == "nether_portal" || name == "light_block" || name.starts_with("light_block_") ||
        name == "border_block" || name == "allow" || name == "deny" || name == "reinforced_deepslate") {
        ctx.unbreakable = true;
        ctx.hardness = -1.0f;
        return ctx;
    }

    // Instant break / no-tool blocks (Section 7.7)
    if (name == "torch" || name == "soul_torch" || name == "redstone_torch" ||
        name == "unlit_redstone_torch" || name == "copper_torch" ||
        name == "redstone_wire" || name == "redstone_dust" ||
        name == "repeater" || name == "unpowered_repeater" || name == "powered_repeater" ||
        name == "comparator" || name == "unpowered_comparator" || name == "powered_comparator" ||
        name == "tripwire" || name == "trip_wire" || name == "tripwire_hook" ||
        name == "dandelion" || name == "poppy" || name == "yellow_flower" || name == "red_flower" ||
        endsWith(name, "_tulip") || name == "cornflower" || name == "oxeye_daisy" ||
        name == "lily_of_the_valley" || name == "allium" || name == "azure_bluet" ||
        name == "blue_orchid" || name == "wither_rose" || name == "torchflower" ||
        name == "pitcher_plant" || name == "sunflower" || name == "lilac" ||
        name == "rose_bush" || name == "peony" || name == "eyeblossom" ||
        name == "open_eyeblossom" || name == "closed_eyeblossom" || name == "pink_petals" ||
        name == "wildflowers" || name == "brown_mushroom" || name == "red_mushroom" ||
        name == "crimson_fungus" || name == "warped_fungus" ||
        name == "crimson_roots" || name == "warped_roots" ||
        name == "wheat" || name == "carrots" || name == "potatoes" || name == "beetroots" ||
        name == "nether_wart" || name == "sweet_berry_bush" || name == "melon_stem" ||
        name == "pumpkin_stem" || name == "reeds" || name == "sugar_cane" ||
        endsWith(name, "_sapling") || name == "sapling" || name == "mangrove_propagule" ||
        name == "slime" || name == "slime_block" || name == "honey_block" ||
        name == "tnt" || name == "underwater_tnt" || name == "scaffolding" ||
        name == "flower_pot" || name == "decorated_pot" || name == "spore_blossom" ||
        name == "lily_pad" || name == "waterlily" || name == "azalea" || name == "flowering_azalea" ||
        name == "small_dripleaf_block" || name == "end_rod") {
        ctx.instantBreak = true;
        ctx.hardness = 0.0f;
        return ctx;
    }

    // Tier 4: Diamond+ harvest requirement
    if (name == "obsidian" || name == "crying_obsidian" || name == "ancient_debris" ||
        name == "respawn_anchor" || name == "netherite_block") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 4;
        ctx.hardness = (name == "ancient_debris") ? 30.0f : 50.0f;
        ctx.blockTags.push_back("minecraft:diamond_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    }
    // Tier 3: Iron+ harvest requirement
    else if (contains(name, "diamond_ore") || contains(name, "emerald_ore") ||
             contains(name, "gold_ore") && !contains(name, "nether_gold_ore") ||
             contains(name, "redstone_ore") ||
             name == "diamond_block" || name == "emerald_block" ||
             name == "gold_block" || name == "raw_gold_block") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 3;
        ctx.affectedByFortune = contains(name, "_ore");
        ctx.affectedBySilkTouch = contains(name, "_ore");
        ctx.blockTags.push_back("minecraft:iron_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    }
    // Tier 2: Stone+ harvest requirement (Iron, Copper, Lapis, all Copper variants)
    else if (contains(name, "iron_ore") || contains(name, "copper_ore") ||
             contains(name, "lapis_ore") || name == "iron_block" ||
             name == "raw_iron_block" || name == "lapis_block" ||
             contains(name, "copper")) {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 2;
        ctx.affectedByFortune = contains(name, "_ore");
        ctx.affectedBySilkTouch = contains(name, "_ore");
        ctx.blockTags.push_back("minecraft:stone_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    }
    // Tier 1: Wood/Gold+ harvest requirement
    else if (contains(name, "coal_ore") || contains(name, "quartz_ore") ||
             name == "nether_gold_ore" || name == "gilded_blackstone") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 1;
        ctx.affectedByFortune = true;
        ctx.affectedBySilkTouch = true;
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    }

    if (name == "glowstone" || name == "glass" || endsWith(name, "_glass") ||
        endsWith(name, "_glass_pane") || name == "glass_pane" || name == "tinted_glass" ||
        name == "ice" || name == "packed_ice" || name == "blue_ice" ||
        name == "grass_block" || name == "grass" || name == "mycelium" || name == "podzol" ||
        name == "bookshelf" || name == "chiseled_bookshelf" || name == "ender_chest" ||
        name == "amethyst_cluster" || contains(name, "amethyst_bud") ||
        contains(name, "sculk") || name == "stone" || name == "deepslate" ||
        name == "bee_nest" || name == "beehive" || name == "sea_lantern" ||
        name == "turtle_egg" || name == "sniffer_egg" || name == "campfire" || name == "soul_campfire") {
        ctx.affectedBySilkTouch = true;
    }

    if (name == "gravel" || name == "glowstone" || name == "melon" || name == "melon_block" ||
        name == "sea_lantern" || name == "clay" || name == "amethyst_cluster" ||
        name == "gilded_blackstone" || name == "nether_gold_ore") {
        ctx.affectedByFortune = true;
    }

    return ctx;
}

} // namespace smartinv::sdk
