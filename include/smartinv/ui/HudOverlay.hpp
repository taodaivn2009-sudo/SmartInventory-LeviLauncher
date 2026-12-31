#pragma once

#include "smartinv/events/EventBus.hpp"
#include "smartinv/modules/shulker/InventoryShulker.hpp"

#include <chrono>
#include <mutex>
#include <string>

namespace smartinv::ui {

class HudOverlay {
public:
    void pushNotification(const events::NotificationEvent& ev);
    void render(
        bool hudNotificationsEnabled,
        const modules::shulker::ShulkerPreviewState& shulkerPreview,
        bool showShulkerMetadata);
    void clear();

private:
    std::mutex mMutex;
    std::string mActiveTitle;
    std::string mActiveMessage;
    events::NotificationEvent::Severity mSeverity{events::NotificationEvent::Severity::Info};
    std::chrono::steady_clock::time_point mExpiresAt{};
    bool mHasToast = false;
};

} // namespace smartinv::ui
