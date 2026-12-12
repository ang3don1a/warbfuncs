#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wb {

struct ModuleInfo {
    bool loaded = false;
    std::string moduleName;
    std::string moduleDir;

    // factions
    int facPlayerFaction = -1;
    int facPlayerSupporters = -1;
    int kingdomFirst = -1;
    int kingdomLast = -1;
    int totalFactions = 0;

    // troops
    int companionFirst = -1;
    int companionLast = -1;
    int lordFirst = -1;
    int lordLast = -1;
    int ladyFirst = -1;
    int ladyLast = -1;
    int manhunterTroopNo = -1;

    // centers (static towns/castles/villages from parties.txt)
    int centerFirst = -1;
    int centerLast = -1;
    std::vector<uint8_t> centerMask;

    bool HasCenter(int id) const {
        return loaded && id >= 0 && static_cast<size_t>(id) < centerMask.size() && centerMask[id] != 0;
    }

    // mission template classification flags
    enum MstFlags : uint8_t {
        kMstCombat    = 1 << 0,
        kMstFootOnly  = 1 << 1,
        kMstSiege     = 1 << 2,
        kMstArena     = 1 << 3,
        kMstSoloHero  = 1 << 4, // no army reinforcements (arena/duel/ambush/alley/prison break)
        kMstPeaceful  = 1 << 5,
    };
    std::vector<uint8_t> mstFlags;
};

namespace ModuleData {

// works outside the game too. missing ids stay at -1.
ModuleInfo ReadDirectory(const std::string& path);
const ModuleInfo& Get();
bool Reload();
void Reset();

bool IsCombatTemplate(int mst);
bool IsFootOnlyTemplate(int mst);
bool IsSiegeTemplate(int mst);
bool IsArenaTemplate(int mst);
bool IsSoloHeroTemplate(int mst);
bool IsCenterPartyNo(int partyNo);

} // namespace ModuleData
} // namespace wb
