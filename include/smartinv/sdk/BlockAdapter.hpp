#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace smartinv::sdk {

struct BlockContext {
    std::string blockId;
    std::vector<std::string> blockTags;
    float hardness = 1.0f;
    bool unbreakable = false;
    bool instantBreak = false;
    bool requiresToolForDrops = false;
    int requiredHarvestTier = 0; // 0=none, 1=wood/gold, 2=stone, 3=iron, 4=diamond
    bool affectedByFortune = false;
    bool affectedBySilkTouch = false;
    bool isWithinReach = true;
    bool isProtected = false;

    // Optional native destroy speed override when runtime provides it (>0 means valid)
    float nativeDestroySpeedOverride = -1.0f;
};

class BlockAdapter {
public:
    static std::string normalizeBlockId(std::string_view raw);
    static BlockContext inferFromBlockId(std::string_view rawBlockId);
};

} // namespace smartinv::sdk
