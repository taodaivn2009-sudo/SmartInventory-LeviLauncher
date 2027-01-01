# Changelog

All notable changes to **Smart Inventory** are documented in this file.

## [1.3.4] - 2027-01-01 (Pre-Release)

### Fixed & Changed
- **Stop Tool Jumping / Flickering During Combat & Mining**:
  - Added a 750 ms (15-tick) **combat guard** (`mLastAttackTick`) so attacking mobs never accidentally triggers Auto Tool to switch to a Pickaxe/Shovel/Axe when tapping near blocks behind the mob.
  - Enforced a minimum anti-flicker cooldown (`>= 3 ticks` / `switchingCooldownMs`) between consecutive Auto Tool switches so continuous mining never bounces back and forth between items.
- **Mining-Only Activation (`OnBreak`)**: Disabled `OnTarget` (look-at-block switching) in `ModConfig::sanitize()` and schema v3 migration so tools are only selected when actually mining.
- **Disable Switch Back by Default (Schema v3 Migration)**: Defaulted `autoTool.switchBack = false` and migrated existing configs so once you switch to a tool (e.g., Pickaxe), your hand stays on that tool instead of jumping back to the previous/empty slot.

## [1.3.3] - 2027-01-01 (Pre-Release)

### Fixed
- **Instant Client Visual Sync After Shulker & Auto Refill Mutations (`MinecraftAdapter::syncSlotsFromServerToLocal`)**: In `v1.3.2` runtime video testing, Shulker Auto Refill already extracted `Dirt x2` and `Dirt x25` accurately on `ServerPlayer` (zero loss, zero duplication, `preferSmallestStack` working), but `LocalPlayer`'s hotbar stayed visually empty until the player switched slots and triggered a server inventory flush. `ModuleManager::onPlayerTick` now immediately mirrors the authoritative `ServerPlayer` slots (`destSlot`, `shulkerSlot`, `backupMainSlot`, `offhand`) to `LocalPlayer` on the very next client tick (<= 50 ms) for instant visual refill.
- Gated Shulker diagnostic HUD toasts behind `debugLogging` to keep normal gameplay HUD clean.

## [1.3.2] - 2027-01-01 (Pre-Release)

### Fixed & Diagnostics
- **Rapid Block Placement Depletion (`TriggerDetector.cpp`)**: Relaxed `DepletionToEmpty` count check from `prev.count <= 1` to `prev.count <= 4` (still strictly guarded by valid consumption flag so manual drops remain blocked) so placing multiple blocks within 1 server tick still triggers Auto Refill.
- **Exact Shulker Extraction Diagnostics (`MinecraftAdapter.cpp` & `ModuleManager.cpp`)**: Added granular error reporting (`E_FROMTAG_EMPTY`, `E_ID:...`, `E_DEST_READ`, etc.) and HUD diagnostic toast when Shulker Auto Refill encounters an extraction/match failure so any remaining runtime mismatch is immediately visible on-screen.

## [1.3.1] - 2027-01-01 (Pre-Release)

### Fixed
- **Pre-Consumption Capture in `GameMode::useItem` & `GameMode::useItemOn` (`NativeHooks.cpp`)**: Previously recorded the consumption flag *after* calling the original function, so placing the last block (`1 → 0`), pouring a bucket (`water_bucket → bucket`), or throwing the last projectile saw an already-empty or transformed hand and dropped the flag. Now captures the exact pre-use `itemId` and slot *before* calling the original function.
- **Client→Server Tick Latency for `PlaceBlock` (`ConsumptionEventTracker.cpp`)**: Extended `PlaceBlock` consumption flag TTL from 3 ticks to 8 ticks so client→server packet jitter never expires the flag before `ServerPlayer::normalTick` runs Auto Refill (including Shulker fallback).
- **Flattened Block ID Reading in Shulker NBT (`InventoryAdapter.cpp`)**: `readShulkerContents` now prefers `Block.name` when present inside a Shulker item's `CompoundTag` so legacy-saved blocks inside Shulker boxes match 1.26.71.1 flattened runtime IDs cleanly.

## [1.3.0] - 2027-01-01 (Pre-Release)

### Added
- **Smart Auto Refill Shulker Fallback (Singleplayer & LAN Host)**:
  - Keeps **Main Inventory (`9–35`)** as Priority 1 (full 5-Tier IPN ruleset).
  - When Main Inventory (`9–35`) has **zero** remaining replacements for a depleted block, food, potion, projectile, firework, tool, weapon, or shield (Mainhand or Offhand), Smart Auto Refill now falls back to scanning all **Shulker Boxes** in the player's inventory using the exact same `ItemMatcher` (Level 1 → Level 2, Silk Touch / Fortune isolation, food/potion/bucket safety) and `CandidateSelector` (`preferSmallestStack`, Anti-Ping-Pong) rules.
  - Extended `MinecraftAdapter::extractItemFromShulkerToSlot` to support both **Hotbar (`0–8`)** and **Offhand** (with Bedrock Offhand allowlist check and Zero Item Loss backup when replacing a container/endangered tool).
  - Automatically stays disabled on remote multiplayer servers where no local `ServerPlayer` exists.
