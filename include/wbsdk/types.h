#pragma once

#include "wbsdk/addresses.h"
#include <cstddef>
#include <cstdint>

namespace wb {

// DirectInput key codes used by Warband's input_manager
constexpr int kDikTab   = 0x0F;
constexpr int kDikP     = 0x19;
constexpr int kDikJ     = 0x24;
constexpr int kDikSpace = 0x39;
constexpr int kDikF7    = 0x41;
constexpr int kDikF8    = 0x42;
constexpr int kDikPause = 0xC5;

enum class GameWindowType : int {
    YesNo             = 0,
    Selection         = 1,
    Starting          = 2,
    Loading           = 3,
    Initial           = 4,
    Escape            = 5,
    Map               = 6,
    Inventory         = 7,
    Party             = 8,
    Quests            = 9,
    Tactical          = 10,
    Character         = 11,
    Conversation      = 12,
    Options           = 13,
    GraphicsOptions   = 14,
    Controls          = 15,
    LoadSave          = 16,
    TerrainGen        = 17,
    Menu              = 18,
    Stats             = 19,
    GameLog           = 20,
    Notes             = 21,
    Presentation      = 22,
    Credits           = 23,
    QuitAds           = 24,
    Profile           = 25,
    MultiplayerClient = 26,
    MultiplayerServer = 27,
    BannerSelection   = 28,
    QuickBattle       = 29,
    Group             = 30,
    FaceGen           = 31,
};

inline const char* WindowTypeName(int t) {
    switch (static_cast<GameWindowType>(t)) {
        case GameWindowType::YesNo:             return "YesNo";
        case GameWindowType::Selection:         return "Selection";
        case GameWindowType::Starting:          return "Starting";
        case GameWindowType::Loading:           return "Loading";
        case GameWindowType::Initial:           return "Initial";
        case GameWindowType::Escape:            return "Escape";
        case GameWindowType::Map:               return "Map";
        case GameWindowType::Inventory:         return "Inventory";
        case GameWindowType::Party:             return "Party";
        case GameWindowType::Quests:            return "Quests";
        case GameWindowType::Tactical:          return "Tactical";
        case GameWindowType::Character:         return "Character";
        case GameWindowType::Conversation:      return "Conversation";
        case GameWindowType::Options:           return "Options";
        case GameWindowType::GraphicsOptions:   return "GraphicsOptions";
        case GameWindowType::Controls:          return "Controls";
        case GameWindowType::LoadSave:          return "LoadSave";
        case GameWindowType::TerrainGen:        return "TerrainGen";
        case GameWindowType::Menu:              return "Menu";
        case GameWindowType::Stats:             return "Stats";
        case GameWindowType::GameLog:           return "GameLog";
        case GameWindowType::Notes:             return "Notes";
        case GameWindowType::Presentation:      return "Presentation";
        case GameWindowType::Credits:           return "Credits";
        case GameWindowType::QuitAds:           return "QuitAds";
        case GameWindowType::Profile:           return "Profile";
        case GameWindowType::MultiplayerClient: return "MultiplayerClient";
        case GameWindowType::MultiplayerServer: return "MultiplayerServer";
        case GameWindowType::BannerSelection:   return "BannerSelection";
        case GameWindowType::QuickBattle:       return "QuickBattle";
        case GameWindowType::Group:             return "Group";
        case GameWindowType::FaceGen:           return "FaceGen";
        default:                                return "Unknown";
    }
}

struct RglString {
    int32_t  cursor;
    char*    buffer;
    uint32_t buffer_length;
    uint32_t str_length;
    char     static_buffer[128];

    const char* CStr() const {
        if (buffer != nullptr) return buffer;
        return static_buffer;
    }
};
static_assert(sizeof(RglString) == 0x90, "RglString size must be 0x90 bytes");

// let the engine free its own strings
class ScopedRglString {
public:
    explicit ScopedRglString(const char* text) {
        using CtorFn = void(__attribute__((thiscall))*)(RglString*, const char*);
        reinterpret_cast<CtorFn>(addr::kRglStringCtorCstr)(&str_, text ? text : "");
    }
    ~ScopedRglString() {
        using DtorFn = void(__attribute__((thiscall))*)(RglString*);
        reinterpret_cast<DtorFn>(addr::kRglStringDtor)(&str_);
    }
    ScopedRglString(const ScopedRglString&) = delete;
    ScopedRglString& operator=(const ScopedRglString&) = delete;

    const RglString* Ptr() const { return &str_; }

private:
    RglString str_{};
};

// Typed field helpers over raw engine objects
template <typename T>
inline T& Field(void* base, uintptr_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(base) + offset);
}

template <typename T>
inline const T& Field(const void* base, uintptr_t offset) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const uint8_t*>(base) + offset);
}

struct Game;
struct Party;
struct MapEvent;
struct Mission;
struct Agent;

inline Game* GetCurGame() {
    return *reinterpret_cast<Game**>(addr::kCurGamePtr);
}

inline Mission* GetCurMission() {
    return *reinterpret_cast<Mission**>(addr::kCurMissionPtr);
}

inline void SetBattleSizeOverride(float battleSize) {
    float* bs = reinterpret_cast<float*>(addr::kConfigManager + addr::config_off::kBattleSize);
    if (bs && *bs < battleSize) {
        *bs = battleSize;
    }
}

inline float GetBattleSize() {
    return *reinterpret_cast<const float*>(addr::kConfigManager + addr::config_off::kBattleSize);
}

inline int MissionGetAgentsSize(const Mission* m) {
    if (!m) return 0;
    return Field<int>(m, addr::mission_off::kAgentsSize);
}

inline Agent* MissionGetAgent(Mission* m, int agentNo) {
    if (!m || agentNo < 0 || agentNo >= MissionGetAgentsSize(m)) return nullptr;
    using Fn = Agent*(__attribute__((thiscall))*)(void*, int);
    void* vec = reinterpret_cast<uint8_t*>(m) + addr::mission_off::kAgentsVec;
    Agent* a = reinterpret_cast<Fn>(addr::kMissionAgentsAt)(vec, agentNo);
    if (!a || Field<int>(a, addr::agent_off::kValid) == 0) return nullptr;
    return a;
}

inline int MissionGetObjectsSize(const Mission* m) {
    if (!m) return 0;
    return Field<int>(m, addr::mission_off::kMissionObjectsSize);
}

