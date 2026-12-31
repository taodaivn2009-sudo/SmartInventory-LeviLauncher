#include "smartinv/modules/shulker/ShulkerSearch.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"
#include "smartinv/modules/shulker/ShulkerRecognizer.hpp"

#include <algorithm>
#include <cctype>

namespace smartinv::modules::shulker {

namespace {

std::string toLower(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

bool itemMatchesQuery(const inventory::ItemStackData& item, const std::string& qLower) {
    if (item.isEmpty() || qLower.empty()) return false;
    if (toLower(item.itemId).find(qLower) != std::string::npos) return true;
    if (!item.customName.empty() && toLower(item.customName).find(qLower) != std::string::npos) return true;

    const auto c = inventory::ItemClassifier::classify(item);
    if (qLower == "food" && c.category == inventory::ItemCategory::Food) return true;
    if ((qLower == "building blocks" || qLower == "blocks") && c.category == inventory::ItemCategory::BuildingBlock) return true;
    if (qLower == "fireworks" && toLower(item.itemId).find("firework") != std::string::npos) return true;
    if (qLower == "pickaxe" && c.toolArchetype == inventory::ToolArchetype::Pickaxe) return true;
    if (qLower == "shovel" && c.toolArchetype == inventory::ToolArchetype::Shovel) return true;
    if (qLower == "axe" && c.toolArchetype == inventory::ToolArchetype::Axe) return true;
    if (qLower == "hoe" && c.toolArchetype == inventory::ToolArchetype::Hoe) return true;
    if (qLower == "sword" && c.weaponArchetype == inventory::WeaponArchetype::Sword) return true;

    // Enchantment query support (e.g. "fortune", "fortune iii", "silk touch")
    if (qLower.find("silk") != std::string::npos && item.getEnchantLevel(inventory::EnchantId::SilkTouch) > 0) {
        return true;
    }
    if (qLower.find("fortune") != std::string::npos) {
        int lvl = item.getEnchantLevel(inventory::EnchantId::Fortune);
        if (lvl > 0) {
            if (qLower.find("iii") != std::string::npos || qLower.find("3") != std::string::npos) return lvl >= 3;
            if (qLower.find("ii") != std::string::npos || qLower.find("2") != std::string::npos) return lvl >= 2;
            return true;
        }
    }
    if (qLower.find("efficiency") != std::string::npos && item.getEnchantLevel(inventory::EnchantId::Efficiency) > 0) {
        return true;
    }
    if (qLower.find("mending") != std::string::npos && item.getEnchantLevel(inventory::EnchantId::Mending) > 0) {
        return true;
    }

    return false;
}

} // namespace

ShulkerSearch::ShulkerSearch(ShulkerCache& cache) : mCache(cache) {}

ShulkerContents ShulkerSearch::resolveContents(
    int slot,
    const inventory::ItemStackData& item,
    uint64_t revision,
    const ShulkerContentProvider& provider) {
    if (auto cached = mCache.get(slot, revision, item.shulkerDataHash)) {
        return *cached;
    }
    ShulkerContents contents = provider ? provider(slot, item) : ShulkerContents{};
    if (contents.color.empty()) contents.color = ShulkerRecognizer::detectColor(item);
    if (contents.customName.empty()) contents.customName = item.customName;
    if (contents.dataHash.empty()) contents.dataHash = item.shulkerDataHash;
    mCache.put(slot, revision, item.shulkerDataHash, contents);
    return contents;
}

std::vector<ShulkerSearchResult> ShulkerSearch::searchByPredicate(
    const inventory::InventorySnapshot& snap,
    const std::function<bool(const inventory::ItemStackData&)>& predicate,
    ShulkerAccessCapability capability,
    const ShulkerContentProvider& provider) {
    std::vector<ShulkerSearchResult> results;
    if (!snap.valid || !predicate) return results;

    mCache.invalidateIfRevisionChanged(snap.revision);

    for (int invSlot = 0; invSlot < inventory::kTotalPlayerSlots; ++invSlot) {
        const auto& item = snap.slots[static_cast<size_t>(invSlot)];
        if (!ShulkerRecognizer::isShulkerBox(item)) continue;

        auto contents = resolveContents(invSlot, item, snap.revision, provider);
        if (!contents.hasValidData() || contents.status == ShulkerDataStatus::Empty) continue;

        for (int inner = 0; inner < kShulkerSlotCount; ++inner) {
            const auto& innerItem = contents.slots[static_cast<size_t>(inner)];
            if (innerItem.isEmpty()) continue;
            if (predicate(innerItem)) {
                results.push_back(ShulkerSearchResult{
                    .inventorySlot = invSlot,
                    .shulkerSlot = inner,
                    .shulkerName = contents.customName,
                    .shulkerColor = contents.color,
                    .item = innerItem,
                    .capability = capability,
                });
            }
        }
    }
    return results;
}

std::vector<ShulkerSearchResult> ShulkerSearch::searchByQuery(
    const inventory::InventorySnapshot& snap,
    std::string_view query,
    ShulkerAccessCapability capability,
    const ShulkerContentProvider& provider) {
    const std::string qLower = toLower(query);
    return searchByPredicate(
        snap,
        [&qLower](const inventory::ItemStackData& item) { return itemMatchesQuery(item, qLower); },
        capability,
        provider);
}

} // namespace smartinv::modules::shulker
