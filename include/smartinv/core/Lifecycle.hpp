#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/core/ModuleManager.hpp"
#include "smartinv/sdk/MinecraftAdapter.hpp"
#include "smartinv/ui/ModMenuIntegration.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace smartinv::core {

class Lifecycle {
public:
    static Lifecycle& instance();

    bool onLoad();
    bool onEnable(const std::string& modId, const std::filesystem::path& configDir);
    bool onDisable();
    bool onUnload();

    [[nodiscard]] bool isEnabled() const noexcept { return mEnabled; }
    [[nodiscard]] const sdk::RuntimeCapabilities& capabilities() const noexcept {
        return mAdapter.capabilities();
    }

private:
    Lifecycle() = default;

    sdk::MinecraftAdapter mAdapter;
    std::unique_ptr<ModuleManager> mModules;
    ui::ModMenuIntegration mModMenu;
    config::ModConfig mConfig{};
    std::filesystem::path mConfigPath;
    bool mLoaded = false;
    bool mEnabled = false;
};

} // namespace smartinv::core