inline uint8_t* MissionGetObject(Mission* m, int objNo) {
    if (!m || objNo < 0 || objNo >= MissionGetObjectsSize(m)) return nullptr;
    auto** chunks = Field<uint8_t**>(m, addr::mission_off::kMissionObjectsData);
    if (!chunks) return nullptr;
    uint8_t* chunk = chunks[objNo >> 4];
    if (!chunk) return nullptr;
    uint8_t* obj = chunk + static_cast<size_t>(objNo & 0xF) * addr::mission_obj_off::kStride;
    if (Field<int>(obj, addr::mission_obj_off::kValid) == 0) return nullptr;
    return obj;
}

inline void MissionObjectSetMatrixNative(uint8_t* obj, const float mat16[16]) {
    if (!obj || !mat16) return;
    float* dst = reinterpret_cast<float*>(obj + addr::mission_obj_off::kPosition);
    for (int i = 0; i < 16; ++i) dst[i] = mat16[i];
    void* ent = Field<void*>(obj, addr::mission_obj_off::kEntityPtr);
    if (!ent) return;
    auto** vtbl = *reinterpret_cast<void***>(ent);
    if (vtbl && vtbl[0x64 / 4]) {
        using SetPosFn = void(__attribute__((thiscall))*)(void*, const float*, const float*);
        const float* scale = reinterpret_cast<const float*>(obj + addr::mission_obj_off::kScale);
        reinterpret_cast<SetPosFn>(vtbl[0x64 / 4])(ent, dst, scale);
    }
}

inline void GameSetSpawnPosition(Game* game, float x, float y, float z, float yawRad) {
    if (!game) return;
    float* mat = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(game) + addr::game_off::kSpawnPositionMatrix);
    float tmp[12]{};
    using IdFn = float*(__cdecl*)(float*);
    float* src = reinterpret_cast<IdFn>(addr::kRglOrientIdentity)(tmp);
    for (int i = 0; i < 12; ++i) mat[i] = src[i];
    using RotZFn = void(__attribute__((thiscall))*)(float*, const float*);
    reinterpret_cast<RotZFn>(addr::kRglOrientRotateZ)(mat, &yawRad);
    mat[12] = x;
    mat[13] = y;
    mat[14] = z;
    mat[15] = 0.0f;
}

inline uint8_t* GetTroop(Game* game, int troopNo);

inline int MissionSpawnAgentAt(Game* game, Mission* m, int troopNo, float x, float y, float z, float yawRad,
                               int teamNo = -1, int partyNo = 0) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!m || !trp) return -1;
    GameSetSpawnPosition(game, x, y, z, yawRad);

    // party -1 trips opcode 1671 in lead_charge. party 0 is the player.
    uint64_t trpFlags = Field<uint64_t>(trp, addr::troop_off::kFlags);
    int skinNo = static_cast<int>(trpFlags & 0xFull);
    bool isHero = (trpFlags & 0x10ull) != 0; // tf_hero
    int overrideItems[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    int flagZero = 0;
    int dna = -1; // leave this at -1 or the game rolls a new face
    if (!isHero) {
        static uint32_t s_rng = 0x12345678u;
        s_rng = s_rng * 214013u + 2531011u;
        dna = static_cast<int>((s_rng >> 16) & 0x7FFFu);
    }

    const float* mat = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(game) + addr::game_off::kSpawnPositionMatrix);
    using AddAgentFn = int(__attribute__((thiscall))*)(
        Mission*, const float*, int, int, int, int, int, const int*, int, const int*,
        int, int, int, const int*, int, int);
    return reinterpret_cast<AddAgentFn>(addr::kMissionAddAgent)(
        m, mat, teamNo, troopNo, partyNo, -1, 0, overrideItems, dna, &skinNo,
        0, 0, 0, &flagZero, -1, -1);
}

inline bool AgentIsAliveAndHasEntity(const Agent* a) {
    if (!a) return false;
    if (Field<int>(a, addr::agent_off::kValid) == 0) return false;
    if (Field<int>(a, addr::agent_off::kStatus) != 1) return false;
    if (Field<int>(a, addr::agent_off::kFadeOutStatus) != 2) return false;
    if (Field<void*>(a, addr::agent_off::kEntityPtr) == nullptr) return false;
    return true;
}

#pragma pack(push, 4)
struct AgentBlow {
    uint32_t flags = 0;            // +0x00 (0x20 = abf_silent)
    int32_t  agentNo = -1;         // +0x04 (attacker agent no, or -1)
    float    position[4]{};        // +0x08
    float    direction[4]{0.0f, 1.0f, 0.0f, 0.0f}; // +0x18
    float    rotation[4]{};        // +0x28
    int32_t  hitBoneNo = 0;        // +0x38
    int32_t  rearHorse = 0;        // +0x3C
    float    rawDamage = 0.0f;     // +0x40
    float    inflictedDamage = 0.0f; // +0x44
    int32_t  soakedDamage = 0;     // +0x48
    int32_t  damageType = 0;       // +0x4C (0=cut, 1=pierce, 2=blunt)
    int32_t  itemNo = -1;          // +0x50
    int32_t  itemFlags = 0;        // +0x54
    void*    missile = nullptr;    // +0x58
    uint8_t  ranged = 0;           // +0x5C
    uint8_t  strongStrike = 0;     // +0x5D
    uint8_t  noInterrupt = 0;      // +0x5E
    uint8_t  pad5F = 0;            // +0x5F
    float    missileRotation[4]{}; // +0x60
    float    missilePosition[4]{}; // +0x70
    int32_t  weaponClass = 0;      // +0x80
};
#pragma pack(pop)
static_assert(sizeof(AgentBlow) == 0x84, "wb::AgentBlow must match 0x21 dwords in 0x004B74D0");

static_assert(offsetof(AgentBlow, flags) == addr::blow_off::kFlags);
static_assert(offsetof(AgentBlow, agentNo) == addr::blow_off::kOwnerNo);
static_assert(offsetof(AgentBlow, position) == addr::blow_off::kPosition);
static_assert(offsetof(AgentBlow, direction) == addr::blow_off::kDirection);
static_assert(offsetof(AgentBlow, rawDamage) == addr::blow_off::kRawDamage);
static_assert(offsetof(AgentBlow, inflictedDamage) == addr::blow_off::kDamage);
static_assert(offsetof(AgentBlow, soakedDamage) == addr::blow_off::kSoakedDamage);
static_assert(offsetof(AgentBlow, damageType) == addr::blow_off::kDamageType);
static_assert(offsetof(AgentBlow, itemNo) == addr::blow_off::kItemNo);
static_assert(offsetof(AgentBlow, ranged) == addr::blow_off::kIsMissile);

