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

bool startsWith(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

bool contains(std::string_view s, std::string_view needle) {
    return s.find(needle) != std::string_view::npos;
}

bool isWoodFamilyName(std::string_view name) {
    return startsWith(name, "oak_") || startsWith(name, "spruce_") || startsWith(name, "birch_") ||
           startsWith(name, "jungle_") || startsWith(name, "acacia_") || startsWith(name, "dark_oak_") ||
           startsWith(name, "mangrove_") || startsWith(name, "cherry_") || startsWith(name, "bamboo_") ||
           startsWith(name, "crimson_") || startsWith(name, "warped_") || startsWith(name, "pale_oak_") ||
           startsWith(name, "wooden_") || startsWith(name, "stripped_");
}

bool isStoneOrMetalFamilyName(std::string_view name) {
    return contains(name, "stone") || contains(name, "brick") || contains(name, "deepslate") ||
           contains(name, "tuff") || contains(name, "copper") || contains(name, "prismarine") ||
           contains(name, "quartz") || contains(name, "purpur") || contains(name, "granite") ||
           contains(name, "diorite") || contains(name, "andesite") || contains(name, "basalt") ||
           contains(name, "obsidian") || contains(name, "terracotta") || contains(name, "concrete") ||
           contains(name, "iron_") || contains(name, "gold_") || contains(name, "diamond_") ||
           contains(name, "emerald_") || contains(name, "netherite_") || contains(name, "lapis_") ||
           contains(name, "redstone_") || contains(name, "coal_") || contains(name, "amethyst") ||
           contains(name, "dripstone") || contains(name, "calcite") || contains(name, "magma") ||
           contains(name, "resin_brick") || contains(name, "mud_brick") || contains(name, "coral_block");
}

} // namespace

void BlockClassifier::clearCache() {
    mCache.clear();
}

