# Smart Auto Tool Rules

## Classification Priority (Data-Driven)
1. Runtime block properties (unbreakable, protected, out-of-reach, instant break)
2. Native destroy speed override (when provided by runtime)
3. Harvestability & required tier check (e.g., Diamond Ore requires Iron+; Obsidian requires Diamond+)
4. Item tags (`minecraft:is_pickaxe`, `minecraft:diamond_tier`, etc.)
5. Block tags (`minecraft:is_pickaxe_item_destructible`, etc.)
6. Components & block state
7. Fallback classification (Pickaxe, Shovel, Axe, Hoe, Shears, Sword, No-Tool)

## Key Safety Rules
- **Harvestability First**: Never selects a faster tool (e.g., Golden Pickaxe) if it cannot harvest the target block (e.g., Diamond Ore).
- **Concrete Powder vs Concrete**: Concrete Powder routes to Shovel; Concrete routes to Pickaxe.
- **Tool Save Respect**: Tools below the configured Tool Save durability threshold are excluded from selection.
- **Protect Sword**: Prevents wasting sword durability on non-sword blocks.
- **Switch Back**: Remembers the initial hotbar slot once per continuous mining session and restores it after `switchBackDelayMs` (default 200ms). Immediately cancels and respects manual hotbar changes.
- **Search Scope**: Hotbar Only (default), Hotbar + Main Inventory, or Hotbar + Main Inventory + Shulker (Read-Only notification when Capability B is unavailable).
