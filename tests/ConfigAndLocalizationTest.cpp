#include "TestFramework.hpp"

#include "smartinv/config/ModConfig.hpp"
#include "smartinv/localization/Localization.hpp"

using namespace smartinv::config;
using namespace smartinv::localization;
using namespace smartinv::test;

SMARTINV_TEST(ExactAutoRefillDefaultsAndRoundTrip) {
    ModConfig cfg{};
    CHECK(cfg.autoRefill.autoRefillEnabled == true);
    CHECK(cfg.autoRefill.refillConsumableContainers == true);
    CHECK(cfg.autoRefill.refillEmptyBuckets == false);
    CHECK(cfg.autoRefill.toolSaveEnabled == true);
    CHECK(cfg.autoRefill.toolSaveMinDurability == 10);
    CHECK(cfg.autoRefill.toolSaveMinPercent == 0.05);
    CHECK(cfg.autoRefill.preferSmallestStack == true);
    CHECK(cfg.autoRefill.refillCooldownTicks == 3);

    std::string json = cfg.toJsonString();
    ModConfig loaded{};
    loaded.autoRefill.refillEmptyBuckets = true;
    loaded.autoRefill.toolSaveMinDurability = 99;
    CHECK(loaded.fromJsonString(json));
    CHECK(loaded.autoRefill.refillEmptyBuckets == false);
    CHECK(loaded.autoRefill.toolSaveMinDurability == 10);
}

SMARTINV_TEST(CorruptJsonFallsBackSafelyWithoutCrash) {
    ModConfig cfg{};
    CHECK(!cfg.fromJsonString("{broken json!!!"));
    CHECK(cfg.autoRefill.refillEmptyBuckets == false);
    CHECK(cfg.autoRefill.toolSaveMinDurability == 10);
}

SMARTINV_TEST(LocalizationEnglishAndVietnamese) {
    auto& loc = Localization::instance();
    loc.setLanguage(Language::English);
    CHECK(loc.tr("autotool.name") == "Auto Tool");
    CHECK(loc.tr("shulker.read_only") == "Read Only");

    loc.setLanguage(Language::Vietnamese);
    CHECK(loc.tr("autotool.name") == "Tự đổi công cụ");
    CHECK(loc.tr("autorefill.name") == "Tự nạp vật phẩm");
    CHECK(loc.tr("autorefill.toolsave") == "Bảo vệ công cụ");
    CHECK(loc.tr("shulker.name") == "Shulker trong túi đồ");
    CHECK(loc.tr("autorefill.smallest_stack") == "Ưu tiên chồng nhỏ nhất");
    CHECK(loc.tr("autorefill.buckets") == "Tự nạp xô");
    CHECK(loc.tr("shulker.read_only") == "Chỉ xem");
    CHECK(loc.tr("status.unsupported") == "Không được hỗ trợ");
}

int main() {
    return runAllTests("ConfigAndLocalizationTest");
}
