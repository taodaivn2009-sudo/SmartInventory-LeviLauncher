#pragma once

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/sdk/VersionAdapter.hpp"

#include <filesystem>
#include <functional>
#include <string>

namespace smartinv::ui {

class ModMenuIntegration {
public:
    using ConfigChangedCallback = std::function<void(const config::ModConfig&)>;
    using ManualTriggerCallback = std::function<void()>;

    bool registerModules(
        const std::string& modId,
        const std::filesystem::path& configDir,
        config::ModConfig& config,
        const sdk::RuntimeCapabilities& caps,
        ConfigChangedCallback onConfigChanged,
        ManualTriggerCallback onManualAutoTool);

    void unregisterModules();

private:
    bool mRegistered = false;
};

} // namespace smartinv::ui
