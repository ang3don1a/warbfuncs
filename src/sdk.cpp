#include "wbsdk/sdk.h"

#include <windows.h>
#include <deque>

namespace wbsdk {
namespace {

using CoreRunFrameFn = void(__attribute__((thiscall))*)(void*);
using InitialOpenFn  = void(__attribute__((thiscall))*)(void*);
using InitialRunFn   = void(__attribute__((thiscall))*)(void*, float);

TrampolineHook g_frameHook{};
TrampolineHook g_initOpenHook{};
TrampolineHook g_initRunHook{};

std::deque<FrameCallback>        g_frameCbs;
std::deque<MainMenuOpenCallback> g_menuOpenCbs;
std::deque<MainMenuTickCallback> g_menuTickCbs;
unsigned g_menuGeneration = 0;
bool g_initialized = false;
bool g_crashHandler = false;

template <typename List, typename... Args>
void Dispatch(List& list, Args... args) {
    // callbacks added mid-frame start on the next tick.
    const auto count = list.size();
    for (size_t i = 0; i < count && i < list.size(); ++i) {
        if (list[i]) list[i](args...);
    }
}

std::wstring GetExeDirW() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf);
    size_t sl = p.find_last_of(L"\\/");
    return (sl != std::wstring::npos) ? p.substr(0, sl) : L".";
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (need <= 0) return {};
    std::wstring out(static_cast<size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), need);
    return out;
}

bool StartLog(const std::wstring& dir, const std::wstring& name) {
    if (name.empty()) return false;
    if (Logger::Init(dir + L"\\" + name)) return true;
    if (name == L"." || name == L".." || name.find_first_of(L"\\/:") != std::wstring::npos)
        return false;

    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (!n) return false;
    std::wstring path(n, L'\0');
    const auto length = GetEnvironmentVariableW(L"LOCALAPPDATA", path.data(), n);
    if (!length || length >= n) return false;
    path.resize(length);
    path += L"\\WarbandSDK";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    if (!Logger::Init(path + L"\\" + name)) return false;
    LOG_WARN("SDK", "could not open the log beside the game, using LocalAppData");
    return true;
}

void __attribute__((thiscall)) HookedCoreRunFrame(void* coreGame) {
    g_frameHook.Original<CoreRunFrameFn>()(coreGame);
    wb::Game* game = wb::GetCurGame();
    int topWin = wb::GetTopWindowType();
    float dt = wb::GetFrameDt();
    Dispatch(g_frameCbs, game, topWin, dt);
}

void __attribute__((thiscall)) HookedInitialOpen(void* win) {
    ++g_menuGeneration;
    g_initOpenHook.Original<InitialOpenFn>()(win);
    Dispatch(g_menuOpenCbs, win);
}

void __attribute__((thiscall)) HookedInitialRun(void* win, float dt) {
    const auto generation = g_menuGeneration;
    g_initRunHook.Original<InitialRunFn>()(win, dt);

    // the game or an earlier callback may have replaced the menu
    constexpr int initial = static_cast<int>(wb::GameWindowType::Initial);
    const auto count = g_menuTickCbs.size();
    for (size_t i = 0; i < count && i < g_menuTickCbs.size(); ++i) {
        if (generation != g_menuGeneration || wb::GetTopWindowType() != initial ||
            wb::GetGameWindow(initial) != win) return;
        if (g_menuTickCbs[i]) g_menuTickCbs[i](win, dt);
    }
}

} // namespace

bool Init(const InitOptions& opts) {
    if (g_initialized) return true;

    std::wstring dir = GetExeDirW();
    std::wstring logName = Utf8ToWide(opts.logFileName.empty() ? "warband_sdk.log" : opts.logFileName);
    if (!StartLog(dir, logName)) return false;

    if (!AobScanner::SelectBuild() || (opts.resolveAob && !AobScanner::ResolveAll())) {
        LOG_ERROR("SDK", "unsupported or modified executable. expected Warband 1.174 GOG or Steam");
        Logger::Shutdown();
        return false;
    }

    auto fail = [] {
        LOG_ERROR("SDK", "startup failed, rolling back");
        Memory::RemoveDetour(g_initRunHook);
        Memory::RemoveDetour(g_initOpenHook);
        Memory::RemoveDetour(g_frameHook);
        MultiInstance::Uninstall();
        Logger::Shutdown();
        return false;
    };
    if (!MultiInstance::Install(opts.multi)) return fail();

    if (opts.installFrameHook) {
        if (!Memory::InstallDetour(
            wb::addr::kCoreGameRunFrame,
            reinterpret_cast<void*>(&HookedCoreRunFrame),
            6, {0x83, 0xEC, 0x08, 0x57, 0x8B, 0xF9},
            g_frameHook)) return fail();
    }
    if (opts.installMainMenuHook) {
        if (!Memory::InstallDetour(
            wb::addr::kInitialWinOpen,
            reinterpret_cast<void*>(&HookedInitialOpen),
            6, {0x81, 0xEC, 0x64, 0x04, 0x00, 0x00},
            g_initOpenHook)) return fail();
        if (!Memory::InstallDetour(
            wb::addr::kInitialWinRun,
            reinterpret_cast<void*>(&HookedInitialRun),
            8, {0x56, 0x57, 0x8B, 0xF1, 0x8D, 0x44, 0x24, 0x0C},
            g_initRunHook)) return fail();
    }

    g_crashHandler = opts.installCrashHandler;
    if (g_crashHandler) CrashHandler::Install(Logger::GetBaseDir());
    g_initialized = true;
    LOG_INFO("SDK", "warband-sdk initialized (PID=%lu)", GetCurrentProcessId());
    return true;
}

void Shutdown() {
    if (!g_initialized) return;
    vm::UninstallOpcodeHook();
    Memory::RemoveDetour(g_initRunHook);
    Memory::RemoveDetour(g_initOpenHook);
    Memory::RemoveDetour(g_frameHook);
    MultiInstance::Uninstall();
    wb::ModuleData::Reset();
    g_frameCbs.clear();
    g_menuOpenCbs.clear();
    g_menuTickCbs.clear();
    if (g_crashHandler) CrashHandler::Uninstall();
    g_crashHandler = false;
    g_initialized = false;
    Logger::Shutdown();
}

void OnFrameTick(FrameCallback cb)            { g_frameCbs.push_back(std::move(cb)); }
void OnMainMenuOpen(MainMenuOpenCallback cb)  { g_menuOpenCbs.push_back(std::move(cb)); }
void OnMainMenuTick(MainMenuTickCallback cb)  { g_menuTickCbs.push_back(std::move(cb)); }

} // namespace wbsdk
