#pragma once

#include "smartinv/modules/shulker/ShulkerTypes.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

namespace smartinv::modules::shulker {

struct CachedShulkerEntry {
    int inventorySlot = -1;
    uint64_t inventoryRevision = 0;
    std::string dataHash;
    ShulkerContents contents;
};

class ShulkerCache {
public:
    void put(int inventorySlot, uint64_t revision, const std::string& dataHash, ShulkerContents contents);
    [[nodiscard]] std::optional<ShulkerContents> get(
        int inventorySlot, uint64_t revision, const std::string& dataHash) const;

    void invalidateSlot(int inventorySlot);
    void invalidateIfRevisionChanged(uint64_t currentRevision);
    void clear();

    [[nodiscard]] size_t size() const noexcept { return mEntries.size(); }

private:
    uint64_t mLastRevision = 0;
    std::unordered_map<int, CachedShulkerEntry> mEntries;
};

} // namespace smartinv::modules::shulker
