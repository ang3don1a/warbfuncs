#include "../src/sdk.cpp"
#include <cstdio>
#include <cstring>

namespace {
using namespace wbsdk;
using namespace wb::addr;
int failed;

void Check(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    failed += !ok;
}

int top = 4;
int* __attribute__((thiscall)) Top(void*) { return &top; }
void __attribute__((thiscall)) Open(void*) {}
void __attribute__((thiscall)) Frame(void*) {}

void Callbacks() {
    int menu{}, otherMenu{}, a{}, b{};
    void* windows[32]{};
    windows[4] = &menu;
    uint32_t count = 1;
    float dt = 0.01f;
    wb::Game* game = reinterpret_cast<wb::Game*>(&a);
    kGameScreen = reinterpret_cast<uintptr_t>(windows);
    kOpenWindowsSize = reinterpret_cast<uintptr_t>(&count);
    kOpenWindowsBack = reinterpret_cast<uintptr_t>(&Top);
    kCurGamePtr = reinterpret_cast<uintptr_t>(&game);
    kFrameDeltaTime = reinterpret_cast<uintptr_t>(&dt);
    g_initOpenHook.trampoline = reinterpret_cast<void*>(&Open);
    g_frameHook.trampoline = reinterpret_cast<void*>(&Frame);

    int opens = 0, stale = 0;
    OnMainMenuOpen([&](void* win) {
        if (win == &menu) {
            windows[4] = &otherMenu;
            HookedInitialOpen(&otherMenu);
        }
    });
    OnMainMenuOpen([&](void* win) {
        ++opens;
        if (win != windows[4]) ++stale;
    });
    HookedInitialOpen(&menu);
    Check("reopening the menu only delivers the current window to the second handler",
          opens == 1 && !stale);
    g_menuOpenCbs.clear();
    int visits = 0, delivered = 0;
    OnMainMenuOpen([&](void* win) {
        if (++visits == 1) HookedInitialOpen(win);
    });
    OnMainMenuOpen([&](void*) { ++delivered; });
    HookedInitialOpen(&otherMenu);
    Check("reopening the same menu invalidates the outer dispatch", visits == 2 && delivered == 1);

    int frames = 0;
    bool staleFrame = false;
    OnFrameTick([&](wb::Game*, int, float) {
        game = reinterpret_cast<wb::Game*>(&b);
        top = 13;
    });
    OnFrameTick([&](wb::Game* ptr, int window, float) {
        ++frames;
        staleFrame |= ptr != game || window != top;
    });
    HookedCoreRunFrame(&a);
    HookedCoreRunFrame(&b);
    Check("second frame handler sees current game and window or is deferred",
          frames > 0 && !staleFrame);
    g_menuOpenCbs.clear();
    g_frameCbs.clear();
    g_initOpenHook = {};
    g_frameHook = {};
}

alignas(16) uint8_t data[game_off::kSpawnPositionMatrix + 64]{};
alignas(16) uint8_t factions[2 * faction_off::kStride]{};
int spawns;
float* __cdecl Identity(float* m) { return m; }
void __attribute__((thiscall)) Rotate(float*, const float*) {}
int __attribute__((thiscall)) Add(wb::Mission*, const float*, int, int, int, int, int,
                                 const int*, int, const int*, int, int, int, const int*, int, int) {
    ++spawns;
    return 42;
}
void Boundaries() {
    auto* game = reinterpret_cast<wb::Game*>(data);
    auto* mission = reinterpret_cast<wb::Mission*>(data);
    wb::Field<int>(game, game_off::kNumTroops) = 1;
    alignas(8) uint8_t troop[troop_off::kStride]{};
    wb::Field<uint8_t*>(game, game_off::kTroopsPtr) = troop;
    kRglOrientIdentity = reinterpret_cast<uintptr_t>(&Identity);
    kRglOrientRotateZ = reinterpret_cast<uintptr_t>(&Rotate);
    kMissionAddAgent = reinterpret_cast<uintptr_t>(&Add);
    auto result = wb::MissionSpawnAgentAt(game, mission, 1, 12, 23, 34, 0);
    Check("troopNo == count rejected before changing spawn position or calling engine",
        result == -1 && spawns == 0 && wb::Field<float>(game, game_off::kSpawnPositionMatrix + 48) == 0);
    wb::Field<uint8_t*>(game, game_off::kTroopsPtr) = nullptr;
    Check("missing troop table leaves spawn state alone",
          wb::MissionSpawnAgentAt(game, mission, 0, 1, 2, 3, 0) == -1 && spawns == 0 &&
          wb::Field<float>(game, game_off::kSpawnPositionMatrix + 48) == 0);
    wb::Field<uint8_t*>(game, game_off::kTroopsPtr) = troop;
    Check("valid troop reaches the engine", wb::MissionSpawnAgentAt(game, mission, 0, 12, 23, 34, 0) == 42);
    wb::Field<int>(game, game_off::kNumFactions) = 2;
    wb::Field<uint8_t*>(game, game_off::kFactionsPtr) = factions;
    Check("troop faction must refer to a live row",
          wb::TroopSetFaction(game, 0, 1) && !wb::TroopSetFaction(game, 0, 2) &&
          !wb::TroopSetFaction(game, 0, -1) && !wb::TroopSetFaction(game, 1, 0) &&
          wb::TroopGetFaction(game, 0) == 1);
    wb::Field<uint8_t*>(game, game_off::kFactionsPtr) = nullptr;
    Check("no faction table, no write",
          !wb::TroopSetFaction(game, 0, 0) && wb::TroopGetFaction(game, 0) == 1);
    wb::Field<uint8_t*>(game, game_off::kFactionsPtr) = factions;

    int count = 2;
    alignas(16) uint8_t rows[2 * item_kind_off::kStride]{};
    uint8_t* items = rows;
    kNumItemKinds = reinterpret_cast<uintptr_t>(&count);
    kItemKindsPtr = reinterpret_cast<uintptr_t>(&items);
    auto slots = [&](auto set, size_t offset, int size) {
        auto& slot = wb::Field<wb::ItemSlot>(troop, offset + (size - 1) * sizeof(wb::ItemSlot));
        Check("last slot accepts last item", set(game, 0, size - 1, 1, 7) &&
              slot.item_no == 1 && slot.item_flags == 7);
        Check("invalid slot, troop or item leaves flags alone",
              !set(game, 0, size, 1, 0) && !set(game, 0, -1, 1, 0) &&
              !set(game, 1, size - 1, 0, 0) && !set(game, 0, size - 1, count, 0) &&
              !set(game, 0, size - 1, -2, 0) && slot.item_no == 1 && slot.item_flags == 7);
        items = nullptr;
        Check("missing item table and empty slot",
              !set(game, 0, size - 1, 0, 9) && slot.item_no == 1 && slot.item_flags == 7 &&
              set(game, 0, size - 1, -1, 9) && slot.item_no == -1 && slot.item_flags == 0);
        items = rows;
    };
    slots(wb::TroopSetInventoryItem, troop_off::kInventoryItems, 96);
    slots(wb::TroopSetEquippedItem, troop_off::kEquippedItems, 10);

    wb::FactionSetRelation(game, 0, 1, 0.5f);
    Check("valid faction update is symmetric", wb::FactionGetRelation(game, 1, 0) == 0.5f &&
          wb::FactionGetRelation(game, 0, 1) == 0.5f);
    wb::Field<float>(factions, faction_off::kRelations + 2 * sizeof(float)) = 0.75f;
    Check("an unused relation slot cannot be read", wb::FactionGetRelation(game, 0, 2) == 0.f);
    uint8_t before[sizeof factions];
    std::memcpy(before, factions, sizeof before);
    wb::FactionSetRelation(game, 0, 2, 0.25f);
    wb::FactionSetRelation(game, -1, 0, 0.25f);
    wb::FactionSetRelation(game, 0, 128, 0.25f);
    wb::FactionSetRelation(game, 2, 1, 0.75f);
    Check("missing faction on either side leaves both rows unchanged",
          std::memcmp(before, factions, sizeof before) == 0);
}

void CheckOwnership() {
    uint8_t bytes[] = {3, 4};
    wbsdk::TrampolineHook hook;
    hook.active = true;
    hook.targetAddr = reinterpret_cast<uintptr_t>(bytes);
    hook.stolenLen = 2;
    hook.originalBytes = {1, 2};
    hook.installedBytes = {3, 5};
    Check("a changed hook keeps its restoration state",
          !Memory::RemoveDetour(hook) && hook.active && bytes[1] == 4 && hook.originalBytes.size() == 2);
}
} // namespace

int main() {
    Check("blow_off::kDamageType matches the public AgentBlow layout",
          wb::addr::blow_off::kDamageType == offsetof(wb::AgentBlow, damageType));
    Callbacks();
    Boundaries();
    CheckOwnership();
    return failed ? 1 : 0;
}
