#include "wbsdk/multi_instance.h"
#include "wbsdk/addresses.h"
#include "wbsdk/logger.h"
#include "wbsdk/memory.h"
#include "wbsdk/types.h"

#include <windows.h>
#include <vector>
#include <cstring>
#include "wbsdk/aob_scanner.h"

namespace wbsdk {
namespace {

TrampolineHook g_loadConfigHook{};
TrampolineHook g_writeConfigHook{};
TrampolineHook g_launcherDlgHook{};
MultiInstanceOptions g_opts{};
bool g_installed = false;

struct Change {
    uintptr_t address;
    std::vector<uint8_t> before;
    std::vector<uint8_t> after;
};

std::vector<Change> g_changes;

bool Apply(Change change) {
    if (!Memory::PatchBytes(change.address, change.before, change.after)) return false;
    g_changes.push_back(std::move(change));
    return true;
}

std::vector<uint8_t> PointerBytes(uintptr_t value) {
    std::vector<uint8_t> bytes(sizeof(value));
    std::memcpy(bytes.data(), &value, sizeof(value));
    return bytes;
}

using ShowWindowFn       = BOOL(WINAPI*)(HWND, int);
using SetForegroundWinFn = BOOL(WINAPI*)(HWND);
using SetActiveWinFn     = HWND(WINAPI*)(HWND);
using LoadConfigFn       = void(__cdecl*)();
using WriteConfigFn      = void(__attribute__((thiscall))*)(void*, void*);
using DlgProcFn          = INT_PTR(CALLBACK*)(HWND, UINT, WPARAM, LPARAM);

ShowWindowFn       g_origShowWindow       = nullptr;
SetForegroundWinFn g_origSetForegroundWin = nullptr;
SetActiveWinFn     g_origSetActiveWin     = nullptr;

BOOL WINAPI HookedShowWindow(HWND hwnd, int nCmdShow) {
    if (nCmdShow != SW_HIDE) {
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        nCmdShow = SW_SHOWNOACTIVATE;
    }
    return g_origShowWindow ? g_origShowWindow(hwnd, nCmdShow) : TRUE;
}

BOOL WINAPI HookedSetForegroundWindow(HWND) { return TRUE; }
HWND WINAPI HookedSetActiveWindow(HWND hwnd) { return hwnd; }

struct {
    int windowed, music, sound;
    bool loaded;
} g_saved{};

void RestoreOptions(void* cfg) {
    using namespace wb::addr::config_off;
    if (g_opts.forceWindowed) wb::Field<int>(cfg, kStartWindowed) = g_saved.windowed;
    if (g_opts.forceMute) {
        wb::Field<int>(cfg, kDisableMusic) = g_saved.music;
        wb::Field<int>(cfg, kDisableSound) = g_saved.sound;
    }
}

void __cdecl HookedLoadRglConfig() {
    using namespace wb::addr::config_off;
    auto* cfg = reinterpret_cast<void*>(wb::addr::kConfigManager);
    // the launcher reads this twice. a missing line can leave the old value alone
    if (g_saved.loaded) RestoreOptions(cfg);
    g_loadConfigHook.Original<LoadConfigFn>()();
    auto& windowed = wb::Field<int>(cfg, kStartWindowed);
    auto& music = wb::Field<int>(cfg, kDisableMusic);
    auto& sound = wb::Field<int>(cfg, kDisableSound);
    g_saved = {windowed, music, sound, true};
    if (g_opts.forceWindowed) windowed = 1;
    if (g_opts.forceMute) music = sound = 1;
    LOG_INFO("MULTI", "load_rgl_config override applied (windowed=%d mute=%d)",
             g_opts.forceWindowed ? 1 : 0, g_opts.forceMute ? 1 : 0);
}

void __attribute__((thiscall)) HookedWriteRglConfig(void* cfg, void* file) {
    auto write = g_writeConfigHook.Original<WriteConfigFn>();
    if (!g_saved.loaded || cfg != reinterpret_cast<void*>(wb::addr::kConfigManager))
        return write(cfg, file);

    // Warband saves before DLL detach. the last field written in 1.174 is an int at +0x158
    alignas(int) uint8_t copy[0x15c];
    std::memcpy(copy, cfg, sizeof(copy));
    RestoreOptions(copy);
    write(copy, file);
}

INT_PTR CALLBACK HookedLauncherDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    INT_PTR res = g_launcherDlgHook.Original<DlgProcFn>()(hDlg, uMsg, wParam, lParam);
    if (uMsg == WM_INITDIALOG) {
        SetWindowPos(hDlg, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        LOG_INFO("MULTI", "launcher WM_INITDIALOG -> auto-clicking Play (0x405)");
        PostMessageA(hDlg, WM_COMMAND, 0x405, 0);
    }
    return res;
}

template <typename Fn>
bool PatchIatSlot(uintptr_t slotVa, Fn replacement, Fn* outOriginal) {
    auto** slot = reinterpret_cast<Fn*>(slotVa);
    DWORD oldProt = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProt)) return false;
    *outOriginal = *slot;
    *slot = replacement;
    DWORD dummy = 0;
    VirtualProtect(slot, sizeof(void*), oldProt, &dummy);
    return true;
}

