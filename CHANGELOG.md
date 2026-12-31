# Changelog

All notable changes to **Smart Inventory** are documented in this file.

## [1.0.0] - 2026-12-31 (Pre-Release)

### Added
- **Shared Inventory Engine**: `InventorySnapshot`, `ItemClassifier`, `ItemFingerprint`, `SlotLockManager`, `TransactionManager` (9-state machine), and `AtomicSlotExecutor` enforcing Zero Item Loss / Zero Duplication.
- **Smart Auto Tool**: Data-driven block classification, harvestability enforcement, Efficiency/Haste/Fatigue/Aqua Affinity speed estimation, 5 selection modes, 3 activation modes, Switch Back with manual override, and optional Auto Weapon.
- **Smart Auto Refill (IPN 5-Tier Ruleset)**: Complete 5-tier implementation with exact Section 16 configuration defaults (`refillEmptyBuckets: false`), strict Mainhand/Offhand + Main Inventory `9–35` scope, Event-Backed Consumption Guard, Empty-Container Relocation, Silk Touch/Fortune isolation, Anti-Ping-Pong filter, and Tool Save Tier 5 fallback with fingerprint-based suppression.
- **Inventory Shulker**: Data-driven Shulker recognition, 27-slot Read-Only Preview (`Capability A`), revision-invalidated `ShulkerCache`, `ShulkerSearch`, and Auto Tool integration.
- **LeviLauncher Integration**: `VersionAdapter` for Minecraft Bedrock `1.26.71.1` ARM64-v8a with strict GNU Build-ID and prologue verification, Preloader Mod Menu integration, HUD overlay, and EN/VI localization.
- **Testing & CI/CD**: 5 C++20 unit/integration test suites, ARM64 NDK GitHub Actions build & release workflows, and standalone `.levipack` packaging script.
