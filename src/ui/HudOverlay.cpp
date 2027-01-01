#include "smartinv/ui/HudOverlay.hpp"

#include "smartinv/localization/Localization.hpp"

#include <vector>

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <pl/ModMenu.hpp>
#endif

namespace smartinv::ui {

void HudOverlay::pushNotification(const events::NotificationEvent& ev) {
    std::lock_guard lock(mMutex);
    mActiveTitle = ev.title;
    mActiveMessage = ev.message;
    mSeverity = ev.severity;
    mExpiresAt = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    mHasToast = true;
}

void HudOverlay::clear() {
    std::lock_guard lock(mMutex);
    mHasToast = false;
    mActiveTitle.clear();
    mActiveMessage.clear();
#if defined(SMARTINV_PRELOADER_ENABLED)
    pl::modmenu::submitDrawCommands("smartinv.general", {});
#endif
}

void HudOverlay::render(
    bool hudNotificationsEnabled,
    const modules::shulker::ShulkerPreviewState& shulkerPreview,
    bool showShulkerMetadata) {
#if defined(SMARTINV_PRELOADER_ENABLED)
    std::vector<pl::modmenu::DrawCommand> cmds;
    const auto surface = pl::modmenu::getHudSurfaceSize();
    const float width = surface.width > 0 ? surface.width : 1280.0f;

    // 1. Toast / Actionbar notification (e.g., Tool Save warning or Shulker tool location)
    {
        std::lock_guard lock(mMutex);
        if (hudNotificationsEnabled && mHasToast) {
            if (std::chrono::steady_clock::now() >= mExpiresAt) {
                mHasToast = false;
            } else {
                const uint32_t bg = (mSeverity == events::NotificationEvent::Severity::Warning)
                    ? 0xCC7A3E00u
                    : (mSeverity == events::NotificationEvent::Severity::Error ? 0xCC7A1010u : 0xCC18202Cu);
                const float boxW = 420.0f;
                const float boxH = 54.0f;
                const float x = (width - boxW) * 0.5f;
                const float y = 24.0f;

                pl::modmenu::DrawCommand rect{};
                rect.type = pl::modmenu::DrawCommandType::RectFilled;
                rect.x = x; rect.y = y; rect.w = boxW; rect.h = boxH;
                rect.color = bg;
                cmds.push_back(rect);

                pl::modmenu::DrawCommand title{};
                title.type = pl::modmenu::DrawCommandType::Text;
                title.x = x + 12.0f; title.y = y + 8.0f; title.size = 15.0f;
                title.color = 0xFFFFD166u;
                title.text = mActiveTitle;
                cmds.push_back(title);

                pl::modmenu::DrawCommand msg{};
                msg.type = pl::modmenu::DrawCommandType::Text;
                msg.x = x + 12.0f; msg.y = y + 28.0f; msg.size = 13.0f;
                msg.color = 0xFFFFFFFFu;
                msg.text = mActiveMessage;
                cmds.push_back(msg);
            }
        }
    }

    // 2. Read-only Shulker Preview panel (27-slot grid summary)
    if (shulkerPreview.active) {
        std::vector<std::string> itemLines;
        if (shulkerPreview.contents.status == modules::shulker::ShulkerDataStatus::HasItems && showShulkerMetadata) {
            for (int i = 0; i < modules::shulker::kShulkerSlotCount && itemLines.size() < 9; ++i) {
                const auto& item = shulkerPreview.contents.slots[static_cast<size_t>(i)];
                if (item.isEmpty()) continue;
                std::string shortId = item.itemId;
                if (shortId.rfind("minecraft:", 0) == 0) shortId.erase(0, 10);
                std::string label = "#" + std::to_string(i) + " " + shortId + " x" + std::to_string(item.count);
                if (!item.enchantments.empty()) {
                    label += " [" + std::to_string(item.enchantments.size()) + " ench]";
                }
                itemLines.push_back(std::move(label));
            }
            if (shulkerPreview.contents.usedSlots > static_cast<int>(itemLines.size())) {
                itemLines.push_back("+" + std::to_string(shulkerPreview.contents.usedSlots - static_cast<int>(itemLines.size())) + " more...");
            }
        }

        const float px = 24.0f;
        const float py = 96.0f;
        const float pw = 340.0f;
        const float ph = 54.0f + static_cast<float>(itemLines.size()) * 17.0f;

        pl::modmenu::DrawCommand panel{};
        panel.type = pl::modmenu::DrawCommandType::RectFilled;
        panel.x = px; panel.y = py; panel.w = pw; panel.h = ph;
        panel.color = 0xD8151822u;
        cmds.push_back(panel);

        pl::modmenu::DrawCommand header{};
        header.type = pl::modmenu::DrawCommandType::Text;
        header.x = px + 10.0f; header.y = py + 8.0f; header.size = 14.0f;
        header.color = 0xFFFFFFFFu;
        std::string capTag = (shulkerPreview.capability == modules::shulker::ShulkerAccessCapability::ReadAndWrite)
            ? std::string(localization::tr("shulker.read_write"))
            : std::string(localization::tr("shulker.read_only"));
        header.text = (shulkerPreview.contents.customName.empty() ? "Shulker Box" : shulkerPreview.contents.customName)
            + " [" + capTag + "]";
        cmds.push_back(header);

        pl::modmenu::DrawCommand sub{};
        sub.type = pl::modmenu::DrawCommandType::Text;
        sub.x = px + 10.0f; sub.y = py + 28.0f; sub.size = 12.0f;
        sub.color = 0xFFB8C4D8u;
        if (!shulkerPreview.contents.hasValidData()) {
            sub.text = std::string(localization::tr("shulker.no_data"));
        } else if (shulkerPreview.contents.status == modules::shulker::ShulkerDataStatus::Empty) {
            sub.text = std::string(localization::tr("shulker.empty"));
        } else {
            sub.text = std::to_string(shulkerPreview.contents.usedSlots) + " / 27 slots used";
        }
        cmds.push_back(sub);

        for (size_t idx = 0; idx < itemLines.size(); ++idx) {
            pl::modmenu::DrawCommand line{};
            line.type = pl::modmenu::DrawCommandType::Text;
            line.x = px + 12.0f;
            line.y = py + 48.0f + static_cast<float>(idx) * 17.0f;
            line.size = 12.0f;
            line.color = 0xFFE8EEF8u;
            line.text = itemLines[idx];
            cmds.push_back(line);
        }
    }

    pl::modmenu::submitDrawCommands("smartinv.general", cmds);
#else
    (void)hudNotificationsEnabled;
    (void)shulkerPreview;
    (void)showShulkerMetadata;
#endif
}

} // namespace smartinv::ui
