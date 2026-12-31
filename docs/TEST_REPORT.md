# Smart Inventory — Test Report

## Summary by Category

| Category | Status | Notes |
| --- | --- | --- |
| Unit Tests (Host C++20) | **PASS** | 5 suites (`SharedInventoryEngineTest`, `SmartAutoToolTest`, `AutoRefillTest`, `InventoryShulkerTest`, `ConfigAndLocalizationTest`) executed via CTest on local & GitHub Actions. |
| Integration Tests (Mock Authoritative Backend) | **PASS** | Verified multi-step container relocation, Mainhand-before-Offhand fresh snapshot, server rejection rollback safety, and Tool Save suppression lifecycle. |
| Native ARM64 Build Test (`libSmartInventory.so` + `.levipack`) | **PASS** (CI) | Compiled with Android NDK `28.2.13676358`, verified ELF `AArch64` and `libpreloader.so` dynamic link, verified zip archive & JSON manifests. |
| Runtime Tests in Minecraft 1.26.71.1 (Android) | **NOT TESTED** | Requires physical Android device running LeviLauncher + Minecraft Bedrock 1.26.71.1. |
| Multiplayer / Realms / Dedicated Server Tests | **NOT TESTED** | Requires live server testing after runtime verification. |
| Inventory Shulker Capability B (Direct Read/Write) | **UNSUPPORTED** | Not supported by vanilla Minecraft Bedrock 1.26.71.1 protocol; safely disabled with Read-Only fallback. |

## Verified 1.26.71.1 ARM64 Symbols & Capabilities (v1.0.1)

| Capability | Symbol Verification | Implementation | Runtime Test (Device) |
| --- | --- | --- | --- |
| Read Inventory + Selected Hotbar (`mSelected +0x10`) | **VERIFIED** | Complete | NOT TESTED |
| Hotbar Selection + Client-Server Sync (`PlayerInventory::selectSlot` `0x0fb024c4`) | **VERIFIED** | Complete | NOT TESTED |
| Read Block & Hardness (`BlockSource::getBlock`, `Block::mLegacyBlock +0x68`, `HashedString::getStringView`) | **VERIFIED** | Complete | NOT TESTED |
| Smart Auto Tool (`startDestroyBlock`, `continueDestroyBlock`, `stopDestroyBlock`) | **VERIFIED** | Complete | NOT TESTED |
| Optional Auto Weapon (`GameMode::attack`) | **VERIFIED** | Complete | NOT TESTED |
| Auto Refill Consumption Evidence (`useItem`, `useItemOn`, `attack`) | **VERIFIED** | Complete | NOT TESTED |
| Auto Refill Outside-Container Slot Swap (`9–35 <-> Hotbar/Offhand`) | **NOT VERIFIED** | Guarded (`false`) | UNSUPPORTED |
| Inventory Shulker Capability A (Read-Only NBT Preview & Search) | **VERIFIED** | Complete | NOT TESTED |
| Inventory Shulker Capability B (Direct Read/Write) | **UNSUPPORTED** | Refused safely | UNSUPPORTED |

## Known Limitations & Issues
1. **Shulker Direct Write (Capability B)**: Unsupported in vanilla Bedrock 1.26.71.1. A dedicated server-side plugin/protocol extension would be required to safely mutate unplaced Shulker boxes.
2. **Outside-Container Gameplay Slot Swap (Auto Refill execution)**: While Auto Refill's 5-tier logic, triggers, guards, and consumption hooks are complete, outside-container `ItemStackRequest` / `InventoryTransaction` packet dispatch is still guarded (`canExecuteGameplaySlotTransaction = false`) until verified statically to preserve Zero Item Loss / Zero Duplication.