// keep callTrigger off here or the damage hook calls itself
inline void AgentDeliverDamageNative(Agent* a, int attackerAgentNo, float dmg,
                                     int damageType = 0, int weaponItemNo = -1, bool silent = false) {
    if (!AgentIsAliveAndHasEntity(a) || dmg <= 0.0f) return;
    AgentBlow blow{};
    blow.flags           = silent ? 0x20u : 0u;
    blow.agentNo         = attackerAgentNo;
    const float* p       = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(a) + addr::agent_off::kPosition);
    blow.position[0]     = p[0];
    blow.position[1]     = p[1];
    blow.position[2]     = p[2] + 1.0f;
    blow.rawDamage       = dmg;
    blow.inflictedDamage = dmg;
    blow.damageType      = damageType;
    blow.itemNo          = weaponItemNo;
    uint8_t callTrigger  = 0;
    using DeliverFn = void(__attribute__((thiscall))*)(Agent*, AgentBlow*, uint8_t*);
    reinterpret_cast<DeliverFn>(addr::kAgentReceiveBlow)(a, &blow, &callTrigger);
    using ProcessBlowFn = void(__attribute__((thiscall))*)(Agent*, float);
    reinterpret_cast<ProcessBlowFn>(addr::kAgentCheckDeath)(a, 0.0f);
}

inline void AgentSetMovementDirFNative(Agent* a, float yawRad) {
    if (!AgentIsAliveAndHasEntity(a)) return;
    using SetYawFn = void(__attribute__((thiscall))*)(Agent*, const float*);
    reinterpret_cast<SetYawFn>(addr::kAgentSetMovementDirF)(a, &yawRad);
}

inline void AgentSetTransformNative(Agent* a, float x, float y, float z, float yawRad) {
    // the engine still expects an entity here. faded agents can lose theirs.
    if (!AgentIsAliveAndHasEntity(a)) return;
    float* pos = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(a) + addr::agent_off::kPosition);
    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    pos[3] = 0.0f;
    AgentSetMovementDirFNative(a, yawRad);
    using PhysFn = void(__attribute__((thiscall))*)(Agent*, int);
    reinterpret_cast<PhysFn>(addr::kAgentUpdatePhysPos)(a, 0);
}

inline void AgentSetAnimationNative(Agent* a, int channel, int animNo) {
    // -1 clears the upper body on channel 1. channel 0 needs a valid animation.
    if (!AgentIsAliveAndHasEntity(a) || channel < 0 || channel > 1) return;
    if (channel == 0 && animNo < 0) return;
    if (channel == 1 && animNo < -1) return;
    using Fn = void(__attribute__((thiscall))*)(Agent*, const int*, const int*);
    reinterpret_cast<Fn>(addr::kAgentSetAnimation)(a, &channel, &animNo);
}

inline int AgentGetTeamNative(Agent* a) {
    if (!a) return 0;
    using Fn = int(__attribute__((thiscall))*)(Agent*);
    return reinterpret_cast<Fn>(addr::kAgentGetTeam)(a);
}

inline void AgentSetTeamNative(Agent* a, int teamNo) {
    if (!a) return;
    using Fn = void(__attribute__((thiscall))*)(Agent*, const int*);
    reinterpret_cast<Fn>(addr::kAgentSetTeam)(a, &teamNo);
}

inline int AgentGetWieldedSlot(const Agent* a, int hand) {
    if (!a || hand < 0 || hand > 1) return -1;
    const int* arr = reinterpret_cast<const int*>(reinterpret_cast<const uint8_t*>(a) + addr::agent_off::kWieldedItems);
    return arr[hand];
}

// the hand slots can differ from the inventory order. 0 is right, 1 is left.
inline int AgentGetWieldedItemNo(const Agent* a, int hand) {
    int slot = AgentGetWieldedSlot(a, hand);
    if (!a || slot < 0 || slot >= 4) return -1;
    const int32_t* itemSlot = reinterpret_cast<const int32_t*>(
        reinterpret_cast<const uint8_t*>(a) + addr::agent_off::kItems + static_cast<size_t>(slot) * 8u);
    return itemSlot[0];
}

inline int AgentFindWeaponSlotByItemNo(const Agent* a, int itemNo) {
    if (!a || itemNo < 0) return -1;
    const uint8_t* base = reinterpret_cast<const uint8_t*>(a) + addr::agent_off::kItems;
    for (int s = 0; s < 4; ++s) {
        int32_t id = *reinterpret_cast<const int32_t*>(base + static_cast<size_t>(s) * 8u);
        if (id == itemNo) return s;
    }
    return -1;
}

inline void AgentSetWieldedSlotNative(Agent* a, int hand, int slotIdx) {
    if (!a || hand < 0 || hand > 1) return;
    using Fn = void(__attribute__((thiscall))*)(Agent*, const int*, const int*);
    reinterpret_cast<Fn>(addr::kAgentSetWieldedSlot)(a, &hand, &slotIdx);
}

inline void AgentSyncEquippedWeaponMeshes(Agent* a, int hand, int slotIdx) {
    if (!AgentIsAliveAndHasEntity(a) || hand < 0 || hand > 1) return;
    // keep both slots in sync or the agent keeps drawing the same item
    int* equippedArr = reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(a) + addr::agent_off::kWieldedEquippedItems);
    equippedArr[hand] = slotIdx;
    using VoidAgentFn = void(__attribute__((thiscall))*)(Agent*);
    reinterpret_cast<VoidAgentFn>(addr::kAgentUpdateWeapons)(a);
    reinterpret_cast<VoidAgentFn>(addr::kAgentUpdateMetaMesh)(a);
}

// same sequence as agent_fade_out (1749)
inline void AgentFadeOutNative(Agent* a) {
    if (!a) return;
    if (Field<int>(a, addr::agent_off::kFadeOutStatus) != 2) return;
    Field<int>(a, addr::agent_off::kFadeOutFlag) = 1;
    Field<int>(a, addr::agent_off::kFadeOutStatus) = 3;
    using TimerFn = void(__attribute__((thiscall))*)(void*);
    using AgentFn = void(__attribute__((thiscall))*)(Agent*);
    reinterpret_cast<TimerFn>(addr::kAgentFadeTimerUpdate)(
        reinterpret_cast<uint8_t*>(a) + addr::agent_off::kFadeOutTimer);
    reinterpret_cast<AgentFn>(addr::kAgentFadeStopSound)(a);
    reinterpret_cast<AgentFn>(addr::kAgentFadeCleanup)(a);
}

inline void GameRemoveParty(Game* game, int partyNo) {
    if (!game || partyNo < 0) return;
    using Fn = void(__attribute__((thiscall))*)(Game*, int);
    reinterpret_cast<Fn>(addr::kGameRemoveParty)(game, partyNo);
}

inline int GameGetMapEventsSize(const Game* game) {
    if (!game) return 0;
    return Field<int>(game, addr::game_off::kMapEventsSize);
}

