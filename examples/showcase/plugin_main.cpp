#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <warbfuncs.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace {

constexpr uint32_t kOpCustomAdd = 5001u;

void* g_menuBtn = nullptr;
void* g_closeBtn = nullptr;
void* g_moduleBtn = nullptr;
void* g_statusLabel = nullptr;
warbfuncs::ui::ParchmentPanel g_panel;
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
        warbfuncs::ui::SetText(g_statusLabel, "Could not read module tables", 0xFF7C2525u);
        return false;
    }
    char message[128];
    auto centers = std::count(mod.centerMask.begin(), mod.centerMask.end(), 1);
    std::snprintf(message, sizeof(message), "%s / %d factions / %d centers",
                  mod.moduleName.c_str(), mod.totalFactions, static_cast<int>(centers));
    warbfuncs::ui::SetText(g_statusLabel, message, 0xFF1A0E06u);
    return true;
}

void RunLiveSmokeProbe() {
    if (!g_autoplay || g_smokeLogged) return;
    g_smokeLogged = true;

    int itemCount = warbfuncs::items::Count();
    auto itm1 = warbfuncs::items::Get(1);
    auto sword = warbfuncs::items::GetById("itm_sword_medieval_b_small");
    if (!sword) sword = warbfuncs::items::GetById("sword_medieval_b_small");
    int scriptCount = warbfuncs::vm::GetScriptCount();
    int startScript = warbfuncs::vm::FindScriptById("game_start");
    void* d3dDev = warbfuncs::render::GetD3D9Device();
    void* backBuf = warbfuncs::render::GetBackBufferSurface();

    const wb::ModuleInfo& mod = wb::ModuleData::Get();

    // leave both registers as we found them.
    int64_t prevReg = warbfuncs::vm::GetReg(120);
    warbfuncs::vm::SetReg(120, 421337);
    int64_t readBack = warbfuncs::vm::GetReg(120);
    warbfuncs::vm::SetReg(120, prevReg);

    const auto prevString = warbfuncs::vm::GetStringReg(60);
    warbfuncs::vm::SetStringReg(60, "warbfuncs_ok");
    std::string s60 = warbfuncs::vm::GetStringReg(60);
    warbfuncs::vm::SetStringReg(60, prevString.c_str());
    const bool restored = warbfuncs::vm::GetReg(120) == prevReg && warbfuncs::vm::GetStringReg(60) == prevString;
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
        d3dDev != nullptr && readBack == 421337 && s60 == "warbfuncs_ok" &&
        mod.totalFactions == 34 && mod.mstFlags.size() == 50 && g_menuBtn != nullptr) {
        LOG_INFO("Showcase", "SDK_SMOKE_PASS");
    } else {
        LOG_WARN("Showcase", "SDK_SMOKE_INCOMPLETE");
    }
}

void OpenShowcasePanel() {
    if (g_panel.IsOpen()) return;
    if (!g_panel.Open("warbfuncs_showcase_panel", 0.34f, 0.16f, 0.52f, 0.46f)) return;

    g_panel.AddTitle("warbfuncs_title", "Warbfuncs / Warband 1.174", 0.39f);

    char line1[160];
    std::snprintf(line1, sizeof(line1), "Items: %d   |   Scripts: %d   |   D3D9: 0x%p",
                  warbfuncs::items::Count(), warbfuncs::vm::GetScriptCount(), warbfuncs::render::GetD3D9Device());
    g_panel.AddLabel("warbfuncs_l1", line1, 0.04f, 0.32f, 0.017f);

    auto sword = warbfuncs::items::GetById("itm_sword_medieval_b_small");
    if (!sword) sword = warbfuncs::items::GetById("sword_medieval_b_small");
    char line2[160];
    std::snprintf(line2, sizeof(line2), "%s (price %d, swing %d, len %d)",
                  sword ? sword.Name() : "n/a",
                  sword ? sword.Value() : 0,
                  sword ? sword.SwingDamage() : 0,
                  sword ? sword.WeaponLength() : 0);
    g_panel.AddLabel("warbfuncs_l2", line2, 0.04f, 0.27f, 0.017f);

    g_statusLabel = g_panel.AddLabel("warbfuncs_status", "Custom opcode 5001 registered (op_add)",
                                     0.04f, 0.21f, 0.017f, 0xFF1F4E1Fu);

    g_moduleBtn = g_panel.AddButton("warbfuncs_btn_module", "Module Info", 0.08f, 0.10f, 0.020f);
    g_closeBtn  = g_panel.AddButton("warbfuncs_btn_close", "Close", 0.36f, 0.10f, 0.020f);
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
    g_menuBtn = warbfuncs::ui::AddMainMenuButton(initialWin, "warbfuncs_btn_main", "Warbfuncs", 0.32f);
    RunLiveSmokeProbe();
}

void OnMenuTick(void* /*initialWin*/, float /*dt*/) {
    if (g_menuBtn && warbfuncs::ui::IsClicked(g_menuBtn)) {
        if (g_panel.IsOpen()) CloseShowcasePanel();
        else OpenShowcasePanel();
    }
    if (g_panel.IsOpen()) {
        if (g_moduleBtn && warbfuncs::ui::IsClicked(g_moduleBtn)) {
            ShowModuleInfo();
        }
        if (g_closeBtn && warbfuncs::ui::IsClicked(g_closeBtn)) {
            CloseShowcasePanel();
        }
    }
}

bool InitPlugin() {
    warbfuncs::InitOptions opts;
    opts.logFileName = "warbfuncs.log";
    char autoPlay[8] = {};
    DWORD length = GetEnvironmentVariableA("WARBFUNCS_AUTOPLAY", autoPlay, sizeof(autoPlay));
    if (!length) length = GetEnvironmentVariableA("WARBAND_SDK_AUTOPLAY", autoPlay, sizeof(autoPlay));
    if (length == 1 && autoPlay[0] == '1') {
        g_autoplay = true;
        opts.multi.unlockMultiInstance = true;
        opts.multi.skipLauncherAndIntro = true;
        opts.multi.forceWindowed = true;
        opts.multi.forceMute = true;
    }

    if (!warbfuncs::Init(opts)) return false;

    // (5001, destination, a, b)
    if (!warbfuncs::vm::RegisterOpcode(kOpCustomAdd, [](const warbfuncs::vm::OpcodeContext& ctx) -> bool {
        if (ctx.NumArgs() != 3) return false;
        uint64_t a = ctx.ReadArg(1);
        uint64_t b = ctx.ReadArg(2);
        ctx.SetReturn(static_cast<int64_t>(a + b));
        return true;
    })) {
        LOG_ERROR("Showcase", "could not register opcode 5001");
        warbfuncs::Shutdown();
        return false;
    }

    warbfuncs::OnMainMenuOpen(OnMenuOpen);
    warbfuncs::OnMainMenuTick(OnMenuTick);
    warbfuncs::OnFrameTick([](wb::Game*, int top, float) {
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
        warbfuncs::Shutdown();
    }
    return TRUE;
}