- **Runtime Verification**: User confirmed `v1.2.1` direct tool extraction from Shulker Boxes works in-game on MC 1.26.71.1 ARM64.

## [1.2.1] - 2027-01-01 (Pre-Release)

### Fixed
- **LeviLauncher `SliderInt` Float Parsing Bug (`ModMenuIntegration.cpp`)**: `parseInt` previously rejected decimal strings like `"2.000000"` emitted by `ConfigType::SliderInt` and silently reverted `searchScope` to `0` (`HotbarOnly`). `parseInt` now falls back to `std::strtod` + `std::lround`.
- **Stuck `guiOpen` / `mActiveScreen` After Closing Inventory (`MinecraftAdapter.cpp` & `NativeHooks.cpp`)**: Added a 2-tick freshness window (`mLastTick <= mLastScreenTick + 2`) for `ContainerScreenController::tick` and cleared `mActiveScreen` in `detourStartDestroy` / `detourContinueDestroy` so Auto Tool, Auto Refill, and Shulker Preview can never get stuck thinking a GUI is still open after closing Inventory.
- **Auto Tool Default Scope & Config Schema v2 Migration**: Defaulted `autoTool.searchScope` to `2` (`Hotbar + Main Inventory + Shulker`) and automatically migrated v1 configs with `searchScope = 0` to `2` so Main Inventory and Shulker tool extraction work immediately out of the box in Singleplayer / LAN Host.

## [1.2.0] - 2027-01-01 (Pre-Release)

### Added
- **Direct Shulker Tool Extraction (Singleplayer & LAN Host)**:
  - Verified **`ItemStack::fromTag(CompoundTag const&)`** at RVA `0x1000c358` (prologue `0xa90b7bfdd103c3ff`, post-prologue `0xaa0803f3d53bd055`) from `libminecraftpe.so` 1.26.71.1 ARM64.
  - When Smart Auto Tool `Search Scope = 2` (`Hotbar + Main + Shulker`) and no suitable tool is found in Hotbar or Main Inventory, Smart Inventory now extracts the optimal tool directly from any Shulker Box in the player's inventory (preserving all enchantments, durability, and custom names) on the authoritative `ServerPlayer` thread, moves any existing hotbar item safely to an empty Main Inventory slot first (Zero Item Loss / Zero Duplication), removes the extracted entry from the Shulker's `Items` `ListTag`, syncs via `setContainerChanged`, and selects the hotbar slot on `LocalPlayer` with Switch Back intact.
  - On remote multiplayer servers (where no local `ServerPlayer` exists), Inventory Shulker automatically stays in **Read Only** mode (preview + search notification only), while Smart Auto Tool (hotbar) continues working normally.

## [1.1.1] - 2027-01-01 (Pre-Release)

### Fixed
- **Smart Auto Tool Hotbar Switch Verification in Singleplayer**: `MinecraftAdapter::readAuthoritativeSnapshot` now always reads `selectedHotbarSlot` from `LocalPlayer` (while reading slot contents from `ServerPlayer` when available), preventing `TransactionManager::verifyResult` from rejecting `SelectHotbarSlot` due to 1-tick client→server `MobEquipmentPacket` latency.
- **Server-Thread Safe Auto Tool Main-Inventory Pull**: Added `std::recursive_mutex` to `TransactionManager` and deferred Auto Tool's `Hotbar + Main Inventory` slot moves/swaps to `ServerPlayer::normalTick` (server thread), followed by immediate `LocalPlayer` hotbar selection on `onPlayerTick` with Switch Back tracking intact.
- **Live Read-Only Shulker Preview HUD & Shulker Search Wiring**: Wired `MinecraftAdapter::readShulkerContentsAtSlot` + `InventoryShulker::previewShulker` into `ModuleManager::onPlayerTick` (displays 27-slot Read-Only Shulker summary HUD with up to 9 item lines + enchant counts when holding a Shulker box in Mainhand) and wired `ShulkerContentProvider` into `SmartAutoTool::onStartBreakBlock` for `Hotbar + Main + Shulker` search notifications.
- **Runtime Verification**: Smart Auto Refill confirmed working in-game on MC 1.26.71.1 Singleplayer (7 Cobblestone depleted → refilled with 11 Cobblestone from Main Inventory, zero loss / zero duplication).

