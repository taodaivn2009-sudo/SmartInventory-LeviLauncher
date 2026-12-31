#pragma once

#include "smartinv/config/ModConfig.hpp"

#include <string>
#include <string_view>
#include <unordered_map>

namespace smartinv::localization {

class Localization {
public:
    static Localization& instance();

    void setLanguage(config::Language lang) noexcept;
    [[nodiscard]] config::Language language() const noexcept;

    [[nodiscard]] std::string_view tr(std::string_view key) const noexcept;
    [[nodiscard]] std::string format(std::string_view key, std::string_view arg1) const;
    [[nodiscard]] std::string format(std::string_view key, std::string_view arg1, std::string_view arg2) const;

    bool loadOverridesFromJson(config::Language lang, std::string_view jsonText);

private:
    Localization();
    void registerDefaults();

    config::Language mLanguage{config::Language::English};
    std::unordered_map<std::string, std::string> mEn;
    std::unordered_map<std::string, std::string> mVi;
};

inline std::string_view tr(std::string_view key) noexcept {
    return Localization::instance().tr(key);
}

} // namespace smartinv::localization
