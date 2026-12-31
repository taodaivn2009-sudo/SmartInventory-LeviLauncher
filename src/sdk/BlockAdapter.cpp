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
        name == "structure_block" || name == "jigsaw" || name == "end_portal_frame" ||
        name == "end_portal" || name == "nether_portal" || name == "light_block") {
        ctx.unbreakable = true;
        ctx.hardness = -1.0f;
        return ctx;
    }

    // Instant break / no-tool blocks (Section 7.7)
    if (name == "torch" || name == "soul_torch" || name == "redstone_torch" ||
        name == "redstone_wire" || name == "redstone_dust" ||
        name == "dandelion" || name == "poppy" || endsWith(name, "_tulip") ||
        name == "cornflower" || name == "oxeye_daisy" || name == "lily_of_the_valley" ||
        name == "brown_mushroom" || name == "red_mushroom" ||
        name == "wheat" || name == "carrots" || name == "potatoes" || name == "beetroots" ||
        name == "sugar_cane" || name == "tall_grass" || name == "short_grass" ||
        name == "slime_block" || name == "honey_block" || name == "tnt") {
        ctx.instantBreak = true;
        ctx.hardness = 0.0f;
        return ctx;
    }

    // Tiered harvest requirements
    if (name == "obsidian" || name == "crying_obsidian" || name == "ancient_debris" ||
        name == "respawn_anchor" || name == "netherite_block") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 4; // Diamond+
        ctx.hardness = (name == "ancient_debris") ? 30.0f : 50.0f;
        ctx.blockTags.push_back("minecraft:diamond_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    } else if (contains(name, "diamond_ore") || contains(name, "emerald_ore") ||
               contains(name, "gold_ore") || contains(name, "redstone_ore") ||
               name == "diamond_block" || name == "emerald_block" || name == "gold_block") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 3; // Iron+
        ctx.affectedByFortune = contains(name, "_ore");
        ctx.affectedBySilkTouch = contains(name, "_ore");
        ctx.blockTags.push_back("minecraft:iron_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    } else if (contains(name, "iron_ore") || contains(name, "copper_ore") ||
               contains(name, "lapis_ore") || name == "iron_block" ||
               name == "lapis_block" || contains(name, "copper_block") ||
               contains(name, "cut_copper")) {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 2; // Stone+
        ctx.affectedByFortune = contains(name, "_ore");
        ctx.affectedBySilkTouch = contains(name, "_ore");
        ctx.blockTags.push_back("minecraft:stone_tier_destructible");
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    } else if (contains(name, "coal_ore") || contains(name, "quartz_ore") ||
               name == "stone" || name == "cobblestone" || name == "deepslate" ||
               name == "cobbled_deepslate") {
        ctx.requiresToolForDrops = true;
        ctx.requiredHarvestTier = 1; // Wood/Gold+
        ctx.affectedByFortune = contains(name, "_ore");
        ctx.affectedBySilkTouch = true;
        ctx.blockTags.push_back("minecraft:is_pickaxe_item_destructible");
    }

    if (name == "glowstone" || name == "glass" || endsWith(name, "_glass") ||
        name == "ice" || name == "packed_ice" || name == "blue_ice" ||
        name == "grass_block" || name == "mycelium" || name == "podzol" ||
        name == "bookshelf" || name == "ender_chest" || name == "amethyst_cluster" ||
        contains(name, "sculk")) {
        ctx.affectedBySilkTouch = true;
    }

    if (name == "gravel" || name == "glowstone" || name == "melon" ||
        name == "sea_lantern" || name == "clay" || name == "amethyst_cluster") {
        ctx.affectedByFortune = true;
    }

    return ctx;
}

} // namespace smartinv::sdk