inline MapEvent* GameGetMapEvent(Game* game, int eventNo) {
    if (!game || eventNo < 0 || eventNo >= GameGetMapEventsSize(game)) return nullptr;
    auto** chunks = Field<uint8_t**>(game, addr::game_off::kMapEventsData);
    if (!chunks) return nullptr;
    uint8_t* chunk = chunks[eventNo >> 4];
    if (!chunk) return nullptr;
    auto* ev = reinterpret_cast<MapEvent*>(chunk + static_cast<size_t>(eventNo & 0xF) * addr::map_event_off::kStride);
    if (Field<int>(ev, addr::map_event_off::kValid) == 0) return nullptr;
    return ev;
}

inline int GameCreateMapEvent(Game* game, float posX, float posY, int attackerPartyNo, int defenderPartyNo) {
    if (!game || attackerPartyNo < 0 || defenderPartyNo < 0) return -1;
    float pos[2] = {posX, posY};
    using Fn = int(__attribute__((thiscall))*)(Game*, const float*, int, int);
    return reinterpret_cast<Fn>(addr::kGameCreateMapEvent)(game, pos, attackerPartyNo, defenderPartyNo);
}

inline void GameRefreshMapEventEntity(Game* game, int eventNo) {
    if (!game || eventNo < 0 || eventNo >= GameGetMapEventsSize(game)) return;
    MapEvent* ev = GameGetMapEvent(game, eventNo);
    if (!ev) return;
    if (void* ent = Field<void*>(ev, addr::map_event_off::kEntityPtr)) {
        if (void* scene = *reinterpret_cast<void**>(addr::kMetaMissionScenePtr)) {
            int entNo = Field<int>(ent, 0x08);
            using RemEntFn = void(__attribute__((thiscall))*)(void*, int);
            reinterpret_cast<RemEntFn>(addr::kSceneRemoveEntity)(scene, entNo);
        }
        Field<void*>(ev, addr::map_event_off::kEntityPtr) = nullptr;
    }
    using CreateEntFn = void(__attribute__((thiscall))*)(Game*, int);
    reinterpret_cast<CreateEntFn>(addr::kGameCreateMapEvEnt)(game, eventNo);
}

inline void GameRemoveMapEvent(Game* game, int eventNo) {
    if (!game || eventNo < 0 || eventNo >= GameGetMapEventsSize(game)) return;
    MapEvent* ev = GameGetMapEvent(game, eventNo);
    if (!ev) return;
    // remove the crossed swords before freeing the map event
    if (void* ent = Field<void*>(ev, addr::map_event_off::kEntityPtr)) {
        if (void* scene = *reinterpret_cast<void**>(addr::kMetaMissionScenePtr)) {
            int entNo = Field<int>(ent, 0x08);
            using RemEntFn = void(__attribute__((thiscall))*)(void*, int);
            reinterpret_cast<RemEntFn>(addr::kSceneRemoveEntity)(scene, entNo);
        }
        Field<void*>(ev, addr::map_event_off::kEntityPtr) = nullptr;
    }
    using Fn = void(__attribute__((thiscall))*)(void*, int);
    void* vec = reinterpret_cast<uint8_t*>(game) + addr::game_off::kMapEventsVec;
    reinterpret_cast<Fn>(addr::kMapEventsRemove)(vec, eventNo);
}

inline void PartyLeaveCurBattle(Party* party) {
    if (!party) return;
    using Fn = void(__attribute__((thiscall))*)(Party*);
    reinterpret_cast<Fn>(addr::kPartyLeaveCurBattle)(party);
}

inline int SlotMgrCount(const void* slotMgr) {
    if (!slotMgr) return 0;
    const int64_t* first = Field<const int64_t*>(slotMgr, 4);
    const int64_t* last  = Field<const int64_t*>(slotMgr, 8);
    if (!first || !last || last < first) return 0;
    return static_cast<int>(last - first);
}

inline int64_t SlotMgrGet(const void* slotMgr, int slot) {
    if (!slotMgr || slot < 0) return 0;
    const int64_t* first = Field<const int64_t*>(slotMgr, 4);
    const int64_t* last  = Field<const int64_t*>(slotMgr, 8);
    if (!first || !last || slot >= (last - first)) return 0;
    return first[slot];
}

inline void SlotMgrSet(void* slotMgr, int slot, int64_t val) {
    if (!slotMgr || slot < 0) return;
    int newSize = slot + 1;
    using ResizeFn = void(__attribute__((thiscall))*)(void*, const int*);
    reinterpret_cast<ResizeFn>(addr::kSlotMgrResize)(slotMgr, &newSize);
    int64_t* first = Field<int64_t*>(slotMgr, 4);
    int64_t* last  = Field<int64_t*>(slotMgr, 8);
    if (first && last && slot < (last - first)) {
        first[slot] = val;
    }
}

inline int PartyGetSlotCount(const Party* party) {
    if (!party) return 0;
    const int64_t* first = Field<const int64_t*>(party, addr::party_off::kSlotsMgr + 4);
    const int64_t* last  = Field<const int64_t*>(party, addr::party_off::kSlotsMgr + 8);
    if (!first || !last || last < first) return 0;
    return static_cast<int>(last - first);
}

inline int64_t PartyGetSlot(const Party* party, int slot) {
    if (!party || slot < 0) return 0;
    const int64_t* first = Field<const int64_t*>(party, addr::party_off::kSlotsMgr + 4);
    const int64_t* last  = Field<const int64_t*>(party, addr::party_off::kSlotsMgr + 8);
    if (!first || !last || slot >= (last - first)) return 0;
    return first[slot];
}

