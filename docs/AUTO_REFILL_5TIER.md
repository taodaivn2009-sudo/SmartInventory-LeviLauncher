# Smart Auto Refill — 5-Tier IPN-Style Ruleset

## Strict Scope
- **Monitored hands ONLY**: Active Mainhand slot (0–8) and Offhand (`-1`).
- **Never monitors**: Inactive hotbar slots, worn armor slots, or other inventory slots.
- **Search scope ONLY**: Main Inventory logical slots `9–35` (27 slots). Never takes from hotbar `0–8`, opposite hand, armor, Shulkers, or external containers.

## Default Configuration (Section 16)
```json
{
  "autoRefillEnabled": true,
  "refillConsumableContainers": true,
  "refillEmptyBuckets": false,
  "toolSaveEnabled": true,
  "toolSaveMinDurability": 10,
  "toolSaveMinPercent": 0.05,
  "preferSmallestStack": true,
  "refillCooldownTicks": 3
}
```

## The 5 Tiers
1. **Tier 1 (Triggers & Mandatory Guards)**:
   - Evaluates Mainhand first; if Mainhand mutates inventory, fetches a fresh authoritative snapshot before evaluating Offhand.
   - Triggers: Depletion to Empty, Container Transformation (Consumable Containers + Buckets gated by config), Equipment Break, Tool Save Threshold (only for enchanted tools or `maxDurability >= 200`).
   - Event-Backed Consumption Guard: requires a valid consumption flag (2–3 tick TTL) for Depletion/Transformation/Break so manual drops or server resyncs never trigger refill.
2. **Tier 2 (Search Scope & Empty-Container Relocation)**:
   - Main Inventory `9–35` only.
   - Empty-container relocation order: Priority 1 Merge existing stack -> Priority 2 Move to empty slot -> Priority 3 Direct atomic swap. Never drops or deletes bottles, bowls, or buckets.
3. **Tier 3 (Category-Specific Matching Hierarchy)**:
   - Evaluates Level 1 across entire Main Inventory before considering Level 2.
   - Strict Silk Touch / Fortune isolation for Tools.
   - Exact-only for Building Blocks, Redstone, Buckets, and Utility items.
   - Food Level 2 excludes Rotten Flesh, Spider Eye, Pufferfish, Poisonous Potato, Golden Apple, Enchanted Golden Apple, and Golden Carrot.
   - Potions preserve form (Regular/Splash/Lingering/TippedArrow) and primary effect.
4. **Tier 4 (Candidate Selection & Anti-Ping-Pong)**:
   - Stackables: `preferSmallestStack`, tie-break highest slot index (`35 -> 9`).
   - Durable Equipment: Anti-Ping-Pong rejects endangered candidates; strict lexicographic ranking: `MaterialTier desc > TotalEnchantLevel desc > RemainingDurabilityPercent desc > SlotIndex desc`.
5. **Tier 5 (Tool Save Fallback)**:
   - If Trigger 4 fired and no valid replacement exists: move tool to highest empty slot in `9–35` (leaving hand empty without re-triggering Auto Refill).
   - If Main Inventory is full: NEVER drop tool; warn once and suppress repeat warnings by `(ItemFingerprint, slotIndex, damage)` until slot change, repair, move, replacement, or session end.
