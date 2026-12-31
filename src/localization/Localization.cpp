#include "smartinv/localization/Localization.hpp"

#include <nlohmann/json.hpp>

namespace smartinv::localization {

Localization& Localization::instance() {
    static Localization inst;
    return inst;
}

Localization::Localization() {
    registerDefaults();
}

void Localization::setLanguage(config::Language lang) noexcept {
    mLanguage = lang;
}

config::Language Localization::language() const noexcept {
    return mLanguage;
}

void Localization::registerDefaults() {
    mEn = {
        {"mod.name", "Smart Inventory"},
        {"mod.desc", "Smart Auto Tool, IPN-style 5-Tier Auto Refill, and Inventory Shulker for LeviLauncher Android"},
        {"group.general", "General"},
        {"group.autotool", "Smart Auto Tool"},
        {"group.autorefill", "Smart Auto Refill"},
        {"group.shulker", "Inventory Shulker"},
        {"group.advanced", "Advanced"},

        {"general.enabled", "Enable Smart Inventory"},
        {"general.language", "Language (0=EN, 1=VI)"},
        {"general.hud", "HUD Notifications"},
        {"general.debug", "Debug Logging"},
        {"general.reset", "Reset Settings"},

        {"autotool.name", "Auto Tool"},
        {"autotool.enabled", "Enable Auto Tool"},
        {"autotool.activation", "Activation Mode (0=On Break, 1=On Target, 2=Manual)"},
        {"autotool.selection", "Tool Selection Mode (0=Smart, 1=Fastest, 2=Fortune, 3=Silk Touch, 4=Preserve)"},
        {"autotool.scope", "Search Scope (0=Hotbar, 1=Hotbar+Inv, 2=Hotbar+Inv+Shulker)"},
        {"autotool.switchback", "Switch Back"},
        {"autotool.switchback_delay", "Switch Back Delay (ms)"},
        {"autotool.empty_hand", "Use Empty Hand"},
        {"autotool.protect_sword", "Protect Sword"},
        {"autotool.auto_weapon", "Auto Weapon"},

        {"autorefill.name", "Auto Refill"},
        {"autorefill.enabled", "Enable Auto Refill"},
        {"autorefill.containers", "Refill Consumable Containers"},
        {"autorefill.buckets", "Refill Empty Buckets"},
        {"autorefill.toolsave", "Tool Save"},
        {"autorefill.min_durability", "Minimum Durability"},
        {"autorefill.min_percent", "Minimum Durability Percentage (%)"},
        {"autorefill.smallest_stack", "Prefer Smallest Stack"},
        {"autorefill.cooldown", "Refill Cooldown Ticks"},

        {"shulker.name", "Inventory Shulker"},
        {"shulker.enabled", "Enable Inventory Shulker"},
        {"shulker.preview", "Enable Preview"},
        {"shulker.open", "Open In Inventory"},
        {"shulker.search", "Enable Shulker Search"},
        {"shulker.autotool_search", "Allow Auto Tool Search"},
        {"shulker.metadata", "Show Item Metadata"},
        {"shulker.status", "Capability Status"},
        {"shulker.read_only", "Read Only"},
        {"shulker.read_write", "Read and Write"},
        {"shulker.no_data", "No synced data available"},
        {"shulker.empty", "Empty Shulker Box"},
        {"shulker.tool_found", "Best tool found in Shulker: {0} (slot {1})"},

        {"advanced.timeout", "Transaction Timeout (ms)"},
        {"advanced.switch_cooldown", "Switching Cooldown (ms)"},
        {"advanced.protected_slots", "Protected Hotbar Slots Bitmask"},
        {"advanced.diagnostic", "Diagnostic Logging"},
        {"advanced.compat", "Compatibility Information"},

        {"status.unsupported", "Unsupported"},
        {"toolsave.warning_title", "Tool Save Warning"},
        {"toolsave.inv_full", "Inventory full! Tool {0} is about to break (durability low)."},
    };

    mVi = {
        {"mod.name", "Smart Inventory"},
        {"mod.desc", "Tự đổi công cụ thông minh, Tự nạp vật phẩm 5 tầng chuẩn IPN và Shulker trong túi đồ cho LeviLauncher Android"},
        {"group.general", "Cài đặt chung"},
        {"group.autotool", "Tự đổi công cụ"},
        {"group.autorefill", "Tự nạp vật phẩm"},
        {"group.shulker", "Shulker trong túi đồ"},
        {"group.advanced", "Nâng cao"},

        {"general.enabled", "Bật Smart Inventory"},
        {"general.language", "Ngôn ngữ (0=EN, 1=VI)"},
        {"general.hud", "Thông báo HUD"},
        {"general.debug", "Ghi log gỡ lỗi"},
        {"general.reset", "Đặt lại cài đặt"},

        {"autotool.name", "Tự đổi công cụ"},
        {"autotool.enabled", "Bật Tự đổi công cụ"},
        {"autotool.activation", "Chế độ kích hoạt (0=Khi phá, 1=Khi ngắm, 2=Thủ công)"},
        {"autotool.selection", "Chế độ chọn công cụ (0=Thông minh, 1=Nhanh nhất, 2=Gia tài, 3=Mềm mại, 4=Tiết kiệm)"},
        {"autotool.scope", "Phạm vi tìm kiếm (0=Hotbar, 1=Hotbar+Túi, 2=Hotbar+Túi+Shulker)"},
        {"autotool.switchback", "Tự quay lại ô cũ"},
        {"autotool.switchback_delay", "Độ trễ quay lại ô cũ (ms)"},
        {"autotool.empty_hand", "Dùng tay không"},
        {"autotool.protect_sword", "Bảo vệ kiếm"},
        {"autotool.auto_weapon", "Tự đổi vũ khí"},

        {"autorefill.name", "Tự nạp vật phẩm"},
        {"autorefill.enabled", "Bật Tự nạp vật phẩm"},
        {"autorefill.containers", "Tự nạp vật phẩm có chai/bát"},
        {"autorefill.buckets", "Tự nạp xô"},
        {"autorefill.toolsave", "Bảo vệ công cụ"},
        {"autorefill.min_durability", "Độ bền tối thiểu"},
        {"autorefill.min_percent", "Phần trăm độ bền tối thiểu (%)"},
        {"autorefill.smallest_stack", "Ưu tiên chồng nhỏ nhất"},
        {"autorefill.cooldown", "Thời gian chờ nạp (tick)"},

        {"shulker.name", "Shulker trong túi đồ"},
        {"shulker.enabled", "Bật Shulker trong túi đồ"},
        {"shulker.preview", "Bật xem trước Shulker"},
        {"shulker.open", "Mở trong túi đồ"},
        {"shulker.search", "Bật tìm kiếm trong Shulker"},
        {"shulker.autotool_search", "Cho phép Auto Tool tìm trong Shulker"},
        {"shulker.metadata", "Hiển thị metadata vật phẩm"},
        {"shulker.status", "Trạng thái khả năng truy cập"},
        {"shulker.read_only", "Chỉ xem"},
        {"shulker.read_write", "Đọc và ghi"},
        {"shulker.no_data", "Không có dữ liệu đồng bộ"},
        {"shulker.empty", "Hộp Shulker trống"},
        {"shulker.tool_found", "Công cụ phù hợp nằm trong Shulker: {0} (ô {1})"},

        {"advanced.timeout", "Thời gian chờ giao dịch (ms)"},
        {"advanced.switch_cooldown", "Thời gian chờ chuyển đổi (ms)"},
        {"advanced.protected_slots", "Bitmask ô Hotbar được bảo vệ"},
        {"advanced.diagnostic", "Ghi log chẩn đoán"},
        {"advanced.compat", "Thông tin tương thích"},

        {"status.unsupported", "Không được hỗ trợ"},
        {"toolsave.warning_title", "Cảnh báo Bảo vệ công cụ"},
        {"toolsave.inv_full", "Túi đồ đầy! Công cụ {0} sắp hỏng."},
    };
}

std::string_view Localization::tr(std::string_view key) const noexcept {
    const auto& table = (mLanguage == config::Language::Vietnamese) ? mVi : mEn;
    auto it = table.find(std::string(key));
    if (it != table.end()) return it->second;
    auto fallback = mEn.find(std::string(key));
    if (fallback != mEn.end()) return fallback->second;
    return key;
}

std::string Localization::format(std::string_view key, std::string_view arg1) const {
    std::string out(tr(key));
    if (auto pos = out.find("{0}"); pos != std::string::npos) {
        out.replace(pos, 3, arg1);
    }
    return out;
}

std::string Localization::format(std::string_view key, std::string_view arg1, std::string_view arg2) const {
    std::string out = format(key, arg1);
    if (auto pos = out.find("{1}"); pos != std::string::npos) {
        out.replace(pos, 3, arg2);
    }
    return out;
}

bool Localization::loadOverridesFromJson(config::Language lang, std::string_view jsonText) {
    auto parsed = nlohmann::json::parse(jsonText.begin(), jsonText.end(), nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) return false;
    auto& table = (lang == config::Language::Vietnamese) ? mVi : mEn;
    for (auto it = parsed.begin(); it != parsed.end(); ++it) {
        if (it.value().is_string()) {
            table[it.key()] = it.value().get<std::string>();
        }
    }
    return true;
}

} // namespace smartinv::localization
