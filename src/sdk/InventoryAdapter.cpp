#include "smartinv/sdk/InventoryAdapter.hpp"

#include "smartinv/inventory/ItemClassifier.hpp"
#include "smartinv/modules/shulker/ShulkerRecognizer.hpp"

#include <cstring>

namespace smartinv::sdk {

namespace {

template <typename T>
T readField(const void* base, size_t offset) noexcept {
    T v{};
    std::memcpy(&v, static_cast<const unsigned char*>(base) + offset, sizeof(T));
    return v;
}

bool isValidPtr(const void* p) noexcept {
    const auto addr = reinterpret_cast<uintptr_t>(p);
    return addr >= 65536u && (addr % 8u) == 0u;
}

struct NbtTreeKey {
    const char* data;
    size_t len;
};

struct ListTagLayout {
    void* vtable;
    void* begin;
    void* end;
    void* cap;
    uint8_t type;
};

using NbtTreeFindFn = void* (*)(void*, const NbtTreeKey*);

void* findNbtNode(const ResolvedSymbols& syms, void* compound, const char* key, size_t len) {
    if (!compound || !syms.nbtTreeFind) return nullptr;
    const auto& off = VersionAdapter::offsets();
    auto* base = static_cast<unsigned char*>(compound);
    void* root = base + off.compoundTagTreeRoot;
    void* end = base + off.compoundTagTreeEnd;
    NbtTreeKey k{key, len};
    void* node = reinterpret_cast<NbtTreeFindFn>(syms.nbtTreeFind)(root, &k);
    return (node && node != end) ? node : nullptr;
}

uint32_t getNbtNodeType(void* node) noexcept {
    return readField<uint32_t>(node, VersionAdapter::offsets().nbtNodeType);
}

void* getNbtNodePayload(void* node) noexcept {
    return static_cast<unsigned char*>(node) + VersionAdapter::offsets().nbtNodePayload;
}

bool readNbtInt(const ResolvedSymbols& syms, void* compound, const char* key, size_t len, int& out) {
    void* node = findNbtNode(syms, compound, key, len);
    if (!node) return false;
    auto* valPtr = static_cast<unsigned char*>(node) + VersionAdapter::offsets().nbtNodeNumericValue;
    switch (getNbtNodeType(node)) {
        case 1: out = static_cast<int>(readField<uint8_t>(valPtr, 0)); return true;
        case 2: out = static_cast<int>(readField<int16_t>(valPtr, 0)); return true;
        case 3: out = readField<int32_t>(valPtr, 0); return true;
        default: return false;
    }
}

bool readNbtString(const ResolvedSymbols& syms, void* compound, const char* key, size_t len, std::string& out) {
    void* node = findNbtNode(syms, compound, key, len);
    if (!node || getNbtNodeType(node) != 8) return false;
    // StringTag layout: vtable at +0, std::string at +8 inside payload
    auto* payload = static_cast<const unsigned char*>(getNbtNodePayload(node));
    const auto& str = *reinterpret_cast<const std::string*>(payload + 8);
    if (str.size() > 256) return false;
    out = str;
    return true;
}

} // namespace

InventoryAdapter::InventoryAdapter(const ResolvedSymbols& syms)
    : mSyms(syms) {}

bool InventoryAdapter::readEnchantsFromCompound(
    void* userData, std::vector<inventory::Enchantment>& out) const {
    if (!userData || !mSyms.nbtTreeFind) return false;
    void* enchNode = findNbtNode(mSyms, userData, "ench", 4);
    if (!enchNode || getNbtNodeType(enchNode) != 9) return false;

    auto* list = static_cast<ListTagLayout*>(getNbtNodePayload(enchNode));
    if (!list || !isValidPtr(list->begin) || !isValidPtr(list->end)) return false;
    const auto diff = reinterpret_cast<uintptr_t>(list->end) - reinterpret_cast<uintptr_t>(list->begin);
    if (diff == 0 || diff > 64u * sizeof(void*)) return false;

    const size_t count = diff / sizeof(void*);
    auto** entries = static_cast<void**>(list->begin);
    for (size_t i = 0; i < count; ++i) {
        void* comp = entries[i];
        if (!isValidPtr(comp)) continue;
        int id = -1;
        int lvl = 0;
        if (readNbtInt(mSyms, comp, "id", 2, id) && readNbtInt(mSyms, comp, "lvl", 3, lvl)) {
            out.push_back(inventory::Enchantment{
                static_cast<inventory::EnchantId>(id),
                static_cast<int16_t>(lvl),
            });
        }
    }
    return !out.empty();
}

bool InventoryAdapter::readCustomNameFromCompound(void* userData, std::string& out) const {
    if (!userData || !mSyms.nbtTreeFind) return false;
    void* displayNode = findNbtNode(mSyms, userData, "display", 7);
    if (!displayNode || getNbtNodeType(displayNode) != 10) return false;
    void* displayComp = getNbtNodePayload(displayNode);
    return readNbtString(mSyms, displayComp, "Name", 4, out);
}

bool InventoryAdapter::readItemStack(const void* nativeStack, inventory::ItemStackData& out) const {
    out = inventory::ItemStackData{};
    if (!isValidPtr(nativeStack)) return false;

    const auto& off = VersionAdapter::offsets();
    const uint8_t count = readField<uint8_t>(nativeStack, off.itemStackCount);
    const uint8_t valid = readField<uint8_t>(nativeStack, off.itemStackValid);
    const void* counter = readField<const void*>(nativeStack, off.itemStackItemCounter);

    if (count == 0 && (!counter || !valid)) {
        return true; // Valid empty slot
    }
    if (valid != 1 || count == 0 || !isValidPtr(counter)) {
        return false;
    }

    const unsigned char* item = readField<const unsigned char*>(counter, 0);
    if (!isValidPtr(item)) return false;

    const int16_t id = readField<int16_t>(item, off.itemNumericId);
    if (id == 0) return false;

    std::string rawName;
    if (mSyms.itemStackBaseGetRawNameId) {
        using Fn = std::string (*)(const void*);
        rawName = reinterpret_cast<Fn>(mSyms.itemStackBaseGetRawNameId)(nativeStack);
    } else {
        const auto& desc = *reinterpret_cast<const std::string*>(item + off.itemDescriptionId);
        if (!desc.empty() && desc.size() <= 192) {
            rawName = desc;
        }
    }

    out.numericId = id;
    out.itemId = inventory::ItemClassifier::normalizeId(rawName);
    out.count = count;
    out.valid = true;

    if (mSyms.itemGetMaxDamage) {
        using MaxDmgFn = short (*)(const void*);
        out.maxDurability = reinterpret_cast<MaxDmgFn>(mSyms.itemGetMaxDamage)(nativeStack);
    }
    if (mSyms.itemStackBaseGetDamageValue) {
        using DmgFn = short (*)(const void*);
        out.damage = reinterpret_cast<DmgFn>(mSyms.itemStackBaseGetDamageValue)(nativeStack);
    }

    void* userData = readField<void*>(nativeStack, off.itemStackUserData);
    if (isValidPtr(userData)) {
        (void)readEnchantsFromCompound(userData, out.enchantments);
        (void)readCustomNameFromCompound(userData, out.customName);
    }

    out.isShulker = modules::shulker::ShulkerRecognizer::isShulkerBox(out);
    if (out.isShulker) {
        out.shulkerColor = modules::shulker::ShulkerRecognizer::detectColor(out);
        void* itemsNode = isValidPtr(userData) ? findNbtNode(mSyms, userData, "Items", 5) : nullptr;
        out.hasShulkerData = (itemsNode != nullptr);
        if (itemsNode && getNbtNodeType(itemsNode) == 9) {
            auto* list = static_cast<ListTagLayout*>(getNbtNodePayload(itemsNode));
            size_t itemCount = 0;
            if (list && isValidPtr(list->begin) && isValidPtr(list->end)) {
                itemCount = (reinterpret_cast<uintptr_t>(list->end) - reinterpret_cast<uintptr_t>(list->begin)) / sizeof(void*);
            }
            out.shulkerDataHash = std::to_string(reinterpret_cast<uintptr_t>(userData)) + ":" +
                                  std::to_string(itemCount) + ":" + out.customName;
        }
    }
    out.offhandAllowed = inventory::ItemClassifier::isBedrockOffhandAllowed(out);
    return true;
}

bool InventoryAdapter::readPlayerInventory(const void* localPlayer, inventory::InventorySnapshot& out) const {
    out.valid = false;
    if (!isValidPtr(localPlayer)) return false;

    const auto& off = VersionAdapter::offsets();
    const void* proxy = readField<const void*>(localPlayer, off.playerInventoryProxy);
    if (!isValidPtr(proxy)) return false;

    const int32_t selectedSlot = readField<int32_t>(proxy, off.playerInventorySelectedSlot);
    out.player.selectedHotbarSlot = (selectedSlot >= 0 && selectedSlot < inventory::kHotbarEnd) ? selectedSlot : 0;

    const void* container = readField<const void*>(proxy, off.playerInventoryContainer);
    if (!isValidPtr(container)) return false;

    const unsigned char* begin = readField<const unsigned char*>(container, off.fillingContainerItemsBegin);
    const uintptr_t end = readField<uintptr_t>(container, off.fillingContainerItemsEnd);
    if (!isValidPtr(begin) || end - reinterpret_cast<uintptr_t>(begin) != inventory::kTotalPlayerSlots * off.itemStackSize) {
        return false;
    }

    for (size_t i = 0; i < inventory::kTotalPlayerSlots; ++i) {
        const void* stack = begin + i * off.itemStackSize;
        if (!readItemStack(stack, out.slots[i])) {
            return false;
        }
    }

    if (mSyms.actorGetOffhandSlot) {
        using OffhandFn = const void* (*)(const void*);
        const void* offhandStack = reinterpret_cast<OffhandFn>(mSyms.actorGetOffhandSlot)(localPlayer);
        if (isValidPtr(offhandStack)) {
            (void)readItemStack(offhandStack, out.offhand);
        }
    }

    out.player.playerValid = true;
    out.player.inventorySynced = true;
    out.valid = true;
    return true;
}

bool InventoryAdapter::readShulkerContents(
    const void* nativeStack, modules::shulker::ShulkerContents& out) const {
    out = modules::shulker::ShulkerContents{};
    if (!isValidPtr(nativeStack) || !mSyms.nbtTreeFind) return false;

    const auto& off = VersionAdapter::offsets();
    void* userData = readField<void*>(nativeStack, off.itemStackUserData);
    if (!isValidPtr(userData)) {
        out.status = modules::shulker::ShulkerDataStatus::NoData;
        return true;
    }

    (void)readCustomNameFromCompound(userData, out.customName);

    void* itemsNode = findNbtNode(mSyms, userData, "Items", 5);
    if (!itemsNode || getNbtNodeType(itemsNode) != 9) {
        out.status = modules::shulker::ShulkerDataStatus::NoData;
        return true;
    }

    auto* list = static_cast<ListTagLayout*>(getNbtNodePayload(itemsNode));
    if (!list || !isValidPtr(list->begin) || !isValidPtr(list->end)) {
        out.status = modules::shulker::ShulkerDataStatus::Empty;
        return true;
    }

    const auto diff = reinterpret_cast<uintptr_t>(list->end) - reinterpret_cast<uintptr_t>(list->begin);
    const size_t count = diff / sizeof(void*);
    if (count == 0) {
        out.status = modules::shulker::ShulkerDataStatus::Empty;
        return true;
    }

    auto** entries = static_cast<void**>(list->begin);
    int used = 0;
    for (size_t i = 0; i < count && i < 27; ++i) {
        void* comp = entries[i];
        if (!isValidPtr(comp)) continue;

        int slotIdx = -1;
        int itemCount = 0;
        int damage = 0;
        std::string itemName;
        if (!readNbtInt(mSyms, comp, "Slot", 4, slotIdx)) continue;
        if (slotIdx < 0 || slotIdx >= modules::shulker::kShulkerSlotCount) continue;
        if (!readNbtString(mSyms, comp, "Name", 4, itemName)) continue;
        // Prefer flattened Block.name if present so legacy-saved Shulker blocks match 1.26.71.1 runtime IDs
        void* blockNode = findNbtNode(mSyms, comp, "Block", 5);
        if (blockNode && getNbtNodeType(blockNode) == 10) {
            std::string blockName;
            if (readNbtString(mSyms, getNbtNodePayload(blockNode), "name", 4, blockName) && !blockName.empty()) {
                itemName = std::move(blockName);
            }
        }
        (void)readNbtInt(mSyms, comp, "Count", 5, itemCount);
        (void)readNbtInt(mSyms, comp, "Damage", 6, damage);

        inventory::ItemStackData item{};
        item.itemId = inventory::ItemClassifier::normalizeId(itemName);
        item.count = static_cast<uint8_t>(itemCount > 0 ? itemCount : 1);
        item.damage = damage;
        item.valid = true;
        item.offhandAllowed = inventory::ItemClassifier::isBedrockOffhandAllowed(item);

        void* tagNode = findNbtNode(mSyms, comp, "tag", 3);
        if (tagNode && getNbtNodeType(tagNode) == 10) {
            void* tagComp = getNbtNodePayload(tagNode);
            (void)readEnchantsFromCompound(tagComp, item.enchantments);
            (void)readCustomNameFromCompound(tagComp, item.customName);
        }

        out.slots[static_cast<size_t>(slotIdx)] = std::move(item);
        ++used;
    }

    out.usedSlots = used;
    out.status = (used > 0) ? modules::shulker::ShulkerDataStatus::HasItems
                            : modules::shulker::ShulkerDataStatus::Empty;
    return true;
}

} // namespace smartinv::sdk
