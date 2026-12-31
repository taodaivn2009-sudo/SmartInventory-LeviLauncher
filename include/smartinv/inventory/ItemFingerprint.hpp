#pragma once

#include "smartinv/inventory/ItemTypes.hpp"

#include <cstdint>

namespace smartinv::inventory {

// Deterministic identity hash of an ItemStack (excluding stack count and optional damage)
// Used for Tool Save suppression and verifying slot identity without relying only on item_id.
struct ItemFingerprint {
    uint64_t identityHash = 0; // itemId + aux + customName + enchants + extraData
    uint64_t stateHash = 0;    // identityHash + damage + count

    bool operator==(const ItemFingerprint&) const = default;

    [[nodiscard]] bool sameItemIgnoringCountAndDamage(const ItemFingerprint& other) const noexcept {
        return identityHash != 0 && identityHash == other.identityHash;
    }

    [[nodiscard]] static ItemFingerprint compute(const ItemStackData& item) noexcept;
};

} // namespace smartinv::inventory
