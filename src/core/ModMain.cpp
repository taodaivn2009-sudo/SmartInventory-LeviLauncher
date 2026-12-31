#include "smartinv/core/Lifecycle.hpp"

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <pl/Mod.hpp>

namespace {

class SmartInventoryMod {
public:
    bool load() {
        return smartinv::core::Lifecycle::instance().onLoad();
    }

    bool enable(pl::mod::ModContext& ctx) {
        return smartinv::core::Lifecycle::instance().onEnable(
            std::string(ctx.id()), ctx.configDir());
    }

    bool disable() {
        return smartinv::core::Lifecycle::instance().onDisable();
    }

    bool unload() {
        return smartinv::core::Lifecycle::instance().onUnload();
    }
};

SmartInventoryMod gSmartInventoryMod;

} // namespace

PL_REGISTER_MOD(SmartInventoryMod, gSmartInventoryMod)
#endif