inline void PartySetSlot(Party* party, int slot, int64_t val) {
    if (!party || slot < 0) return;
    int newSize = slot + 1;
    using ResizeFn = void(__attribute__((thiscall))*)(void*, const int*);
    reinterpret_cast<ResizeFn>(addr::kSlotMgrResize)(
        reinterpret_cast<uint8_t*>(party) + addr::party_off::kSlotsMgr, &newSize);
    int64_t* first = Field<int64_t*>(party, addr::party_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(party, addr::party_off::kSlotsMgr + 8);
    if (first && last && slot < (last - first)) {
        first[slot] = val;
    }
}

inline void MissionFinishNative(Mission* m, int delay = 0) {
    if (!m) return;
    using Fn = void(__attribute__((thiscall))*)(Mission*, int);
    reinterpret_cast<Fn>(addr::kMissionFinish)(m, delay);
}

inline void* GetMetaMissionScene() {
    return *reinterpret_cast<void**>(addr::kMetaMissionScenePtr);
}

inline float GetFrameDt() {
    return *reinterpret_cast<float*>(addr::kFrameDeltaTime);
}

inline bool IsTyping() {
    return *reinterpret_cast<uint8_t*>(addr::kWindowManagerTyping) != 0;
}

inline bool IsKeyDown(int dik) {
    if (dik < 0 || dik >= 256) return false;
    return reinterpret_cast<int*>(addr::kKeysDownArray)[dik] != 0;
}

inline bool IsKeyJustPressed(int dik) {
    if (dik < 0 || dik >= 256) return false;
    const int* cur  = reinterpret_cast<const int*>(addr::kKeysDownArray);
    const int* prev = reinterpret_cast<const int*>(addr::kPrevKeysDownArray);
    return cur[dik] != 0 && prev[dik] == 0;
}

inline int GetTopWindowType() {
    uint32_t sz = *reinterpret_cast<uint32_t*>(addr::kOpenWindowsSize);
    if (sz == 0 || sz > 64) return -1;
    using BackFn = int*(__attribute__((thiscall))*)(void*);
    int* topPtr = reinterpret_cast<BackFn>(addr::kOpenWindowsBack)(reinterpret_cast<void*>(addr::kOpenWindowsDeque));
    return topPtr ? *topPtr : -1;
}

// opening notes doesn't end the fight. check the whole window stack.
inline bool IsWindowOpen(GameWindowType target) {
    const auto* deq = reinterpret_cast<const uint8_t*>(addr::kOpenWindowsDeque);
    uint32_t mySize = *reinterpret_cast<const uint32_t*>(deq + 0x1C);
    if (mySize == 0 || mySize > 64) return false;
    uint32_t myOff  = *reinterpret_cast<const uint32_t*>(deq + 0x18);
    void* proxy     = *reinterpret_cast<void* const*>(deq + 0x00);
    if (!proxy) return false;
    const auto* cont = *reinterpret_cast<const uint8_t* const*>(proxy);
    if (!cont) return false;
    int* const* map  = *reinterpret_cast<int* const* const*>(cont + 0x10);
    uint32_t mapSize = *reinterpret_cast<const uint32_t*>(cont + 0x14);
    if (!map || mapSize == 0) return false;
    int wanted = static_cast<int>(target);
    for (uint32_t i = 0; i < mySize; ++i) {
        uint32_t idx = myOff + i;
        uint32_t blk = idx >> 2;
        if (blk >= mapSize) blk %= mapSize;
        int* blockPtr = map[blk];
        if (blockPtr && blockPtr[idx & 3] == wanted) return true;
    }
    return false;
}

inline double GetCampaignHours(const Game* game) {
    if (!game) return 0.0;
    int timerNo = Field<int>(game, addr::game_off::kDateTimerNo);
    int64_t startVal = Field<int64_t>(game, addr::game_off::kDateStartVal);
    const int64_t* timers = reinterpret_cast<const int64_t*>(addr::kTimersArray);
    double scale = *reinterpret_cast<const double*>(addr::kTimerScaleDouble);
    if (timerNo < 0 || timerNo >= 8 || scale <= 0.0) return 0.0;
    int64_t diff = timers[timerNo] - startVal;
    return static_cast<double>(diff) / scale;
}

inline void DisplayHudMessage(const char* text, uint32_t color = 0xFF66FFAAu) {
    ScopedRglString s(text);
    using DisplayFn = void(__cdecl*)(const RglString*, const uint32_t*);
    reinterpret_cast<DisplayFn>(addr::kDisplayMessage)(s.Ptr(), &color);
}

// Party hash_vector native accessors
inline void* GetPartiesContainer(Game* game) {
    return reinterpret_cast<uint8_t*>(game) + addr::game_off::kPartiesHashVec;
}

inline uint32_t GetPartiesNumCreated(const Game* game) {
    return Field<uint32_t>(game, addr::game_off::kPartiesNumCreated);
}

inline int PartiesFirstValid(Game* game) {
    using Fn = int(__attribute__((thiscall))*)(void*);
    return reinterpret_cast<Fn>(addr::kPartiesFirstValid)(GetPartiesContainer(game));
}

inline void PartiesNextValid(Game* game, int* id) {
    using Fn = void(__attribute__((thiscall))*)(void*, int*);
    reinterpret_cast<Fn>(addr::kPartiesNextValid)(GetPartiesContainer(game), id);
}

inline Party* PartiesAt(Game* game, int id) {
    using Fn = Party*(__attribute__((thiscall))*)(void*, int);
    return reinterpret_cast<Fn>(addr::kPartiesAt)(GetPartiesContainer(game), id);
}

inline Party* FindActiveParty(Game* game, int id) {
    if (!game || id < 0 || static_cast<uint32_t>(id) >= GetPartiesNumCreated(game)) return nullptr;
    using FindRawIndexFn = int(__attribute__((thiscall))*)(void*, int);
    const auto findRawIndex = reinterpret_cast<FindRawIndexFn>(addr::kPartiesFindRawIndex);
    // party ids have gaps. PartiesAt assumes the entry exists.
    if (findRawIndex(GetPartiesContainer(game), id) < 0) return nullptr;
    Party* party = PartiesAt(game, id);
    return Field<int>(party, addr::party_off::kValid) == 1 ? party : nullptr;
}

inline int SpawnParty(Game* game, float x, float y, int templateNo, float radius) {
    using Fn = int(__attribute__((thiscall))*)(Game*, float, float, int, float);
    return reinterpret_cast<Fn>(addr::kGameSpawnParty)(game, x, y, templateNo, radius);
}

inline int PartyAddMembers(Game* game, int partyNo, int troopNo, int count, int flags = 0) {
    using Fn = int(__attribute__((thiscall))*)(Game*, int, int, int, int);
    return reinterpret_cast<Fn>(addr::kGamePartyAddMembers)(game, partyNo, troopNo, count, flags);
}

inline void GameAttachPartyToParty(Game* game, int partyNo, int targetPartyNo) {
    if (!game || partyNo < 0 || targetPartyNo < 0 || partyNo == targetPartyNo) return;
    using Fn = void(__attribute__((thiscall))*)(Game*, int, int);
    reinterpret_cast<Fn>(addr::kGameAttachParty)(game, partyNo, targetPartyNo);
}

inline void GameDetachParty(Game* game, int partyNo) {
    if (!game || partyNo < 0) return;
    using Fn = void(__attribute__((thiscall))*)(Game*, int);
    reinterpret_cast<Fn>(addr::kGameDetachParty)(game, partyNo);
}

inline int PartyGetAttachedCount(const Party* party) {
    if (!party) return 0;
    const int* first = Field<const int*>(party, addr::party_off::kAttachedPartiesVec + 4);
    const int* last  = Field<const int*>(party, addr::party_off::kAttachedPartiesVec + 8);
    if (!first || !last || last < first) return 0;
    return static_cast<int>(last - first);
}

inline int PartyGetAttachedNo(const Party* party, int idx) {
    if (!party || idx < 0) return -1;
    const int* first = Field<const int*>(party, addr::party_off::kAttachedPartiesVec + 4);
    const int* last  = Field<const int*>(party, addr::party_off::kAttachedPartiesVec + 8);
    if (!first || !last || idx >= (last - first)) return -1;
    return first[idx];
}

inline void PartySetName(Party* party, const char* name) {
    ScopedRglString s(name);
    using Fn = void(__attribute__((thiscall))*)(Party*, const RglString*);
    reinterpret_cast<Fn>(addr::kPartySetName)(party, s.Ptr());
}

struct PartyStack {
    int32_t  num_troops;
    int32_t  troop_no;
    uint32_t flags;
    int32_t  num_spawned;
    int32_t  num_wounded;
    int32_t  num_upgradeable;
    float    experience;
    int32_t  u1;
};
static_assert(sizeof(PartyStack) == 0x20, "PartyStack size must be 0x20 bytes");

inline void PartyClear(Party* party, int preserveHero = 0) {
    if (!party) return;
    using Fn = void(__attribute__((thiscall))*)(Party*, const int*);
    reinterpret_cast<Fn>(addr::kPartyClear)(party, &preserveHero);
}

inline int PartyGetNumStacks(const Party* party) {
    if (!party) return 0;
    return Field<int>(party, addr::party_off::kNumStacks);
}

inline PartyStack* PartyGetStack(Party* party, int idx) {
    if (!party || idx < 0 || idx >= PartyGetNumStacks(party)) return nullptr;
    using Fn = PartyStack*(__attribute__((thiscall))*)(void*, int);
    void* vec = reinterpret_cast<uint8_t*>(party) + addr::party_off::kStacksVec;
    return reinterpret_cast<Fn>(addr::kPartyStackAt)(vec, idx);
}

inline uint8_t* GetTroop(Game* game, int troopNo) {
    if (!game || troopNo < 0) return nullptr;
    int numTroops = Field<int>(game, addr::game_off::kNumTroops);
    if (troopNo >= numTroops) return nullptr;
    uint8_t* base = Field<uint8_t*>(game, addr::game_off::kTroopsPtr);
    if (!base) return nullptr;
    return base + static_cast<size_t>(troopNo) * addr::troop_off::kStride;
}

struct ItemSlot {
    int32_t  item_no;
    uint32_t item_flags;
};
static_assert(sizeof(ItemSlot) == 8, "ItemSlot must be 8 bytes");

inline void TroopSetName(Game* game, int troopNo, const char* name) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || !name) return;
    using AssignFn = void(__attribute__((thiscall))*)(RglString*, const char*);
    auto assign = reinterpret_cast<AssignFn>(addr::kRglStringAssignCstr);
    assign(reinterpret_cast<RglString*>(trp + addr::troop_off::kName), name);
    assign(reinterpret_cast<RglString*>(trp + addr::troop_off::kNamePlural), name);
    Field<uint8_t>(trp, addr::troop_off::kRenamed) = 1;
}

