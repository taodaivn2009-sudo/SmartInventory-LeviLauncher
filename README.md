# Smart Inventory for LeviLauncher Android

**Smart Inventory** is a native C++20 client-side mod for **Minecraft Bedrock Edition 1.26.71.1 (ARM64-v8a)** running on **LeviLauncher Android** via the **Preloader SDK**.

## Modules
1. **Smart Auto Tool** — Data-driven tool selection with harvestability checks, enchantment modes (Smart, Fastest, Fortune, Silk Touch, Preserve Tools), Switch Back, and optional Auto Weapon.
2. **Smart Auto Refill (IPN 5-Tier Ruleset)** — Strict Mainhand & Offhand refill from Main Inventory (`9–35`), event-backed consumption guard, empty-container relocation (Merge → Empty → Atomic Swap), Silk Touch / Fortune isolation, Anti-Ping-Pong filter, and Tool Save fallback.
3. **Inventory Shulker** — Data-driven Shulker recognition, 27-slot Read-Only Preview, revision-cached Shulker Search, and Auto Tool Shulker notifications.

Each module can be toggled independently in LeviLauncher's Mod Menu.

## Installation (LeviLauncher Android)
1. Download `SmartInventory.levipack` from the [GitHub Releases](https://github.com/taodaivn2009-sudo/SmartInventory-LeviLauncher/releases) page.
2. Verify the SHA256 checksum against `SmartInventory.levipack.sha256`.
3. Open **LeviLauncher Android** → **Mods** → **Import** → select `SmartInventory.levipack`.
4. Ensure you are running **Minecraft Bedrock 1.26.71.1 (ARM64-v8a)**.
5. Launch the game and configure Smart Inventory in the in-game **Mod Menu**.

## Building from Source

### Host Unit & Integration Tests
```bash
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Release -DSMARTINV_BUILD_TESTS=ON
cmake --build build-host --parallel
ctest --test-dir build-host --output-on-failure
```

### Android ARM64-v8a Native Build & LeviPack
Requires Android NDK `28.2.13676358`, CMake 3.22+, and Ninja:
```bash
cmake -S . -B build-android -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_HOME/ndk/28.2.13676358/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-26 \
  -DANDROID_STL=c++_shared
cmake --build build-android --target pack --parallel
./packaging/package_levipack.sh build-android dist 1.0.0
```

## Documentation
- [Architecture](docs/ARCHITECTURE.md)
- [Smart Auto Tool Rules](docs/AUTO_TOOL_RULES.md)
- [Auto Refill 5-Tier Ruleset](docs/AUTO_REFILL_5TIER.md)
- [Inventory Shulker Capabilities](docs/SHULKER_CAPABILITIES.md)
- [Test Report & Known Issues](docs/TEST_REPORT.md)

## License
MIT License — see [LICENSE](LICENSE).