BlockToolPreference BlockClassifier::classify(const sdk::BlockContext& block) {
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

    // Priority 2: Comprehensive Minecraft Bedrock 1.26.71.1 classification
    std::string_view name = block.blockId;
    if (name.starts_with("minecraft:")) name.remove_prefix(10);

    // ------------------------------------------------------------------
    // CRITICAL DISAMBIGUATIONS FIRST
    // ------------------------------------------------------------------
    // 1. Concrete Powder (Shovel) MUST be checked before Concrete (Pickaxe)!
    if (name == "concrete_powder" || name == "concretepowder" || endsWith(name, "_concrete_powder")) {
        p.primary = PreferredToolKind::Shovel;
        return p;
    }
    // 2. Moss / Pale Moss Carpet & Leaves -> Hoe (or Shears for leaves) BEFORE wool carpet / wood family!
    if (endsWith(name, "_leaves") || name == "leaves" || name == "leaves2" ||
        name == "azalea_leaves" || name == "azalea_leaves_flowered" || name == "flowering_azalea_leaves") {
        p.primary = PreferredToolKind::Hoe;
        p.secondary = PreferredToolKind::Shears;
        p.shearsForIntactHarvest = true;
        p.silkTouchApplicable = true;
        return p;
    }
    if (name == "moss_carpet" || name == "pale_moss_carpet" || name == "pale_hanging_moss" ||
        name == "moss_block" || name == "pale_moss_block" || name == "leaf_litter") {
        p.primary = PreferredToolKind::Hoe;
        return p;
    }
    // 3. Cobweb & Bamboo (Sword / Shears / Axe)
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
    // 4. Glass / Glass Panes / Sea Lantern / Glowstone -> no speed-up tool (keep hand or Silk Touch if mode)
    if (name == "glass" || endsWith(name, "_glass") || name == "glass_pane" || endsWith(name, "_glass_pane") ||
        name == "tinted_glass" || name == "glowstone" || name == "sea_lantern" || name == "redstone_lamp" ||
        name == "lit_redstone_lamp" || name == "ochre_froglight" || name == "verdant_froglight" ||
        name == "pearlescent_froglight" || name == "beacon") {
        p.primary = PreferredToolKind::None;
        return p;
    }

    // ------------------------------------------------------------------
    // SHEARS (Section 7.5)
    // ------------------------------------------------------------------
    if (name == "wool" || endsWith(name, "_wool") ||
        name == "carpet" || endsWith(name, "_carpet") ||
        name == "vine" || name == "glow_lichen" || name == "hanging_roots" ||
        name == "fern" || name == "large_fern" || name == "tallgrass" ||
        name == "short_grass" || name == "tall_grass" || name == "seagrass" ||
        name == "deadbush" || name == "dead_bush" || name == "nether_sprouts" ||
        name == "twisting_vines" || name == "weeping_vines" || startsWith(name, "cave_vines") ||
        name == "bush" || name == "firefly_bush" || contains(name, "dry_grass")) {
        p.primary = PreferredToolKind::Shears;
        p.shearsForIntactHarvest = true;
        return p;
    }

    // ------------------------------------------------------------------
    // SHOVEL (Section 7.2)
    // ------------------------------------------------------------------
    if (name == "dirt" || name == "grass_block" || name == "grass" || name == "coarse_dirt" ||
        name == "rooted_dirt" || name == "dirt_with_roots" || name == "podzol" ||
        name == "mycelium" || name == "farmland" || name == "dirt_path" || name == "grass_path" ||
        name == "sand" || name == "red_sand" || name == "suspicious_sand" ||
        name == "gravel" || name == "suspicious_gravel" || name == "clay" ||
        name == "mud" || name == "muddy_mangrove_roots" ||
        name == "soul_sand" || name == "soul_soil" ||
        name == "snow" || name == "snow_layer" || name == "top_snow" || name == "snow_block" ||
        name == "powder_snow") {
        p.primary = PreferredToolKind::Shovel;
        return p;
    }

    // ------------------------------------------------------------------
    // HOE (Section 7.4)
    // ------------------------------------------------------------------
    if (name == "hay_block" || name == "hay_bale" || name == "sponge" || name == "wet_sponge" ||
        name == "target" || name == "dried_kelp_block" || name == "nether_wart_block" ||
        name == "warped_wart_block" || name == "shroomlight" ||
        name == "sculk" || name == "sculk_catalyst" || name == "sculk_sensor" ||
        name == "calibrated_sculk_sensor" || name == "sculk_shrieker" || name == "sculk_vein") {
        p.primary = PreferredToolKind::Hoe;
        return p;
    }

    // ------------------------------------------------------------------
    // AXE (Section 7.3 — ALL wood types + wooden furniture & utility blocks)
    // ------------------------------------------------------------------
    if (name == "log" || name == "log2" || name == "wood" || name == "planks" ||
        endsWith(name, "_log") || endsWith(name, "_wood") || endsWith(name, "_planks") ||
        endsWith(name, "_stem") || endsWith(name, "_hyphae") ||
        endsWith(name, "_fence") && !contains(name, "nether_brick") ||
        endsWith(name, "_fence_gate") || name == "fence_gate" || name == "fence" ||
        endsWith(name, "_sign") || endsWith(name, "_hanging_sign") ||
        name == "standing_sign" || name == "wall_sign" ||
        name == "trapdoor" || name == "wooden_door" || name == "wooden_slab" ||
        name == "double_wooden_slab" || name == "wooden_button" || name == "wooden_pressure_plate" ||
        name == "chest" || name == "trapped_chest" || name == "barrel" ||
        name == "crafting_table" || name == "bookshelf" || name == "chiseled_bookshelf" ||
        name == "lectern" || name == "jukebox" || name == "note_block" || name == "noteblock" ||
        name == "pumpkin" || name == "carved_pumpkin" || name == "lit_pumpkin" || name == "jack_o_lantern" ||
        name == "melon" || name == "melon_block" || name == "cocoa" ||
        name == "bamboo_block" || name == "stripped_bamboo_block" || name == "bamboo_mosaic" ||
        name == "bamboo_mosaic_stairs" || name == "bamboo_mosaic_slab" ||
        name == "campfire" || name == "soul_campfire" || name == "composter" ||
        name == "loom" || name == "cartography_table" || name == "fletching_table" ||
        name == "smithing_table" || name == "beehive" || name == "bee_nest" ||
        name == "ladder" || name == "creaking_heart" || name == "mangrove_roots" ||
        name == "daylight_detector" || name == "daylight_detector_inverted" ||
        name == "banner" || name == "standing_banner" || name == "wall_banner" ||
        endsWith(name, "_banner") || name == "red_mushroom_block" || name == "brown_mushroom_block" ||
        name == "mushroom_stem" || name == "chorus_plant" || name == "chorus_flower" ||
        name == "big_dripleaf" || name == "cartography_table" ||
        (isWoodFamilyName(name) && !contains(name, "petrified_oak") &&
         (endsWith(name, "_stairs") || endsWith(name, "_slab") || endsWith(name, "_double_slab") ||
          endsWith(name, "_door") || endsWith(name, "_trapdoor") || endsWith(name, "_button") ||
          endsWith(name, "_pressure_plate") || endsWith(name, "_shelf")))) {
        p.primary = PreferredToolKind::Axe;
        return p;
    }

    // ------------------------------------------------------------------
    // PICKAXE (Section 7.1 — ALL stone, metal, copper, ore, rail, shulker, terracotta, concrete, ice, coral)
    // ------------------------------------------------------------------
    if (name == "stone" || name == "cobblestone" || name == "mossy_cobblestone" ||
        name == "smooth_stone" || name == "deepslate" || name == "cobbled_deepslate" ||
        name == "granite" || name == "diorite" || name == "andesite" ||
        name == "tuff" || name == "calcite" || name == "dripstone_block" || name == "pointed_dripstone" ||
        name == "sandstone" || name == "red_sandstone" || name == "netherrack" ||
        name == "basalt" || name == "smooth_basalt" || name == "polished_basalt" ||
        name == "blackstone" || name == "gilded_blackstone" || name == "end_stone" ||
        name == "end_bricks" || name == "obsidian" || name == "crying_obsidian" ||
        name == "ancient_debris" || name == "packed_mud" || name == "magma" || name == "magma_block" ||
        name == "bone_block" || name == "prismarine" || name == "dark_prismarine" ||
        name == "purpur_block" || name == "purpur_pillar" || name == "quartz_block" ||
        name == "nether_brick" || name == "nether_bricks" || name == "red_nether_brick" ||
        name == "red_nether_bricks" || name == "nether_brick_fence" ||
        name == "furnace" || name == "lit_furnace" || name == "blast_furnace" || name == "lit_blast_furnace" ||
        name == "smoker" || name == "lit_smoker" || name == "crafter" ||
        name == "anvil" || name == "chipped_anvil" || name == "damaged_anvil" ||
        name == "stonecutter" || name == "stonecutter_block" || name == "grindstone" ||
        name == "enchanting_table" || name == "ender_chest" || name == "brewing_stand" ||
        name == "cauldron" || name == "lava_cauldron" || name == "hopper" ||
        name == "dispenser" || name == "dropper" || name == "observer" ||
        name == "piston" || name == "sticky_piston" || name == "piston_arm_collision" ||
        name == "spawner" || name == "mob_spawner" || name == "trial_spawner" || name == "vault" ||
        name == "bell" || name == "lantern" || name == "soul_lantern" || name == "chain" ||
        name == "iron_bars" || name == "iron_door" || name == "iron_trapdoor" ||
        name == "lightning_rod" || name == "lodestone" || name == "conduit" ||
        name == "respawn_anchor" || name == "heavy_core" || name == "dried_ghast" ||
        name == "rail" || name == "golden_rail" || name == "detector_rail" || name == "activator_rail" ||
        endsWith(name, "_rail") || endsWith(name, "_ore") ||
        name == "concrete" || endsWith(name, "_concrete") ||
        name == "terracotta" || endsWith(name, "_terracotta") ||
        name == "hardened_clay" || name == "stained_hardened_clay" ||
        name == "shulker_box" || name == "undyed_shulker_box" || endsWith(name, "_shulker_box") ||
        name == "ice" || name == "packed_ice" || name == "blue_ice" || name == "frosted_ice" ||
        name == "petrified_oak_slab" || name == "monster_egg" || startsWith(name, "infested_") ||
        name == "heavy_weighted_pressure_plate" || name == "light_weighted_pressure_plate" ||
        isStoneOrMetalFamilyName(name) ||
        endsWith(name, "_wall") || endsWith(name, "_bricks") || endsWith(name, "_tiles") ||
        endsWith(name, "_pillar") || endsWith(name, "_block")) {
        p.primary = PreferredToolKind::Pickaxe;
        if (!p.requiresToolForDrops &&
            name != "ice" && name != "packed_ice" && name != "blue_ice" &&
            !contains(name, "shulker_box") && name != "packed_mud" && name != "piston" &&
            name != "sticky_piston" && name != "rail" && !endsWith(name, "_rail")) {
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