inline int TroopGetSlotCount(Game* game, int troopNo) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp) return 0;
    int64_t* first = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 8);
    if (!first || !last || last < first) return 0;
    return static_cast<int>(last - first);
}

inline int64_t TroopGetSlot(Game* game, int troopNo, int slot) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || slot < 0) return 0;
    int64_t* first = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 8);
    if (!first || !last || slot >= (last - first)) return 0;
    return first[slot];
}

inline void TroopSetSlot(Game* game, int troopNo, int slot, int64_t val) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || slot < 0) return;
    int newSize = slot + 1;
    using ResizeFn = void(__attribute__((thiscall))*)(void*, const int*);
    reinterpret_cast<ResizeFn>(addr::kSlotMgrResize)(trp + addr::troop_off::kSlotsMgr, &newSize);
    int64_t* first = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(trp, addr::troop_off::kSlotsMgr + 8);
    if (first && last && slot < (last - first)) {
        first[slot] = val;
    }
}

inline int GetNumItemKinds() {
    return addr::kNumItemKinds ? *reinterpret_cast<const int*>(addr::kNumItemKinds) : 0;
}

inline uint8_t* GetItemKind(int itemNo) {
    if (itemNo < 0 || itemNo >= GetNumItemKinds() || !addr::kItemKindsPtr) return nullptr;
    auto* base = *reinterpret_cast<uint8_t**>(addr::kItemKindsPtr);
    if (!base) return nullptr;
    return base + static_cast<size_t>(itemNo) * addr::item_kind_off::kStride;
}

inline void TroopClearInventory(Game* game, int troopNo) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp) return;
    auto* inv = reinterpret_cast<ItemSlot*>(trp + addr::troop_off::kInventoryItems);
    for (int i = 0; i < 96; ++i) {
        inv[i].item_no = -1;
        inv[i].item_flags = 0;
    }
}

inline bool TroopSetInventoryItem(Game* game, int troopNo, int slotIdx, int itemNo, uint32_t flags = 0) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || slotIdx < 0 || slotIdx >= 96) return false;
    if (itemNo != -1 && !GetItemKind(itemNo)) return false;
    auto* inv = reinterpret_cast<ItemSlot*>(trp + addr::troop_off::kInventoryItems);
    inv[slotIdx] = {itemNo, itemNo == -1 ? 0u : flags};
    return true;
}

inline void TroopClearEquippedItems(Game* game, int troopNo) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp) return;
    auto* eq = reinterpret_cast<ItemSlot*>(trp + addr::troop_off::kEquippedItems);
    for (int i = 0; i < 10; ++i) {
        eq[i].item_no = -1;
        eq[i].item_flags = 0;
    }
}

inline bool TroopSetEquippedItem(Game* game, int troopNo, int slotIdx, int itemNo, uint32_t flags = 0) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || slotIdx < 0 || slotIdx >= 10) return false;
    if (itemNo != -1 && !GetItemKind(itemNo)) return false;
    auto* eq = reinterpret_cast<ItemSlot*>(trp + addr::troop_off::kEquippedItems);
    eq[slotIdx] = {itemNo, itemNo == -1 ? 0u : flags};
    return true;
}

inline void TroopSetSkill(Game* game, int troopNo, int skillNo, int level) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || skillNo < 0 || skillNo >= 48) return;
    if (level < 0) level = 0;
    if (level > 10) level = 10;
    auto* skills = reinterpret_cast<uint32_t*>(trp + addr::troop_off::kSkills);
    int wordIdx = skillNo / 8;
    int shift = 4 * (skillNo % 8);
    skills[wordIdx] &= ~(0xFu << shift);
    skills[wordIdx] |= (static_cast<uint32_t>(level) & 0xFu) << shift;
}

