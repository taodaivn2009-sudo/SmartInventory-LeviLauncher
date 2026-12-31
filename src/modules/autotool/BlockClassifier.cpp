#include "smartinv/modules/autotool/BlockClassifier.hpp"

namespace smartinv::modules::autotool {

namespace {

bool hasTag(const sdk::BlockContext& block, std::string_view tag) {
    for (const auto& t : block.blockTags) {
        if (t == tag) return true;
    }
    return false;
}

bool endsWith(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

bool contains(std::string_view s, std::string_view needle) {
    return s.find(needle) != std::string_view::npos;
}

} // namespace

void BlockClassifier::clearCache() {
    mCache.clear();
}

BlockToolPreference BlockClassifier::classify(const sdk::BlockContext& block) {
    // Only cache when no dynamic runtime tags override the block id
    if (block.blockTags.empty() && !block.isProtected && block.isWithinReach) {
        auto it = mCache.find(block.blockId);
        if (it != mCache.end()) return it->second;
        auto pref = classifyUncached(block);
        mCache.emplace(block.blockId, pref);
        return pref;
    }
    return classifyUncached(block);
}

BlockToolPreference BlockClassifier::classifyUncached(const sdk::BlockContext& block) {
    BlockToolPreference p{};
    p.requiresToolForDrops = block.requiresToolForDrops;
    p.requiredHarvestTier = block.requiredHarvestTier;
    p.fortuneApplicable = block.affectedByFortune;
    p.silkTouchApplicable = block.affectedBySilkTouch;
    p.unbreakable = block.unbreakable || block.isProtected || !block.isWithinReach;
    p.instantBreak = block.instantBreak;

    if (p.unbreakable) {
        p.primary = PreferredToolKind::Unbreakable;
        return p;
    }
    if (p.instantBreak) {
        p.primary = PreferredToolKind::None;
        return p;
    }

    // Priority 1: Runtime block tags (Data-driven, Section 8)
    if (hasTag(block, "minecraft:is_pickaxe_item_destructible") || hasTag(block, "stone") || hasTag(block, "metal")) {
        p.primary = PreferredToolKind::Pickaxe;
        return p;
    }
    if (hasTag(block, "minecraft:is_shovel_item_destructible") || hasTag(block, "dirt") || hasTag(block, "sand") || hasTag(block, "gravel")) {
        p.primary = PreferredToolKind::Shovel;
        return p;
    }
    if (hasTag(block, "minecraft:is_axe_item_destructible") || hasTag(block, "wood") || hasTag(block, "log")) {
        p.primary = PreferredToolKind::Axe;
        return p;
    }
    if (hasTag(block, "minecraft:is_hoe_item_destructible")) {
        p.primary = PreferredToolKind::Hoe;
        return p;
    }
    if (hasTag(block, "minecraft:is_shears_item_destructible")) {
        p.primary = PreferredToolKind::Shears;
        p.shearsForIntactHarvest = true;
        return p;
    }

    // Priority 2: Fallback classification (Section 7.1 - 7.7)
    std::string_view name = block.blockId;
    if (name.starts_with("minecraft:")) name.remove_prefix(10);

    // CRITICAL: Distinguish Concrete Powder (Shovel) from Concrete (Pickaxe) BEFORE checking "concrete"
    if (endsWith(name, "concrete_powder")) {
        p.primary = PreferredToolKind::Shovel;
        return p;
    }

    // Shears / Sword special cases
    if (name == "cobweb" || name == "web") {
        p.primary = PreferredToolKind::Sword;
        p.secondary = PreferredToolKind::Shears;
        p.shearsForIntactHarvest = true;
        return p;
    }
    if (name == "bamboo" || name == "bamboo_sapling") {
        p.primary = PreferredToolKind::Sword;
        p.secondary = PreferredToolKind::Axe;
        return p;
    }
    if (endsWith(name, "_leaves") || name == "leaves" || name == "leaves2" ||
        name == "azalea_leaves" || name == "flowering_azalea_leaves") {
        p.primary = PreferredToolKind::Hoe; // fast break
        p.secondary = PreferredToolKind::Shears; // intact harvest
        p.shearsForIntactHarvest = true;
        p.silkTouchApplicable = true;
        return p;
    }
    if (endsWith(name, "_wool") || name == "wool" || endsWith(name, "_carpet") || name == "carpet" ||
        name == "vine" || name == "glow_lichen" || name == "fern" || name == "large_fern" ||
        name == "seagrass" || name == "dead_bush" || name == "hanging_roots") {
        p.primary = PreferredToolKind::Shears;
        p.shearsForIntactHarvest = true;
        return p;
    }

    // Shovel blocks (Section 7.2)
    if (name == "dirt" || name == "grass_block" || name == "grass" || name == "coarse_dirt" ||
        name == "rooted_dirt" || name == "podzol" || name == "mycelium" || name == "farmland" ||
        name == "dirt_path" || name == "grass_path" || name == "sand" || name == "red_sand" ||
        name == "gravel" || name == "clay" || name == "mud" || name == "muddy_mangrove_roots" ||
        name == "soul_sand" || name == "soul_soil" || name == "snow" || name == "snow_layer" ||
        name == "snow_block" || name == "powder_snow") {
        p.primary = PreferredToolKind::Shovel;
        return p;
    }

    // Hoe blocks (Section 7.4)
    if (name == "hay_block" || name == "hay_bale" || name == "moss_block" || name == "pale_moss_block" ||
        name == "moss_carpet" || name == "sponge" || name == "wet_sponge" || name == "target" ||
        name == "dried_kelp_block" || name == "nether_wart_block" || name == "warped_wart_block" ||
        name == "shroomlight" || name == "sculk" || name == "sculk_catalyst" ||
        name == "sculk_sensor" || name == "calibrated_sculk_sensor" || name == "sculk_shrieker" ||
        name == "sculk_vein") {
        p.primary = PreferredToolKind::Hoe;
        return p;
    }

    // Axe blocks (Section 7.3)
    if (endsWith(name, "_log") || endsWith(name, "_wood") || endsWith(name, "_planks") ||
        endsWith(name, "_stem") || endsWith(name, "_hyphae") ||
        contains(name, "wooden_") || endsWith(name, "_fence") || endsWith(name, "_fence_gate") ||
        endsWith(name, "_sign") || endsWith(name, "_hanging_sign") ||
        name == "chest" || name == "trapped_chest" || name == "barrel" ||
        name == "crafting_table" || name == "bookshelf" || name == "chiseled_bookshelf" ||
        name == "lectern" || name == "jukebox" || name == "note_block" || name == "noteblock" ||
        name == "pumpkin" || name == "carved_pumpkin" || name == "jack_o_lantern" ||
        name == "melon" || name == "melon_block" || name == "bamboo_block" ||
        name == "stripped_bamboo_block" || name == "bamboo_mosaic" || name == "campfire" ||
        name == "soul_campfire" || name == "composter" || name == "loom" || name == "cartography_table" ||
        name == "fletching_table" || name == "smithing_table" || name == "beehive" || name == "bee_nest" ||
        name == "oak_stairs" || name == "spruce_stairs" || name == "birch_stairs" ||
        name == "jungle_stairs" || name == "acacia_stairs" || name == "dark_oak_stairs" ||
        name == "mangrove_stairs" || name == "cherry_stairs" || name == "bamboo_stairs" ||
        name == "oak_slab" || name == "spruce_slab" || name == "birch_slab" ||
        name == "oak_door" || name == "oak_trapdoor" || name == "planks" || name == "log" || name == "log2") {
        p.primary = PreferredToolKind::Axe;
        return p;
    }

    // Pickaxe blocks (Section 7.1)
    if (name == "stone" || name == "cobblestone" || name == "smooth_stone" ||
        name == "deepslate" || name == "cobbled_deepslate" || name == "granite" ||
        name == "diorite" || name == "andesite" || name == "tuff" || name == "calcite" ||
        name == "sandstone" || name == "red_sandstone" || name == "stone_bricks" ||
        name == "bricks" || name == "netherrack" || name == "basalt" || name == "blackstone" ||
        name == "end_stone" || name == "obsidian" || name == "crying_obsidian" ||
        name == "ancient_debris" || endsWith(name, "_ore") || endsWith(name, "concrete") ||
        endsWith(name, "terracotta") || name == "furnace" || name == "blast_furnace" ||
        name == "smoker" || name == "anvil" || endsWith(name, "_rail") || name == "rail" ||
        contains(name, "copper") || endsWith(name, "_block") || name == "ender_chest" ||
        name == "prismarine" || name == "quartz_block" || name == "dripstone_block" ||
        name == "amethyst_block" || name == "ice" || name == "packed_ice" || name == "blue_ice") {
        p.primary = PreferredToolKind::Pickaxe;
        if (!p.requiresToolForDrops) {
            p.requiresToolForDrops = true;
            if (p.requiredHarvestTier == 0) p.requiredHarvestTier = 1;
        }
        return p;
    }

    // Unknown block: keep current tool safely (Section 8)
    p.primary = PreferredToolKind::None;
    return p;
}

} // namespace smartinv::modules::autotool
