#pragma once

#include "smartinv/inventory/ItemTypes.hpp"

#include <string>

namespace smartinv::modules::shulker {

class ShulkerRecognizer {
public:
    [[nodiscard]] static bool isShulkerBox(const inventory::ItemStackData& item);
    [[nodiscard]] static std::string detectColor(const inventory::ItemStackData& item);
    [[nodiscard]] static bool canInsertIntoShulker(const inventory::ItemStackData& item);
};

} // namespace smartinv::modules::shulker