inline int TroopGetFaction(Game* game, int troopNo) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp) return 0;
    return Field<int>(trp, addr::troop_off::kFactionNo);
}

inline int GetNumFactions(const Game* game) {
    if (!game) return 0;
    return Field<int>(game, addr::game_off::kNumFactions);
}

inline uint8_t* GetFaction(Game* game, int facNo) {
    if (!game || facNo < 0 || facNo >= GetNumFactions(game)) return nullptr;
    uint8_t* base = Field<uint8_t*>(game, addr::game_off::kFactionsPtr);
    if (!base) return nullptr;
    return base + static_cast<size_t>(facNo) * addr::faction_off::kStride;
}

inline bool TroopSetFaction(Game* game, int troopNo, int facNo) {
    uint8_t* trp = GetTroop(game, troopNo);
    if (!trp || !GetFaction(game, facNo)) return false;
    Field<int>(trp, addr::troop_off::kFactionNo) = facNo;
    return true;
}

inline const char* FactionGetName(Game* game, int facNo) {
    uint8_t* f = GetFaction(game, facNo);
    if (!f) return "";
    return reinterpret_cast<const RglString*>(f + addr::faction_off::kName)->CStr();
}

inline void FactionSetName(Game* game, int facNo, const char* name) {
    uint8_t* f = GetFaction(game, facNo);
    if (!f || !name) return;
    using AssignFn = void(__attribute__((thiscall))*)(RglString*, const char*);
    reinterpret_cast<AssignFn>(addr::kRglStringAssignCstr)(
        reinterpret_cast<RglString*>(f + addr::faction_off::kName), name);
    Field<uint8_t>(f, addr::faction_off::kRenamed) = 1;
}

inline float FactionGetRelation(Game* game, int facA, int facB) {
    if (facA >= addr::faction_off::kRelationCount || facB >= addr::faction_off::kRelationCount) return 0.f;
    auto* a = GetFaction(game, facA);
    if (!a || !GetFaction(game, facB)) return 0.f;
    return reinterpret_cast<const float*>(a + addr::faction_off::kRelations)[facB];
}

inline void FactionSetRelation(Game* game, int facA, int facB, float rel) {
    if (facA >= addr::faction_off::kRelationCount || facB >= addr::faction_off::kRelationCount) return;
    auto* a = GetFaction(game, facA);
    auto* b = GetFaction(game, facB);
    if (!a || !b) return;
    reinterpret_cast<float*>(a + addr::faction_off::kRelations)[facB] = rel;
    reinterpret_cast<float*>(b + addr::faction_off::kRelations)[facA] = rel;
}

inline int64_t FactionGetSlot(Game* game, int facNo, int slot) {
    uint8_t* f = GetFaction(game, facNo);
    if (!f || slot < 0) return 0;
    int64_t* first = Field<int64_t*>(f, addr::faction_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(f, addr::faction_off::kSlotsMgr + 8);
    if (!first || !last || slot >= (last - first)) return 0;
    return first[slot];
}

inline void FactionSetSlot(Game* game, int facNo, int slot, int64_t val) {
    uint8_t* f = GetFaction(game, facNo);
    if (!f || slot < 0) return;
    int newSize = slot + 1;
    using ResizeFn = void(__attribute__((thiscall))*)(void*, const int*);
    reinterpret_cast<ResizeFn>(addr::kSlotMgrResize)(f + addr::faction_off::kSlotsMgr, &newSize);
    int64_t* first = Field<int64_t*>(f, addr::faction_off::kSlotsMgr + 4);
    int64_t* last  = Field<int64_t*>(f, addr::faction_off::kSlotsMgr + 8);
    if (first && last && slot < (last - first)) {
        first[slot] = val;
    }
}

inline int64_t GetGlobalVar(int idx) {
    if (idx < 0) return 0;
    int64_t* first = *reinterpret_cast<int64_t**>(addr::kGlobalVarsFirstPtr);
    int64_t* last  = *reinterpret_cast<int64_t**>(addr::kGlobalVarsLastPtr);
    if (!first || !last || idx >= (last - first)) return 0;
    return first[idx];
}

inline void SetGlobalVar(int idx, int64_t value) {
    if (idx < 0) return;
    int newSize = idx + 1;
    using ResizeFn = void(__attribute__((thiscall))*)(void*, const int*);
    reinterpret_cast<ResizeFn>(addr::kSlotMgrResize)(reinterpret_cast<void*>(addr::kGlobalVarsSlotMgr), &newSize);
    int64_t* first = *reinterpret_cast<int64_t**>(addr::kGlobalVarsFirstPtr);
    int64_t* last  = *reinterpret_cast<int64_t**>(addr::kGlobalVarsLastPtr);
    if (first && last && idx < (last - first)) {
        first[idx] = value;
    }
}

inline bool ExecuteHardcodedScript(Game* game, int scriptId, int param1, int param2) {
    if (!game) return false;
    using Fn = bool(__attribute__((thiscall))*)(Game*, int, int, int);
    return reinterpret_cast<Fn>(addr::kExecHardcodedScript)(game, scriptId, param1, param2);
}

inline void MetaMissionSetMenu(int menuNo) {
    using Fn = void(__attribute__((thiscall))*)(void*, int);
    reinterpret_cast<Fn>(addr::kMetaMissionSetMenu)(reinterpret_cast<void*>(addr::kMetaMissionPtr), menuNo);
}

inline void PartyApplyEntityRotationAndAnim(Party* party, float bearingRad, bool isMoving, float animTimeSec) {
    if (!party) return;
    Field<float>(party, addr::party_off::kBearing) = bearingRad;
    void* ent = Field<void*>(party, addr::party_off::kEntityPtr);
    if (ent) {
        float tmpOrient[12]{};
        using IdFn = float*(__cdecl*)(float*);
        float* src = reinterpret_cast<IdFn>(addr::kRglOrientIdentity)(tmpOrient);
        auto* dst = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(ent) + 0x58);
        for (int i = 0; i < 12; ++i) dst[i] = src[i];
        using RotZFn = void(__attribute__((thiscall))*)(float*, const float*);
        reinterpret_cast<RotZFn>(addr::kRglOrientRotateZ)(dst, &bearingRad);
        // Mark entity as moved so rgl::scene syncs mesh transforms on this frame
        Field<uint8_t>(ent, 0x135) = 1;
    }

    using HasAnimFn = bool(__attribute__((thiscall))*)(void*);
    using SetFrameFn = void(__attribute__((thiscall))*)(void*, const float*);
    using AnimToggleFn = void(__attribute__((thiscall))*)(void*);

    void* iconMesh = Field<void*>(party, addr::party_off::kMapIconMesh);
    if (iconMesh) {
        if (reinterpret_cast<HasAnimFn>(addr::kMeshHasVertexAnim)(iconMesh)) {
            if (isMoving) {
                // the gallop loop uses frames 100 to 140
                int pNo = Field<int>(party, addr::party_off::kNo);
                double raw = (static_cast<double>(animTimeSec) + static_cast<double>(pNo)) * 2.3;
                double phase = raw - static_cast<double>(static_cast<int64_t>(raw));
                if (phase < 0.0) phase += 1.0;
                float frame = static_cast<float>(100.0 + phase * 40.0);
                reinterpret_cast<SetFrameFn>(addr::kMeshSetVertexAnim)(iconMesh, &frame);
                reinterpret_cast<AnimToggleFn>(addr::kMeshUpdateVertexAnim)(iconMesh);
            } else {
                // idle uses frame 1 with animation disabled
                reinterpret_cast<AnimToggleFn>(addr::kMeshDisableVertexAnim)(iconMesh);
                float idleFrame = 1.0f;
                reinterpret_cast<SetFrameFn>(addr::kMeshSetVertexAnim)(iconMesh, &idleFrame);
            }
        }
    }

    void* bannerMesh = Field<void*>(party, addr::party_off::kBannerMesh);
    if (bannerMesh && reinterpret_cast<HasAnimFn>(addr::kMeshHasVertexAnim)(bannerMesh)) {
        double raw = static_cast<double>(animTimeSec) * 1.1;
        double phase = raw - static_cast<double>(static_cast<int64_t>(raw));
        if (phase < 0.0) phase += 1.0;
        float bFrame = static_cast<float>(phase * 40.0);
        reinterpret_cast<SetFrameFn>(addr::kMeshSetVertexAnim)(bannerMesh, &bFrame);
        reinterpret_cast<AnimToggleFn>(addr::kMeshUpdateVertexAnim)(bannerMesh);
    }
}

