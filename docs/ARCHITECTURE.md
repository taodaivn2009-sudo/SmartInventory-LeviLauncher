# Smart Inventory — Architecture

## Overview

Smart Inventory is a modular C++20 native client-side mod for **LeviLauncher Android** targeting **Minecraft Bedrock Edition 1.26.71.1 (ARM64-v8a)**.

All three user-facing modules (**Smart Auto Tool**, **Smart Auto Refill**, and **Inventory Shulker**) share a single **Shared Inventory Engine** (`src/inventory/`) and a version-isolated **SDK Adapter Layer** (`src/sdk/`).

```
┌─────────────────────────────────────────────────────────────┐
│                    LeviLauncher Mod Menu & HUD              │
│         ModMenuIntegration.cpp   |   HudOverlay.cpp         │
└──────────────────────────┬──────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                     Core & Lifecycle                        │
│        ModMain.cpp -> Lifecycle.cpp -> ModuleManager.cpp    │
└───┬──────────────────────┬──────────────────────┬───────────┘
    │                      │                      │
┌───▼──────────┐   ┌───────▼──────────┐   ┌───────▼──────────┐
│SmartAutoTool │   │ SmartAutoRefill  │   │ InventoryShulker │
│(Block/Tool)  │   │ (5-Tier IPN)     │   │ (RO Preview/Find)│
└───┬──────────┘   └───────┬──────────┘   └───────┬──────────┘
    └──────────────────────┼──────────────────────┘
                           ▼
┌─────────────────────────────────────────────────────────────┐
│                   Shared Inventory Engine                   │
│  InventorySnapshot · ItemClassifier · ItemFingerprint       │
│  SlotLockManager · TransactionManager · AtomicSlotExecutor  │
└──────────────────────────┬──────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                  Versioned SDK Adapter                      │
│ VersionAdapter (1.26.71.1) · InventoryAdapter · NativeHooks │
└─────────────────────────────────────────────────────────────┘
```

## Zero Item Loss / Zero Duplication Design

1. **No Raw Client Memory Writes**: The mod never writes directly to `ItemStack` memory or fabricates fake client-side results.
2. **Transaction State Machine**: Every inventory mutation passes through `IDLE -> PREPARING -> VALIDATING -> EXECUTING -> WAITING_CONFIRMATION -> VERIFYING -> COMPLETED | FAILED | CANCELLED`.
3. **Conflict Priority Hierarchy**:
   `ManualPlayer (6) > ActiveTransaction (5) > ToolSave (4) > SmartAutoTool (3) > AutoRefill (2) > ShulkerAutoSearch (1)`.
4. **Internal Origin Tagging**: Every slot touched by the mod is recorded in `TransactionManager` so self-initiated changes never re-trigger Auto Refill or Auto Tool loops.
5. **Strict Build-ID & Prologue Verification**: `VersionAdapter` verifies the exact GNU Build-ID (`fe42af0577971740c92ff18cd32978ef4287d824`) and 64-bit function prologues before hooking.
