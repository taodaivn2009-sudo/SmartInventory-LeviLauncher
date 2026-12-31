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

## Known Limitations & Issues
1. **Shulker Direct Write (Capability B)**: Unsupported in vanilla Bedrock 1.26.71.1. A dedicated server-side plugin/protocol extension would be required to safely mutate unplaced Shulker boxes.
2. **Gameplay-time Native Mutation Entry Points**: `PlayerInventory::selectSlot` and outside-container `InventoryTransactionManager` slot-swap RVAs are not statically verified in this repository because proprietary `libminecraftpe.so` binaries are not distributed here. They are guarded behind `VersionAdapter::evaluateCapabilities()` and disabled cleanly rather than guessed or faked.