inline void PartyUpdateMovementPath(Party* party) {
    using Fn = void(__attribute__((thiscall))*)(Party*);
    reinterpret_cast<Fn>(addr::kPartyUpdateMovePath)(party);
}

inline void PartyUpdateEntityPosition(Party* party) {
    using Fn = void(__attribute__((thiscall))*)(Party*);
    reinterpret_cast<Fn>(addr::kPartyUpdateEntityPos)(party);
}

inline void PartyUpdateVisuals(Party* party) {
    using Fn = void(__attribute__((thiscall))*)(Party*);
    reinterpret_cast<Fn>(addr::kPartyUpdateVisuals)(party);
}

inline void GameUpdatePartyVisibility(Game* game, float timeMult) {
    using Fn = void(__attribute__((thiscall))*)(Game*, float);
    reinterpret_cast<Fn>(addr::kGameUpdatePartyVis)(game, timeMult);
}

inline void MetaSceneUpdate(float dt) {
    void* scene = GetMetaMissionScene();
    if (!scene) return;
    using Fn = void(__attribute__((thiscall))*)(void*, float);
    reinterpret_cast<Fn>(addr::kMetaSceneUpdate)(scene, dt);
}

inline void GameUpdateLighting(Game* game) {
    using Fn = void(__attribute__((thiscall))*)(Game*);
    reinterpret_cast<Fn>(addr::kGameUpdateLighting1)(game);
    reinterpret_cast<Fn>(addr::kGameUpdateLighting2)(game);
}

inline int64_t GetMapTimerTicks() {
    return reinterpret_cast<const int64_t*>(addr::kTimersArray)[1];
}

inline void SetMapTimerTicks(int64_t ticks) {
    reinterpret_cast<int64_t*>(addr::kTimersArray)[1] = ticks;
}

inline void* GetGameWindow(int winType) {
    if (winType < 0 || winType >= 32) return nullptr;
    return reinterpret_cast<void**>(addr::kGameScreen)[winType];
}

inline void OpenGameWindow(int winType) {
    if (!GetGameWindow(winType)) return;
    using Fn = void(__attribute__((thiscall))*)(void*, int);
    reinterpret_cast<Fn>(addr::kGameScreenOpenWindow)(reinterpret_cast<void*>(addr::kGameScreen), winType);
}

inline void CloseGameWindow() {
    // popping the last window exits the game
    if (*reinterpret_cast<const uint32_t*>(addr::kOpenWindowsSize) < 2) return;
    using Fn = void(__attribute__((thiscall))*)(void*);
    reinterpret_cast<Fn>(addr::kGameScreenCloseWin)(reinterpret_cast<void*>(addr::kGameScreen));
}

inline const char* GetSelectedModuleName() {
    if (!addr::kRglStringCStr || !addr::kCurModuleNameStr) return "";
    using CStrFn = const char*(__attribute__((thiscall))*)(void*);
    const char* s = reinterpret_cast<CStrFn>(addr::kRglStringCStr)(reinterpret_cast<void*>(addr::kCurModuleNameStr));
    return s ? s : "";
}

inline const char* GetCurModuleName() {
    const char* name = GetSelectedModuleName();
    return *name ? name : "Native";
}

using SaveGameFn = int(__cdecl*)(int, const RglString*);

inline int SaveGame(int slot, const RglString* name = nullptr) {
    return reinterpret_cast<SaveGameFn>(addr::kSaveGame)(slot, name);
}

inline bool LoadSavePath(const char* fullPath, int slotHint = 0) {
    if (!fullPath || !fullPath[0]) return false;
    void* loadWin = GetGameWindow(static_cast<int>(GameWindowType::Loading));
    if (!loadWin) return false;
    Field<int>(loadWin, 0x04) = 1;
    using AssignFn = void(__attribute__((thiscall))*)(void*, const char*);
    reinterpret_cast<AssignFn>(addr::kRglStringAssignCstr)(reinterpret_cast<uint8_t*>(loadWin) + 0x15C, fullPath);
    Field<int>(loadWin, 0x320) = slotHint;
    OpenGameWindow(static_cast<int>(GameWindowType::Loading));
    return true;
}

inline bool LoadSaveSlot(int slot) {
    if (slot < 0 || slot >= 9) return false;
    char pathBuf[512]{};
    using FmtFn = void(__cdecl*)(char*, int, const char*);
    reinterpret_cast<FmtFn>(addr::kFormatSavegamePath)(pathBuf, slot, GetCurModuleName());
    return LoadSavePath(pathBuf, slot);
}

} // namespace wb
