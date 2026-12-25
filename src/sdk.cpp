#include "wbsdk/sdk.h"
#include "callbacks.h"
#include "events_internal.h"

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

template <typename List, typename Invoke>
void Dispatch(List& list, Invoke invoke) {
    if (detail::stopping || list.empty()) return;
    detail::CallbackScope scope;
    // handlers registered mid-frame start on the next dispatch
    const auto count = list.size();
    for (size_t i = 0; i < count; ++i) {
        if (list[i] && !invoke(list[i])) break;
    }
}

bool SameMenu(void* win, unsigned generation) {
    constexpr int initial = static_cast<int>(wb::GameWindowType::Initial);
    return generation == g_menuGeneration && wb::GetTopWindowType() == initial &&
           wb::GetGameWindow(initial) == win;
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

bool StartLog(const std::wstring& dir, std::wstring name) {
    for (auto pos = name.find(L"{pid}"); pos != std::wstring::npos; pos = name.find(L"{pid}"))
        name.replace(pos, 5, std::to_wstring(GetCurrentProcessId()));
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
    path += L"\\Warbfuncs";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    if (!Logger::Init(path + L"\\" + name)) return false;
    LOG_WARN("Warbfuncs", "could not open the log beside the game, using LocalAppData");
    return true;
}

void __attribute__((thiscall)) HookedCoreRunFrame(void* coreGame) {
    ++detail::frameNumber;
    g_frameHook.Original<CoreRunFrameFn>()(coreGame);
    detail::PollEvents();
    const float dt = wb::GetFrameDt();
    Dispatch(g_frameCbs, [dt](const FrameCallback& cb) {
        // a previous handler may have loaded a save
        cb(wb::GetCurGame(), wb::GetTopWindowType(), dt);
        return true;
    });
}

void __attribute__((thiscall)) HookedInitialOpen(void* win) {
    const auto generation = ++g_menuGeneration;
    g_initOpenHook.Original<InitialOpenFn>()(win);
    Dispatch(g_menuOpenCbs, [=](const MainMenuOpenCallback& cb) {
        if (!SameMenu(win, generation)) return false;
        cb(win);
        return true;
    });
}

void __attribute__((thiscall)) HookedInitialRun(void* win, float dt) {
    const auto generation = g_menuGeneration;
    g_initRunHook.Original<InitialRunFn>()(win, dt);
    Dispatch(g_menuTickCbs, [=](const MainMenuTickCallback& cb) {
        if (!SameMenu(win, generation)) return false;
        cb(win, dt);
        return true;
    });
}

} // namespace

bool Init(const InitOptions& opts) {
    if (detail::stopping) return false;
    if (g_initialized) return true;

    std::wstring dir = GetExeDirW();
    std::wstring logName = Utf8ToWide(opts.logFileName.empty() ? "warbfuncs.log" : opts.logFileName);
    if (!StartLog(dir, logName)) return false;
    LOG_INFO("Warbfuncs", "starting (PID=%lu)", GetCurrentProcessId());

    if (!AobScanner::SelectBuild() || (opts.resolveAob && !AobScanner::ResolveAll())) {
        LOG_ERROR("Warbfuncs", "unsupported or modified executable. expected Warband 1.174 GOG or Steam");
        Logger::Shutdown();
        return false;
    }

    auto fail = [] {
        LOG_ERROR("Warbfuncs", "startup failed, rolling back");
        detail::stopping = true;
        Shutdown();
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
    detail::frames = opts.installFrameHook;
    detail::running = true;
    LOG_INFO("Warbfuncs", "initialized");
    return true;
}

bool KeepLoadedAfterFailure() {
    if (Shutdown()) return false;
    // returning FALSE from attach would unload code the game can still call
    LOG_ERROR("Warbfuncs", "startup aborted, keeping the inactive plugin loaded until exit");
    return true;
}

bool Shutdown() {
    if (detail::callbackDepth) return false;
    if (!g_initialized && !detail::stopping) return true;

    detail::stopping = true;
    bool ok = vm::UninstallOpcodeHook();
    ok &= Memory::RemoveDetour(g_initRunHook);
    ok &= Memory::RemoveDetour(g_initOpenHook);
    ok &= Memory::RemoveDetour(g_frameHook);
    ok &= MultiInstance::Uninstall();
    if (!ok) {
        LOG_ERROR("Warbfuncs", "cleanup incomplete, keep the plugin loaded and retry Shutdown");
        return false;
    }

    wb::ModuleData::Reset();
    g_frameCbs.clear();
    g_menuOpenCbs.clear();
    g_menuTickCbs.clear();
    if (g_crashHandler) CrashHandler::Uninstall();
    g_crashHandler = false;
    g_initialized = false;
    detail::ResetEvents();
    detail::frames = false;
    detail::running = false;
    detail::frameNumber = 0;
    Logger::Shutdown();
    detail::stopping = false;
    return true;
}

void OnFrameTick(FrameCallback cb)            { g_frameCbs.push_back(std::move(cb)); }
void OnMainMenuOpen(MainMenuOpenCallback cb)  { g_menuOpenCbs.push_back(std::move(cb)); }
void OnMainMenuTick(MainMenuTickCallback cb)  { g_menuTickCbs.push_back(std::move(cb)); }

} // namespace wbsdk
