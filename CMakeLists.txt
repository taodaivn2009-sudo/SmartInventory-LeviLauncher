cmake_minimum_required(VERSION 3.22)
project(SmartInventory VERSION 1.0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SMARTINV_BUILD_TESTS "Build host unit & integration tests" OFF)
option(SMARTINV_BUILD_NATIVE_MOD "Build Android Preloader native .so and .levipack" ON)

include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.11.3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

if(SMARTINV_BUILD_NATIVE_MOD)
    # Pinned to exact LiteLDev/preloader-android revision shipped with LeviLauncher-Android
    FetchContent_Declare(boost_pfr URL https://codeload.github.com/boostorg/pfr/tar.gz/boost-1.88.0 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_Declare(magic_enum URL https://codeload.github.com/Neargye/magic_enum/tar.gz/v0.9.7 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_Declare(fmt URL https://codeload.github.com/fmtlib/fmt/tar.gz/11.2.0 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_Declare(
        preloader
        URL https://codeload.github.com/LiteLDev/preloader-android/tar.gz/cc08b40a31471d3e2dedb267f5f17b28da2b0604
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json preloader)
else()
    FetchContent_MakeAvailable(nlohmann_json)
endif()

set(SMARTINV_CORE_SOURCES
    src/config/ModConfig.cpp
    src/localization/Localization.cpp
    src/inventory/ItemFingerprint.cpp
    src/inventory/InventorySnapshot.cpp
    src/inventory/ItemClassifier.cpp
    src/inventory/SlotLockManager.cpp
    src/inventory/TransactionManager.cpp
    src/inventory/AtomicSlotExecutor.cpp
    src/sdk/VersionAdapter.cpp
    src/sdk/InventoryAdapter.cpp
    src/sdk/BlockAdapter.cpp
    src/sdk/MinecraftAdapter.cpp
    src/hooks/NativeHooks.cpp
    src/modules/autotool/BlockClassifier.cpp
    src/modules/autotool/ToolSelector.cpp
    src/modules/autotool/SmartAutoTool.cpp
    src/modules/autorefill/HandStateTracker.cpp
    src/modules/autorefill/ConsumptionEventTracker.cpp
    src/modules/autorefill/TriggerDetector.cpp
    src/modules/autorefill/GuardValidator.cpp
    src/modules/autorefill/ItemMatcher.cpp
    src/modules/autorefill/CandidateSelector.cpp
    src/modules/autorefill/ContainerRelocator.cpp
    src/modules/autorefill/ToolSaveManager.cpp
    src/modules/autorefill/SmartAutoRefill.cpp
    src/modules/shulker/ShulkerRecognizer.cpp
    src/modules/shulker/ShulkerCache.cpp
    src/modules/shulker/ShulkerSearch.cpp
    src/modules/shulker/InventoryShulker.cpp
    src/ui/HudOverlay.cpp
    src/ui/ModMenuIntegration.cpp
    src/core/ModuleManager.cpp
    src/core/Lifecycle.cpp
)

add_library(smartinv_core STATIC ${SMARTINV_CORE_SOURCES})
target_include_directories(smartinv_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(smartinv_core PUBLIC nlohmann_json::nlohmann_json)

if(SMARTINV_BUILD_NATIVE_MOD)
    target_compile_definitions(smartinv_core PUBLIC SMARTINV_PRELOADER_ENABLED=1)
    target_link_libraries(smartinv_core PUBLIC preloader log dl)

    add_library(SmartInventory SHARED src/core/ModMain.cpp)
    target_link_libraries(SmartInventory PRIVATE smartinv_core preloader log dl)
    target_link_options(SmartInventory PRIVATE -Wl,--no-undefined -Wl,-z,max-page-size=16384)
    set_target_properties(SmartInventory PROPERTIES
        OUTPUT_NAME "SmartInventory"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smart_inventory"
    )

    configure_file(packaging/manifest.json smart_inventory/manifest.json COPYONLY)
    configure_file(resources/config.json smart_inventory/config/config.json COPYONLY)
    configure_file(resources/config.schema.json smart_inventory/config/config.schema.json COPYONLY)
    configure_file(resources/lang/en_US.json smart_inventory/lang/en_US.json COPYONLY)
    configure_file(resources/lang/vi_VN.json smart_inventory/lang/vi_VN.json COPYONLY)

    add_custom_target(pack ALL
        COMMAND ${CMAKE_COMMAND} -E tar cf "${CMAKE_BINARY_DIR}/SmartInventory.levipack" --format=zip smart_inventory
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
        DEPENDS SmartInventory
    )
endif()

if(SMARTINV_BUILD_TESTS)
    enable_testing()
    foreach(test_name
        SharedInventoryEngineTest
        SmartAutoToolTest
        AutoRefillTest
        InventoryShulkerTest
        ConfigAndLocalizationTest
    )
        add_executable(${test_name} tests/${test_name}.cpp)
        target_link_libraries(${test_name} PRIVATE smartinv_core)
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()
endif()
