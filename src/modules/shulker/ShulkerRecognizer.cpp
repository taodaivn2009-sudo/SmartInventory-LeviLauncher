#include "smartinv/modules/shulker/ShulkerRecognizer.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"

namespace smartinv::modules::shulker {

bool ShulkerRecognizer::isShulkerBox(const inventory::ItemStackData& item) {
    if (item.isEmpty()) return false;
    if (item.isShulker) return true;
    for (const auto& tag : item.itemTags) {
        if (tag == "minecraft:shulker_boxes" || tag == "shulker_box") return true;
    }
    return inventory::ItemClassifier::isShulkerBoxId(inventory::ItemClassifier::normalizeId(item.itemId));
}

std::string ShulkerRecognizer::detectColor(const inventory::ItemStackData& item) {
    if (!item.shulkerColor.empty()) return item.shulkerColor;
    return inventory::ItemClassifier::extractShulkerColor(inventory::ItemClassifier::normalizeId(item.itemId));
}

bool ShulkerRecognizer::canInsertIntoShulker(const inventory::ItemStackData& item) {
    if (item.isEmpty()) return false;
    // Section 29: NEVER nest a Shulker Box inside another Shulker Box
    if (isShulkerBox(item)) return false;
    return true;
}

} // namespace smartinv::modules::shulker
