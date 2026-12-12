// exercise the startup order without starting a game
#include "../src/sdk.cpp"

#include <cassert>
#include <cstdio>
#include <filesystem>

namespace {
int step, failAt, hooks, handlers;
bool multi;
bool failHook, failMulti, failVm;
bool Next() { return ++step != failAt; }
}

namespace wbsdk {
bool AobScanner::SelectBuild() { return Next(); }
bool AobScanner::ResolveAll(int*, int*) { return Next(); }
bool MultiInstance::Install(const MultiInstanceOptions&) { return multi = Next(); }
bool MultiInstance::Uninstall() {
    if (failMulti) return false;
    multi = false;
    return true;
}

bool Memory::InstallDetour(uintptr_t, void*, size_t, const std::vector<uint8_t>&, TrampolineHook& h) {
    if (!Next()) return false;
    assert(!h.active);
    h.active = true;
    ++hooks;
    return true;
}

bool Memory::RemoveDetour(TrampolineHook& h) {
    if (failHook && h.active) return false;
    if (h.active) --hooks;
    h = {};
    return true;
}
void CrashHandler::Install(const std::wstring&) { ++handlers; }
void CrashHandler::Uninstall() { --handlers; }
bool vm::UninstallOpcodeHook() { return !failVm; }
} // namespace wbsdk

namespace {
int top = 4;
int* __attribute__((thiscall)) Top(void*) { return &top; }
void __attribute__((thiscall)) SwitchMenu(void*, float) { top = 13; }
void __attribute__((thiscall)) Stay(void*, float) {}

void CheckTick() {
    using namespace wbsdk;
    int first = 0, second = 0;
    uint32_t size = 1;
    int initial;
    void* windows[32]{};
    windows[4] = &initial;
    wb::addr::kOpenWindowsSize = reinterpret_cast<uintptr_t>(&size);
    wb::addr::kGameScreen = reinterpret_cast<uintptr_t>(windows);
    wb::addr::kOpenWindowsBack = reinterpret_cast<uintptr_t>(&Top);
    OnMainMenuTick([&](void*, float) { ++first; top = 3; });
    OnMainMenuTick([&](void*, float) { ++second; });
    g_initRunHook.trampoline = reinterpret_cast<void*>(&SwitchMenu);
    HookedInitialRun(&initial, 0);
    assert(first == 0 && second == 0);
    top = 4;
    g_initRunHook.trampoline = reinterpret_cast<void*>(&Stay);
    HookedInitialRun(&size, 0);
    assert(first == 0 && second == 0);
    HookedInitialRun(&initial, 0);
    assert(first == 1 && second == 0);
    g_initRunHook = {};
}
void CheckFallback() {
    namespace fs = std::filesystem;
    auto dir = fs::temp_directory_path() / ("wbsdk-" + std::to_string(GetCurrentProcessId()));
    assert(fs::create_directory(dir));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", dir.c_str()));
    assert(wbsdk::StartLog((dir / "missing").wstring(), L"sample.log"));
    assert(wbsdk::Logger::GetBaseDir() == (dir / "WarbandSDK").wstring());
    wbsdk::Logger::Shutdown();
    assert(fs::exists(dir / "WarbandSDK" / "sample.log"));
    fs::remove_all(dir);
}
} // namespace

int main() {
    using namespace wbsdk;
    CheckFallback();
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
    for (auto* fault : {&failHook, &failMulti, &failVm}) {
        assert(Init());
        *fault = true;
        assert(!Shutdown() && handlers == 1);
        assert(!Init());
        assert(!Shutdown());
        *fault = false;
        assert(Shutdown() && Shutdown());
        assert(!hooks && !multi && !handlers);
    }
    // fail while rolling back the first two handlers
    step = 0;
    failAt = 6;
    failHook = true;
    assert(!Init() && hooks == 2);
    assert(!Init() && !Shutdown());
    failAt = 0;
    failHook = false;
    assert(Shutdown() && hooks == 0);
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
    Dispatch(g_menuOpenCbs, [](const auto& cb) {
        assert(!Shutdown());
        cb(nullptr);
        return true;
    });
    assert(calls == 1);
    Dispatch(g_menuOpenCbs, [](const auto& cb) { cb(nullptr); return true; });
    assert(calls == 3);
    CheckTick();
    Shutdown();
    assert(g_menuOpenCbs.empty());
    std::puts("startup, fallback log, rollback, reinit and menu lifetime checks passed");
}