## [1.1.0] - 2027-01-01 (Pre-Release)

### Added
- **Smart Auto Refill Live Execution (Singleplayer & LAN Host)**:
  - Verified `Player::normalTick` (`0x0fc275d8`), `Actor::isClientSide` (`0x0f590280`), `ItemStack` copy ctor (`0x1000aae4`), `ItemStack::setCount` (`0x1000e690`), `ItemStack::~ItemStack` (`0x100185d4`), `ItemStack::EMPTY_ITEM` (`+0x1431b398`), `Inventory::setItem` (vtable `+0x68`), `Inventory::setContainerChanged` (vtable `+0x118`), and `Player::setOffhandSlot` (vtable `+0x278`).
  - Executes Auto Refill 5-Tier `MoveToEmpty`, `SwapSlots`, and `MergeStack` atomically on the authoritative `ServerPlayer` (matched by host `Player::mName` at `+0xB40`) so changes sync automatically to `LocalPlayer` and persist cleanly to world save with Zero Item Loss / Zero Duplication.
  - Also enables Smart Auto Tool's `Hotbar + Main Inventory` search scope on Singleplayer / LAN Host.
  - Extended `ItemUse` consumption flag TTL to 45 ticks so eating food and drinking potions/honey bottles trigger Auto Refill reliably while keeping 3-tick TTL for instant actions and blocking manual drops.
  - Automatically stays safely guarded on remote multiplayer servers where no local `ServerPlayer` exists.

## [1.0.6] - 2026-12-31 (Pre-Release)

### Fixed (Full Native Hook ABI Audit)
- **Crash on Attacking Mobs (`GameMode::attack`)**: Moved hook target from the 12-byte tail-call wrapper `0x0f9c279c` (whose 16-byte ARM64 trampoline overwrote the prologue of `GameMode::_attack`) to **`GameMode::_attack` (`0x0f9c27a8`)** with the exact 4-argument ABI `bool (void*, void*, bool, void*)`.
- **`GameMode::useItem` (`0x0f9c5bac`) ABI**: Fixed missing 3rd argument (`w2`) in `detourUseItem`.
- **`GameMode::useItemOn` (`0x0f9c4d1c`) ABI**: Fixed missing 7th & 8th arguments (`x6`, `w7`) and preserved full `uint32_t` `InteractionResult` return value in `w0`.
- **Null-Player & Performance Guard**: Added `LocalPlayer*` capture from `GameMode + 0x08` in `detourContinueDestroy` and early-out config guard in `ModuleManager::onUseItem`.

## [1.0.5] - 2026-12-31 (Pre-Release)

### Improved
- **Full Minecraft Bedrock 1.26.71.1 Block Classification**: Expanded `BlockClassifier` and `BlockAdapter` to cover all Bedrock block families & legacy/flattened IDs including all stone/brick/deepslate/tuff/copper/mud_brick/resin_brick stairs, slabs & walls; all wood families (`oak` through `pale_oak`, `bamboo`, `cherry`, `mangrove`, `crimson`, `warped`) doors, trapdoors, stairs, slabs, buttons & pressure plates; `lit_furnace`/`lit_blast_furnace`/`lit_smoker`/`lit_redstone_ore`/`lit_deepslate_redstone_ore`; `iron_bars`, `lantern`, `chain`, `hopper`, `crafter`, `spawner`, `shulker_box`, `top_snow`, `suspicious_sand`/`suspicious_gravel`, `dirt_with_roots`, `creaking_heart`, `pale_moss_*`, `pale_oak_leaves`, and full harvest-tier rules.
- Added `ComprehensiveBedrockBlockCoverage` unit test verifying 30+ Bedrock block variants.

## [1.0.4] - 2026-12-31 (Pre-Release)

### Changed
- **Smart Auto Tool Switch Back Delay**: Increased default `switchBackDelayMs` from `200 ms` to **`5000 ms` (5 seconds)** of idle time after stopping block breaking, and expanded the Mod Menu slider range to `0–10000 ms`.
- **Runtime Verification Note**: Smart Auto Tool hotbar switching confirmed working in-game on Minecraft Bedrock 1.26.71.1 ARM64 alongside BedrockTools.

## [1.0.3] - 2026-12-31 (Pre-Release)