template <typename Fn>
bool RestoreSlot(uintptr_t slot, Fn replacement, Fn& original) {
    if (!original) return true;
    if (*reinterpret_cast<Fn*>(slot) != replacement) return false;
    Fn unused = nullptr;
    if (!PatchIatSlot(slot, original, &unused)) return false;
    original = nullptr;
    return true;
}

} // namespace

bool MultiInstance::Install(const MultiInstanceOptions& opts) {
    if (g_installed || !AobScanner::SelectBuild()) return false;
    g_opts = opts;
    const bool steam = AobScanner::Build() == GameBuild::Steam1174;
    using Bytes = std::vector<uint8_t>;
    auto fail = [] { Uninstall(); return false; };

    if (opts.unlockMultiInstance && !Apply({wb::addr::kPatchCreateMutexName,
        steam ? Bytes{0x68, 0x14, 0x1A, 0x82, 0} : Bytes{0x68, 0xBC, 0xC1, 0x81, 0},
        {0x6A, 0, 0x90, 0x90, 0x90}})) return fail();

    if (opts.forceWindowed || opts.forceMute) {
        const Bytes writer{0x81, 0xEC, 0, 1, 0, 0};
        if (!Memory::InstallDetour(wb::addr::kWriteRglConfig,
                reinterpret_cast<void*>(&HookedWriteRglConfig), writer.size(), writer,
                g_writeConfigHook)) return fail();
        const Bytes config = steam ? Bytes{0x56, 0x68, 0x4C, 0x15, 0x7C, 0}
                                   : Bytes{0x56, 0x68, 0xFC, 0xC4, 0x7B, 0};
        if (!Memory::InstallDetour(wb::addr::kLoadRglConfig,
                reinterpret_cast<void*>(&HookedLoadRglConfig), config.size(), config,
                g_loadConfigHook)) return fail();
    }

    if (opts.skipLauncherAndIntro) {
        g_launcherDlgHook.trampoline = reinterpret_cast<void*>(wb::addr::kLauncherDialogProc);
        if (!Apply({wb::addr::kLauncherDialogSlot, PointerBytes(wb::addr::kLauncherDialogProc),
                    PointerBytes(reinterpret_cast<uintptr_t>(&HookedLauncherDlgProc))})) return fail();
        const Change intro = steam
            ? Change{wb::addr::kPatchSkipBinkIntro, {0x8D, 0x8C, 0x24, 0xB4, 3, 0, 0},
                     {0xE9, 0x11, 1, 0, 0, 0x90, 0x90}}
            : Change{wb::addr::kPatchSkipBinkIntro, {0x8B, 0x1D, 0xEC, 0x91, 0x7B, 0},
                     {0xE9, 0x25, 1, 0, 0, 0x90}};
        if (!Apply(intro) ||
            !PatchIatSlot(wb::addr::kIatShowWindow, &HookedShowWindow, &g_origShowWindow) ||
            !PatchIatSlot(wb::addr::kIatSetForegroundWin, &HookedSetForegroundWindow, &g_origSetForegroundWin) ||
            !PatchIatSlot(wb::addr::kIatSetActiveWin, &HookedSetActiveWindow, &g_origSetActiveWin))
            return fail();
    }
    g_installed = true;
    return true;
}

bool MultiInstance::Uninstall() {
    bool ok = Memory::RemoveDetour(g_loadConfigHook);
    if (ok) {
        if (g_saved.loaded) RestoreOptions(reinterpret_cast<void*>(wb::addr::kConfigManager));
        g_saved = {};
        ok = Memory::RemoveDetour(g_writeConfigHook);
    }
    ok &= RestoreSlot(wb::addr::kIatSetActiveWin, &HookedSetActiveWindow, g_origSetActiveWin);
    ok &= RestoreSlot(wb::addr::kIatSetForegroundWin, &HookedSetForegroundWindow, g_origSetForegroundWin);
    ok &= RestoreSlot(wb::addr::kIatShowWindow, &HookedShowWindow, g_origShowWindow);

    // keep failed entries for the next shutdown attempt
    for (size_t i = g_changes.size(); i-- > 0;) {
        auto& change = g_changes[i];
        if (Memory::PatchBytes(change.address, change.after, change.before))
            g_changes.erase(g_changes.begin() + i);
        else
            ok = false;
    }
    if (ok) g_launcherDlgHook = {};
    g_installed = !ok;
    return ok;
}

} // namespace wbsdk
