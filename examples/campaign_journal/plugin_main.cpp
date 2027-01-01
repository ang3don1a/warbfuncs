#include <warbfuncs.h>

#include <windows.h>
#include <filesystem>
#include <sstream>
#include <string>

namespace {
namespace sdk = warbfuncs;
namespace vm = warbfuncs::vm;

void Journal(const sdk::Event& e) {
    using Kind = sdk::EventKind;
    switch (e.kind) {
        case Kind::WindowChanged:
            LOG_INFO("window", "%s -> %s", wb::WindowTypeName(e.previousWindow), wb::WindowTypeName(e.window));
            return;
        case Kind::CampaignEnter:
            LOG_INFO("campaign", "entered #%llu", e.campaign);
            return;
        case Kind::CampaignLeave:
            LOG_INFO("campaign", "left #%llu", e.campaign);
            return;
        case Kind::MissionEnter: case Kind::MissionLeave: {
            const auto& index = wb::ModuleData::Index();
            auto* mst = index.Find(wb::Table::Mission, e.missionTemplate);
            LOG_INFO("scene", "%s %s (%d)", e.kind == Kind::MissionEnter ? "entered" : "left",
                     mst ? mst->id.c_str() : "unknown", e.missionTemplate);
            return;
        }
    }
}

std::string watchedModule;
bool waitingForTables = false;
ULONGLONG retryVariablesAt = 0;

void StartWatch() {
    if (watchedModule.empty()) return;
    const auto& mod = wb::ModuleData::Get();
    if (!mod.loaded) return;

    // variables.txt is optional for Index(). the journal needs it though
    if (retryVariablesAt) {
        auto now = GetTickCount64();
        if (now < retryVariablesAt) return;
        retryVariablesAt = now + 1000;
        std::error_code ec;
        if (!std::filesystem::file_size(mod.moduleDir + "\\variables.txt", ec) || ec) return;
        retryVariablesAt = 0;
        if (!wb::ModuleData::Reload()) return;
    }
    const auto& index = wb::ModuleData::Index();
    if (index.error.empty() && index.Symbols(wb::Table::Global).empty()) {
        LOG_WARN("watch", "waiting for variables.txt in %s", watchedModule.c_str());
        retryVariablesAt = GetTickCount64() + 1000;
        return;
    }
    waitingForTables = false;
    if (!index.error.empty()) {
        LOG_WARN("watch", "%s", index.error.c_str());
        return;
    }
    char names[1024]{};
    DWORD len = GetEnvironmentVariableA("WARBFUNCS_WATCH", names, sizeof(names));
    if (len >= sizeof(names)) {
        LOG_WARN("watch", "WARBFUNCS_WATCH too long");
        return;
    }
    std::istringstream list(len ? names : "g_encountered_party,current_town,g_player_is_captive");
    vm::TraceOptions opts;
    std::string name;
    while (std::getline(list, name, ',')) {
        int id = index.FindGlobal(name);
        if (id < 0) LOG_WARN("watch", "unknown global '%s'", name.c_str());
        else {
            LOG_INFO("watch", "%d %s", id, name.c_str());
            opts.globals.push_back(id);
        }
    }
    if (opts.globals.empty()) return;
    if (!vm::StartTrace(opts)) LOG_WARN("watch", "couldn't start trace (max 16 distinct globals)");
    else LOG_INFO("watch", "recording %s", watchedModule.c_str());
}

void Watch(void*) {
    const char* current = wb::GetSelectedModuleName();
    if (vm::Tracing()) {
        if (watchedModule == current) return;
        // #341 is current_town in Native and g_prisoner_recruit_size in VC
        vm::StopTrace();
        auto dropped = vm::DrainTrace();
        LOG_WARN("watch", "left %s, discarded %zu buffered entries (%llu overwritten)",
                 watchedModule.c_str(), dropped.entries.size(), dropped.overwritten);
    }
    watchedModule = current;
    retryVariablesAt = 0;
    waitingForTables = true;
    StartWatch();
}

void Flush(wb::Game*, int, float) {
    if (!vm::Tracing() && !waitingForTables) return;
    if (watchedModule != wb::GetSelectedModuleName()) {
        Watch(nullptr);
        return;
    }
    if (waitingForTables) StartWatch();
    if (!vm::Tracing()) return;
    auto batch = vm::DrainTrace();
    if (batch.overwritten) LOG_WARN("watch", "%llu entries lost", batch.overwritten);
    if (batch.entries.empty()) return;
    const auto& index = wb::ModuleData::Index();
    for (auto& e : batch.entries) {
        if (e.kind == vm::TraceEntry::Error) {
            LOG_WARN("vm", "frame=%llu opcode=%u site=%016llx error counter increased", e.frame, e.opcode, e.site);
            continue;
        }
        const auto* sym = index.Find(wb::Table::Global, e.global);
        auto* name = sym ? sym->id.c_str() : "?";
        if (e.kind == vm::TraceEntry::Between)
            LOG_INFO("watch", "frame=%llu $%s %lld -> %lld (between samples)", e.frame, name, e.before, e.after);
        else
            LOG_INFO("watch", "frame=%llu $%s %lld -> %lld opcode=%u site=%016llx",
                     e.frame, name, e.before, e.after, e.opcode, e.site);
    }
}

bool Start() {
    sdk::InitOptions opts;
    opts.logFileName = "campaign-journal-{pid}.log";
    if (!sdk::Init(opts)) return false;
    if (!sdk::OnEvent(Journal)) return false;
    sdk::OnMainMenuOpen(Watch);
    sdk::OnFrameTick(Flush);
    return true;
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        if (!Start()) return warbfuncs::KeepLoadedAfterFailure();
    }
    if (reason == DLL_PROCESS_DETACH) warbfuncs::Shutdown();
    return TRUE;
}