### Fixed
- **Multi-Mod Hook Chaining Compatibility (e.g. alongside BedrockTools)**: `VersionAdapter::verifyRva` previously checked only the first 8 bytes at `+0x00`, which are overwritten by a 16-byte ARM64 trampoline whenever another Preloader mod hooks `LocalPlayer::normalTick` or `GameMode::startDestroyBlock` first — causing SmartInventory to skip installing those hooks. `verifyRva` now verifies either `+0x00` OR the unaffected post-trampoline 8-byte word at `+0x18` (after GNU Build-ID verification), allowing safe hook chaining alongside BedrockTools and other LeviLauncher mods.

## [1.0.2] - 2026-12-31 (Pre-Release)

### Fixed
- **Smart Auto Tool Block Name Resolution**: Fixed `HashedString::getStringView` RVA from `0x1364db14` (`c_str()`, returning only `x0`) to verified **`0x1364d410`** (`getStringView()`, returning `{x0=data, x1=size}` as called by `ItemStackBase::getRawNameId` at `0x10010474`). Previously `rawName.size()` read garbage in `x1` and caused `readBlockContextFromGameMode` to return `false` on every block break.

## [1.0.1] - 2026-12-31 (Pre-Release)

### Fixed & Verified (MC 1.26.71.1 ARM64 `libminecraftpe.so`, Build-ID `fe42af0577971740c92ff18cd32978ef4287d824`)
- **Smart Auto Tool Active Switching**:
  - Verified `PlayerInventory::selectSlot(int, ContainerID)` at RVA `0x0fb024c4` (prologue `0xa90167fca9bb7bfd`), which updates `mSelected` (`+0x10`) and dispatches `MobEquipmentPacket` for client-server synchronization.
  - Verified `PlayerInventory::mSelected` (`+0x10`) and wired live hotbar slot reading in `InventoryAdapter::readPlayerInventory`.
  - Verified `GameMode::mPlayer` (`+0x08`), `Actor::getDimensionBlockSource` (`0x0f585cfc`), `BlockSource::getBlock` (`0x0fcc5b6c`), `Block::mLegacyBlock` (`+0x68`), `BlockLegacy::mNameInfo.mFullName` (`+0xd0`), `HashedString::getStringView` (`0x1364db14`), `Block::isAir` (`0x103a490c`), and `Block::getDestroySpeed` (`0x103a5134`).
  - Connected `GameMode::startDestroyBlock` (`0x0f9c2b40`), `GameMode::continueDestroyBlock` (`0x0f9c3464`), and `GameMode::stopDestroyBlock` (`0x0f9c3d58`) so tool switching executes **before** block destruction begins and Switch Back uses the real tick counter.
  - Connected `GameMode::useItem` (`0x0f9c5bac`), `GameMode::useItemOn` (`0x0f9c4d1c`), and `GameMode::attack` (`0x0f9c279c`) for Auto Weapon and Auto Refill consumption evidence.
  - Added manual hotbar slot change detection in `ModuleManager::onPlayerTick` so Switch Back immediately yields to player input.
  - Enabled `canSelectHotbarSlot` and `canReadBlock` in `VersionAdapter` upon exact Build-ID + prologue verification; kept unverified outside-container gameplay slot swaps and Shulker Capability B safely guarded.

## [1.0.0] - 2026-12-31 (Pre-Release)

### Added
- **Shared Inventory Engine**: `InventorySnapshot`, `ItemClassifier`, `ItemFingerprint`, `SlotLockManager`, `TransactionManager` (9-state machine), and `AtomicSlotExecutor` enforcing Zero Item Loss / Zero Duplication.
- **Smart Auto Tool**: Data-driven block classification, harvestability enforcement, Efficiency/Haste/Fatigue/Aqua Affinity speed estimation, 5 selection modes, 3 activation modes, Switch Back with manual override, and optional Auto Weapon.
- **Smart Auto Refill (IPN 5-Tier Ruleset)**: Complete 5-tier implementation with exact Section 16 configuration defaults (`refillEmptyBuckets: false`), strict Mainhand/Offhand + Main Inventory `9–35` scope, Event-Backed Consumption Guard, Empty-Container Relocation, Silk Touch/Fortune isolation, Anti-Ping-Pong filter, and Tool Save Tier 5 fallback with fingerprint-based suppression.
- **Inventory Shulker**: Data-driven Shulker recognition, 27-slot Read-Only Preview (`Capability A`), revision-invalidated `ShulkerCache`, `ShulkerSearch`, and Auto Tool integration.
- **LeviLauncher Integration**: `VersionAdapter` for Minecraft Bedrock `1.26.71.1` ARM64-v8a with strict GNU Build-ID and prologue verification, Preloader Mod Menu integration, HUD overlay, and EN/VI localization.
- **Testing & CI/CD**: 5 C++20 unit/integration test suites, ARM64 NDK GitHub Actions build & release workflows, and standalone `.levipack` packaging script.
