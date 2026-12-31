#include "smartinv/modules/shulker/ShulkerCache.hpp"

namespace smartinv::modules::shulker {

void ShulkerCache::put(
    int inventorySlot, uint64_t revision, const std::string& dataHash, ShulkerContents contents) {
    mLastRevision = revision;
    mEntries[inventorySlot] = CachedShulkerEntry{
        .inventorySlot = inventorySlot,
        .inventoryRevision = revision,
        .dataHash = dataHash,
        .contents = std::move(contents),
    };
}

std::optional<ShulkerContents> ShulkerCache::get(
    int inventorySlot, uint64_t revision, const std::string& dataHash) const {
    auto it = mEntries.find(inventorySlot);
    if (it == mEntries.end()) return std::nullopt;
    if (it->second.inventoryRevision != revision) return std::nullopt;
    if (it->second.dataHash != dataHash) return std::nullopt;
    return it->second.contents;
}

void ShulkerCache::invalidateSlot(int inventorySlot) {
    mEntries.erase(inventorySlot);
}

void ShulkerCache::invalidateIfRevisionChanged(uint64_t currentRevision) {
    if (currentRevision != mLastRevision) {
        mEntries.clear();
        mLastRevision = currentRevision;
    }
}

void ShulkerCache::clear() {
    mEntries.clear();
    mLastRevision = 0;
}

} // namespace smartinv::modules::shulker
