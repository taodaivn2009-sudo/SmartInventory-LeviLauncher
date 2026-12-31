#pragma once

#include "smartinv/inventory/ItemTypes.hpp"
#include "smartinv/sdk/BlockAdapter.hpp"

#include <unordered_map>

namespace smartinv::modules::autotool {

enum class PreferredToolKind : uint8_t {
    None = 0, // No tool needed (flowers, torches, instant-break, etc.)
    Pickaxe,
    Shovel,
    Axe,
    Hoe,
    Shears,
    Sword,
    Unbreakable,
};

struct BlockToolPreference {
    PreferredToolKind primary = PreferredToolKind::None;
    PreferredToolKind secondary = PreferredToolKind::None; // e.g. Cobweb: Sword or Shears; Leaves: Shears or Hoe
    bool requiresToolForDrops = false;
    int requiredHarvestTier = 0; // 0=any, 1=wood/gold, 2=stone, 3=iron, 4=diamond
    bool fortuneApplicable = false;
    bool silkTouchApplicable = false;
    bool shearsForIntactHarvest = false;
    bool unbreakable = false;
    bool instantBreak = false;
};

class BlockClassifier {
public:
    [[nodiscard]] BlockToolPreference classify(const sdk::BlockContext& block);
    void clearCache();

private:
    [[nodiscard]] static BlockToolPreference classifyUncached(const sdk::BlockContext& block);
    std::unordered_map<std::string, BlockToolPreference> mCache;
};

} // namespace smartinv::modules::autotool
