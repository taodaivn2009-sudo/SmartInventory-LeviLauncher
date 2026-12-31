#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace smartinv::events {

enum class ConsumptionAction : uint8_t {
    None = 0,
    ItemUse,
    ItemCompleteUse,
    PlaceBlock,
    BlockBreak,
    Attack,
    Shoot,
    ProjectileUse,
};

struct BlockBreakStartEvent {
    int x = 0;
    int y = 0;
    int z = 0;
    uint8_t face = 0;
    std::string blockId;
    uint64_t tick = 0;
};

struct BlockBreakStopEvent {
    uint64_t tick = 0;
};

struct PlayerAttackEvent {
    std::string targetCategory;
    bool targetIsUndead = false;
    bool targetIsArthropod = false;
    uint64_t tick = 0;
};

struct ItemConsumptionEvent {
    ConsumptionAction action = ConsumptionAction::None;
    bool isOffhand = false;
    int slotIndex = 0;
    std::string itemId;
    uint64_t tick = 0;
};

struct ManualPlayerActionEvent {
    enum class Kind : uint8_t {
        ManualDrop = 0,
        ManualHotbarSelect,
        ManualOffhandSwap,
        GuiOpened,
        GuiClosed,
        PlayerDied,
        PlayerRespawned,
        DimensionChanged,
        WorldLeft,
    };
    Kind kind = Kind::ManualHotbarSelect;
    int slotIndex = -1;
    uint64_t tick = 0;
};

struct NotificationEvent {
    enum class Severity : uint8_t {
        Info = 0,
        Warning,
        Error,
    };
    Severity severity = Severity::Info;
    std::string title;
    std::string message;
    bool playWarningSound = false;
};

class EventBus {
public:
    using NotificationHandler = std::function<void(const NotificationEvent&)>;

    void subscribeNotification(NotificationHandler handler) {
        mNotificationHandlers.push_back(std::move(handler));
    }

    void emitNotification(const NotificationEvent& ev) const {
        for (const auto& h : mNotificationHandlers) {
            if (h) h(ev);
        }
    }

    void clear() {
        mNotificationHandlers.clear();
    }

private:
    std::vector<NotificationHandler> mNotificationHandlers;
};

} // namespace smartinv::events
