#include "smartinv/inventory/ItemFingerprint.hpp"

#include <algorithm>
#include <vector>

namespace smartinv::inventory {

namespace {

constexpr uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

inline void hashBytes(uint64_t& h, const void* data, size_t len) noexcept {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint64_t>(bytes[i]);
        h *= kFnvPrime;
    }
}

inline void hashString(uint64_t& h, const std::string& s) noexcept {
    uint64_t sz = s.size();
    hashBytes(h, &sz, sizeof(sz));
    if (!s.empty()) hashBytes(h, s.data(), s.size());
}

} // namespace

ItemFingerprint ItemFingerprint::compute(const ItemStackData& item) noexcept {
    if (item.isEmpty()) return {};

    uint64_t idHash = kFnvOffset;
    hashString(idHash, item.itemId);
    hashBytes(idHash, &item.auxValue, sizeof(item.auxValue));
    hashString(idHash, item.customName);
    hashString(idHash, item.blockVariantKey);
    hashString(idHash, item.extraDataKey);
    hashBytes(idHash, &item.fireworkFlightDuration, sizeof(item.fireworkFlightDuration));
    hashString(idHash, item.potion.primaryEffect);
    hashBytes(idHash, &item.potion.amplifier, sizeof(item.potion.amplifier));
    hashBytes(idHash, &item.potion.form, sizeof(item.potion.form));
    hashString(idHash, item.bucket.fluidType);
    hashString(idHash, item.bucket.mobType);
    hashString(idHash, item.bucket.contentData);
    hashString(idHash, item.shulkerDataHash);

    // Sort enchantments by (id, level) for deterministic fingerprint
    std::vector<Enchantment> sortedEnch = item.enchantments;
    std::sort(sortedEnch.begin(), sortedEnch.end(), [](const Enchantment& a, const Enchantment& b) {
        if (a.id != b.id) return static_cast<int16_t>(a.id) < static_cast<int16_t>(b.id);
        return a.level < b.level;
    });
    for (const auto& e : sortedEnch) {
        int16_t rawId = static_cast<int16_t>(e.id);
        hashBytes(idHash, &rawId, sizeof(rawId));
        hashBytes(idHash, &e.level, sizeof(e.level));
    }

    uint64_t stHash = idHash;
    hashBytes(stHash, &item.damage, sizeof(item.damage));
    hashBytes(stHash, &item.count, sizeof(item.count));

    return ItemFingerprint{idHash, stHash};
}

} // namespace smartinv::inventory
