#pragma once

#include "wbsdk/addresses.h"
#include "wbsdk/aob_scanner.h"
#include "wbsdk/crash_handler.h"
#include "wbsdk/items.h"
#include "wbsdk/index.h"
#include "wbsdk/events.h"
#include "wbsdk/logger.h"
#include "wbsdk/memory.h"
#include "wbsdk/module_data.h"
#include "wbsdk/multi_instance.h"
#include "wbsdk/render.h"
#include "wbsdk/sound.h"
#include "wbsdk/types.h"
#include "wbsdk/ui.h"
#include "wbsdk/trace.h"
#include "wbsdk/vm.h"

#include <functional>
#include <string>

namespace wbsdk {

static_assert(sizeof(void*) == 4, "Warband 1.174 plugins require an x86 build");

struct InitOptions {
    std::string          logFileName = "warbfuncs.log";
    bool                 installCrashHandler = true;
    bool                 resolveAob = true;
    bool                 installFrameHook = true;
    bool                 installMainMenuHook = true;
    MultiInstanceOptions multi{};
};

using FrameCallback       = std::function<void(wb::Game* game, int topWindow, float dt)>;
using MainMenuOpenCallback= std::function<void(void* initialWin)>;
using MainMenuTickCallback= std::function<void(void* initialWin, float dt)>;

bool Init(const InitOptions& opts = {});
// false means the DLL must stay loaded. retry outside callbacks.
bool Shutdown();
// return this from DLL_PROCESS_ATTACH only when plugin startup failed
bool KeepLoadedAfterFailure();

// callbacks run on the game thread
void OnFrameTick(FrameCallback cb);
void OnMainMenuOpen(MainMenuOpenCallback cb);
void OnMainMenuTick(MainMenuTickCallback cb);

inline int64_t AgentGetSlot(wb::Agent* a, int slot) {
    return a ? wb::SlotMgrGet(reinterpret_cast<uint8_t*>(a) + wb::addr::agent_off::kSlotsMgr, slot) : 0;
}
inline void AgentSetSlot(wb::Agent* a, int slot, int64_t val) {
    if (a) wb::SlotMgrSet(reinterpret_cast<uint8_t*>(a) + wb::addr::agent_off::kSlotsMgr, slot, val);
}

} // namespace wbsdk
