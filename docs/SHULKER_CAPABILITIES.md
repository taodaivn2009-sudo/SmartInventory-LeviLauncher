# Inventory Shulker — Access Capabilities

## Capability Model (Section 28)

| Capability | Status on Vanilla MC Bedrock 1.26.71.1 | Behavior |
| --- | --- | --- |
| **Capability A — Read Only** | **SUPPORTED** | Reads synced `CompoundTag::Items` NBT from Shulker `ItemStack`. Supports 27-slot Preview, Shulker Search (with revision-invalidated cache), and Auto Tool Shulker location notifications. |
| **Capability B — Read and Write** | **UNSUPPORTED** | Vanilla Bedrock 1.26.71.1 does not expose a client-accepted `ItemStackRequest` / `InventoryTransaction` to mutate an unplaced Shulker Box in inventory. All write operations are strictly refused without modifying client memory. |

## Safety Guarantees
- Never places or breaks Shulker boxes automatically.
- Distinguishes `NoData` (unsynced NBT) from `Empty` (valid NBT with 0 items).
- Rejects nesting a Shulker box inside another Shulker box.
- Refuses any write transfer if the Shulker moved, was removed, or its content hash changed.
- Never interferes with Auto Refill's strict Tier 2 Main Inventory (`9–35`) search scope.
