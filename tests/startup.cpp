// exercise the startup order without starting a game
#include "../src/sdk.cpp"

#include <cassert>
#include <cstdio>

namespace {
int step, failAt, hooks, handlers;
bool multi;
bool Next() { return ++step != failAt; }
}

namespace wbsdk {
bool AobScanner::SelectBuild() { return Next(); }
bool AobScanner::ResolveAll(int*, int*) { return Next(); }
bool MultiInstance::Install(const MultiInstanceOptions&) { return multi = Next(); }
void MultiInstance::Uninstall() { multi = false; }

bool Memory::InstallDetour(uintptr_t, void*, size_t, const std::vector<uint8_t>&, TrampolineHook& h) {
    if (!Next()) return false;
    assert(!h.active);
    h.active = true;
    ++hooks;
    return true;
}

void Memory::RemoveDetour(TrampolineHook& h) {
    if (h.active) --hooks;
    h = {};
}
void CrashHandler::Install(const std::wstring&) { ++handlers; }
void CrashHandler::Uninstall() { --handlers; }
void vm::UninstallOpcodeHook() {}
} // namespace wbsdk

int main() {
    using namespace wbsdk;
    for (int fail = 1; fail <= 6; ++fail) {
        failAt = fail;
        step = 0;
        assert(!Init());
        assert(step == fail && !multi && hooks == 0 && handlers == 0);
        Shutdown();
        step = failAt = 0;
        assert(Init() && Init());
        assert(multi && hooks == 3 && handlers == 1);
        Shutdown();
        Shutdown();
        assert(!multi && hooks == 0 && handlers == 0);
    }
    step = 0;
    assert(!Init({.logFileName = "missing/directory/log.txt"}));
    assert(step == 0);
    assert(Init({.installCrashHandler = false, .resolveAob = false,
                 .installFrameHook = false, .installMainMenuHook = false}));
    assert(step == 2 && handlers == 0 && hooks == 0);
    int calls = 0;
    OnMainMenuOpen([&](void*) {
        ++calls;
        OnMainMenuOpen([&](void*) { ++calls; });
    });
    Dispatch(g_menuOpenCbs, nullptr);
    assert(calls == 1);
    Dispatch(g_menuOpenCbs, nullptr);
    assert(calls == 3);
    Shutdown();
    assert(g_menuOpenCbs.empty());
    std::puts("startup, rollback, reinit and callback checks passed");
}
