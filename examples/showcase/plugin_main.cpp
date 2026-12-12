#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "wbsdk/sdk.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {

constexpr uint32_t kOpCustomAdd = 5001u;

void* g_menuBtn = nullptr;
void* g_closeBtn = nullptr;
void* g_moduleBtn = nullptr;
void* g_statusLabel = nullptr;
wbsdk::ui::ParchmentPanel g_panel;
bool g_smokeLogged = false;
bool g_autoplay = false;

void OpenShowcasePanel();
void CloseShowcasePanel() {
    g_panel.Close();
    g_closeBtn = g_moduleBtn = g_statusLabel = nullptr;
}

bool ShowModuleInfo() {
    if (!g_statusLabel) return false;
    const auto& mod = wb::ModuleData::Get();
    if (!mod.loaded) {
        wbsdk::ui::SetText(g_statusLabel, "Could not read module tables", 0xFF7C2525u);
        return false;
    }
    char message[128];
    auto centers = std::count(mod.centerMask.begin(), mod.centerMask.end(), 1);
    std::snprintf(message, sizeof(message), "%s / %d factions / %d centers",
                  mod.moduleName.c_str(), mod.totalFactions, static_cast<int>(centers));
    wbsdk::ui::SetText(g_statusLabel, message, 0xFF1A0E06u);
    return true;
}

void RunLiveSmokeProbe() {
    if (!g_autoplay || g_smokeLogged) return;
    g_smokeLogged = true;

    int itemCount = wbsdk::items::Count();
    auto itm1 = wbsdk::items::Get(1);
    auto sword = wbsdk::items::GetById("itm_sword_medieval_b_small");
    if (!sword) sword = wbsdk::items::GetById("sword_medieval_b_small");
    int scriptCount = wbsdk::vm::GetScriptCount();
    int startScript = wbsdk::vm::FindScriptById("game_start");
    void* d3dDev = wbsdk::render::GetD3D9Device();
    void* backBuf = wbsdk::render::GetBackBufferSurface();

    const wb::ModuleInfo& mod = wb::ModuleData::Get();

    // leave both registers as we found them.
    int64_t prevReg = wbsdk::vm::GetReg(120);
    wbsdk::vm::SetReg(120, 421337);
    int64_t readBack = wbsdk::vm::GetReg(120);
    wbsdk::vm::SetReg(120, prevReg);

    const auto prevString = wbsdk::vm::GetStringReg(60);
    wbsdk::vm::SetStringReg(60, "wbsdk_ok");
    std::string s60 = wbsdk::vm::GetStringReg(60);
    wbsdk::vm::SetStringReg(60, prevString.c_str());
    const bool restored = wbsdk::vm::GetReg(120) == prevReg && wbsdk::vm::GetStringReg(60) == prevString;
    OpenShowcasePanel();
    const bool panel = g_panel.IsOpen() && g_closeBtn && g_moduleBtn && ShowModuleInfo();
    CloseShowcasePanel();
    LOG_INFO("Showcase", "panel=%d registers_restored=%d", panel, restored);

    LOG_INFO("Showcase",
             "items=%d itm[1]=(id='%s' name='%s') sword=(id='%s' name='%s' val=%d wt=%.2f spd=%d len=%d thr=%d swg=%d ab=%d)",
             itemCount,
             itm1 ? itm1.Id() : "<null>", itm1 ? itm1.Name() : "<null>",
             sword ? sword.Id() : "<miss>", sword ? sword.Name() : "<miss>",
             sword ? sword.Value() : -1,
             sword ? sword.Weight() : -1.0f,
             sword ? sword.SpeedRating() : -1,
             sword ? sword.WeaponLength() : -1,
             sword ? sword.ThrustDamage() : -1,
             sword ? sword.SwingDamage() : -1,
             sword ? sword.Abundance() : -1);

    LOG_INFO("Showcase",
             "scripts=%d game_start=%d d3d9=0x%p backbuf=0x%p mod='%s'(loaded=%d fac=%d lords=%d..%d mst=%zu) vmReg=%lld s60='%s'",
             scriptCount, startScript, d3dDev, backBuf, mod.moduleName.c_str(), mod.loaded ? 1 : 0,
             mod.totalFactions, mod.lordFirst, mod.lordLast, mod.mstFlags.size(),
             static_cast<long long>(readBack), s60.c_str());

    bool swordOk = sword && sword.Value() == 152 && sword.WeaponLength() == 85 &&
                   sword.SwingDamage() == 26 && sword.SpeedRating() == 102;
    if (panel && restored && backBuf && mod.loaded && mod.manhunterTroopNo == 123 &&
        mod.HasCenter(21) && mod.HasCenter(200) && !mod.HasCenter(201) &&
        itemCount == 620 && swordOk && scriptCount == 610 && startScript == 0 &&
        d3dDev != nullptr && readBack == 421337 && s60 == "wbsdk_ok" &&
        mod.totalFactions == 34 && mod.mstFlags.size() == 50 && g_menuBtn != nullptr) {
        LOG_INFO("Showcase", "SDK_SMOKE_PASS");
    } else {
        LOG_WARN("Showcase", "SDK_SMOKE_INCOMPLETE");
    }
}

