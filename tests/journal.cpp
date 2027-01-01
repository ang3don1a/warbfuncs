#include "../src/vm.cpp"
#define DllMain JournalEntry
#include "../examples/campaign_journal/plugin_main.cpp"
#undef DllMain

#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstdio>

namespace fs = std::filesystem;

namespace {
const char* selected;
const char* __attribute__((thiscall)) Selected(void*) { return selected; }

void Module(const fs::path& dir, const char* variables) {
    assert(fs::create_directory(dir));
    std::ofstream(dir / "variables.txt") << variables;
    std::ofstream(dir / "factions.txt") << "factionsfile version 1\n1\nfac_a A\n";
    std::ofstream(dir / "troops.txt") << "troopsfile version 2\n1\ntrp_player Player\n";
    std::ofstream(dir / "parties.txt") << "partiesfile version 1\n1 1\n1 0 0 p_main Main\n";
    std::ofstream(dir / "mission_templates.txt") << "missionsfile version 1\n1\nmst_visit visit 0 0\nVisit\n0 0\n";
}
}

int main(int, char** argv) {
    using namespace wb::addr;
    const auto root = fs::absolute(argv[0]).parent_path() / "Modules";
    const bool ownRoot = fs::create_directory(root);
    const auto a = root / "journal-a", b = root / "journal-b";
    if (fs::exists(a) || fs::exists(b)) return 1;
    Module(a, "town\nother\n");
    Module(b, "other\ntown\n");
    int64_t values[2]{};
    auto* first = values;
    auto* last = values + 2;
    kCurModuleNameStr = reinterpret_cast<uintptr_t>(&selected);
    kRglStringCStr = reinterpret_cast<uintptr_t>(&Selected);
    kGlobalVarsFirstPtr = reinterpret_cast<uintptr_t>(&first);
    kGlobalVarsLastPtr = reinterpret_cast<uintptr_t>(&last);
    wbsdk::detail::running = true;
    vm::g_opHookInstalled = true;
    assert(SetEnvironmentVariableA("WARBFUNCS_WATCH", "town"));
    selected = "journal-a";
    Watch(nullptr);
    assert(vm::Tracing());
    values[0] = 11;
    vm::trace.Sample(1, wb::GetGlobalVar);
    Watch(nullptr); // reopening this menu must not drop history
    auto batch = vm::DrainTrace();
    assert(batch.entries.size() == 1 && batch.entries[0].global == 0);
    values[0] = 12;
    vm::trace.Sample(2, wb::GetGlobalVar);
    selected = "journal-b";
    Watch(nullptr);
    values[0] = 13;
    values[1] = 22;
    batch = vm::DrainTrace();
    assert(batch.entries.size() == 1 && batch.entries[0].global == 1 && batch.entries[0].after == 22);

    selected = "";
    Flush(nullptr, -1, 0);
    assert(!vm::Tracing());
    selected = "journal-a";
    fs::rename(a / "troops.txt", a / "later.txt");
    Watch(nullptr);
    assert(!vm::Tracing());
    fs::rename(a / "later.txt", a / "troops.txt");
    assert(wb::ModuleData::Reload());
    Flush(nullptr, 4, 0);
    assert(vm::Tracing());
    values[0] = 24;
    batch = vm::DrainTrace();
    assert(batch.entries.size() == 1 && batch.entries[0].global == 0);

    selected = "journal-b";
    fs::rename(b / "variables.txt", b / "later.txt");
    Flush(nullptr, -1, 0);
    assert(!vm::Tracing() && wb::ModuleData::Get().loaded);
    retryVariablesAt = 1;
    Flush(nullptr, -1, 0);
    assert(!vm::Tracing() && retryVariablesAt > 1);
    fs::rename(b / "later.txt", b / "variables.txt");
    retryVariablesAt = 1;
    Flush(nullptr, -1, 0);
    assert(vm::Tracing());
    values[1] = 25;
    batch = vm::DrainTrace();
    assert(batch.entries.size() == 1 && batch.entries[0].global == 1 && batch.entries[0].after == 25);
    vm::StopTrace();
    fs::remove_all(a);
    fs::remove_all(b);
    if (ownRoot) fs::remove(root);
    std::puts("journal menu reopen, module switch and delayed tables passed");
}