void OpenShowcasePanel() {
    if (g_panel.IsOpen()) return;
    if (!g_panel.Open("wbsdk_showcase_panel", 0.34f, 0.16f, 0.52f, 0.46f)) return;

    g_panel.AddTitle("wbsdk_title", "Warband 1.174 Native SDK", 0.39f);

    char line1[160];
    std::snprintf(line1, sizeof(line1), "Items: %d   |   Scripts: %d   |   D3D9: 0x%p",
                  wbsdk::items::Count(), wbsdk::vm::GetScriptCount(), wbsdk::render::GetD3D9Device());
    g_panel.AddLabel("wbsdk_l1", line1, 0.04f, 0.32f, 0.017f);

    auto sword = wbsdk::items::GetById("itm_sword_medieval_b_small");
    if (!sword) sword = wbsdk::items::GetById("sword_medieval_b_small");
    char line2[160];
    std::snprintf(line2, sizeof(line2), "%s (price %d, swing %d, len %d)",
                  sword ? sword.Name() : "n/a",
                  sword ? sword.Value() : 0,
                  sword ? sword.SwingDamage() : 0,
                  sword ? sword.WeaponLength() : 0);
    g_panel.AddLabel("wbsdk_l2", line2, 0.04f, 0.27f, 0.017f);

    g_statusLabel = g_panel.AddLabel("wbsdk_status", "Custom opcode 5001 registered (op_add)",
                                     0.04f, 0.21f, 0.017f, 0xFF1F4E1Fu);

    g_moduleBtn = g_panel.AddButton("wbsdk_btn_module", "Module Info", 0.08f, 0.10f, 0.020f);
    g_closeBtn  = g_panel.AddButton("wbsdk_btn_close", "Close", 0.36f, 0.10f, 0.020f);
}

void ForgetMenu() {
    g_menuBtn = nullptr;
    g_panel.DetachAfterClear();
    g_closeBtn = nullptr;
    g_moduleBtn = nullptr;
    g_statusLabel = nullptr;
}

void OnMenuOpen(void* initialWin) {
    ForgetMenu();
    g_menuBtn = wbsdk::ui::AddMainMenuButton(initialWin, "wbsdk_btn_main", "SDK Info", 0.32f);
    RunLiveSmokeProbe();
}

void OnMenuTick(void* /*initialWin*/, float /*dt*/) {
    if (g_menuBtn && wbsdk::ui::IsClicked(g_menuBtn)) {
        if (g_panel.IsOpen()) CloseShowcasePanel();
        else OpenShowcasePanel();
    }
    if (g_panel.IsOpen()) {
        if (g_moduleBtn && wbsdk::ui::IsClicked(g_moduleBtn)) {
            ShowModuleInfo();
        }
        if (g_closeBtn && wbsdk::ui::IsClicked(g_closeBtn)) {
            CloseShowcasePanel();
        }
    }
}

bool InitPlugin() {
    wbsdk::InitOptions opts;
    opts.logFileName = "warband_sdk.log";
    char autoPlay[8] = {};
    if (GetEnvironmentVariableA("WARBAND_SDK_AUTOPLAY", autoPlay, sizeof(autoPlay)) == 1 && autoPlay[0] == '1') {
        g_autoplay = true;
        opts.multi.unlockMultiInstance = true;
        opts.multi.skipLauncherAndIntro = true;
        opts.multi.forceWindowed = true;
        opts.multi.forceMute = true;
    }

    if (!wbsdk::Init(opts)) return false;

    // (5001, destination, a, b)
    if (!wbsdk::vm::RegisterOpcode(kOpCustomAdd, [](const wbsdk::vm::OpcodeContext& ctx) -> bool {
        if (ctx.NumArgs() != 3) return false;
        uint64_t a = ctx.ReadArg(1);
        uint64_t b = ctx.ReadArg(2);
        ctx.SetReturn(static_cast<int64_t>(a + b));
        return true;
    })) {
        LOG_ERROR("Showcase", "could not register opcode 5001");
        wbsdk::Shutdown();
        return false;
    }

    wbsdk::OnMainMenuOpen(OnMenuOpen);
    wbsdk::OnMainMenuTick(OnMenuTick);
    wbsdk::OnFrameTick([](wb::Game*, int top, float) {
        constexpr auto menu = wb::GameWindowType::Initial;
        if (g_menuBtn && top != static_cast<int>(menu) && !wb::IsWindowOpen(menu)) ForgetMenu();
    });
    LOG_INFO("Showcase", "plugin ready");
    return true;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hInst);
        if (!InitPlugin()) return FALSE;
    } else if (reason == DLL_PROCESS_DETACH) {
        ForgetMenu();
        wbsdk::Shutdown();
    }
    return TRUE;
}
