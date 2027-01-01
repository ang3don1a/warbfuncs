#include "wbsdk/sdk.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace {
const char* selected = "";
const char* __attribute__((thiscall)) SelectedModule(void*) { return selected; }

void CheckSelection(const fs::path& root, const fs::path& tables) {
    namespace mod = wb::ModuleData;
    wb::addr::kRglStringCStr = reinterpret_cast<uintptr_t>(&SelectedModule);
    wb::addr::kCurModuleNameStr = reinterpret_cast<uintptr_t>(&selected);
    const bool ownRoot = fs::create_directory(root);
    const auto a = root / "sdk-test-first";
    const auto b = root / "sdk-test-second";
    if (fs::exists(a) || fs::exists(b)) throw std::runtime_error("test module already exists");
    fs::copy(tables, a, fs::copy_options::recursive);
    assert(!mod::Get().loaded);
    std::ofstream(a / "variables.txt") << "first\n";
    selected = "sdk-test-first";
    assert(mod::Index().FindGlobal("first") == 0);
    assert(mod::Get().loaded && mod::Get().moduleName == selected);
    selected = "sdk-test-second";
    assert(!mod::Get().loaded && !mod::IsCenterPartyNo(3));
    fs::copy(tables, b, fs::copy_options::recursive);
    std::this_thread::sleep_for(std::chrono::milliseconds(1050));
    assert(mod::Get().loaded && mod::Get().moduleName == selected);
    std::ofstream(b / "variables.txt") << "other\nfirst\n";
    assert(mod::Reload());
    assert(mod::Index().FindGlobal("first") == 1);
    selected = "sdk-test-first";
    assert(mod::IsCenterPartyNo(3) && mod::Get().moduleName == selected);
    assert(mod::Index().FindGlobal("first") == 0);
    selected = "";
    assert(!mod::Get().loaded);
    mod::Reset();
    fs::remove_all(a);
    fs::remove_all(b);
    if (ownRoot) fs::remove(root);
    std::puts("early module read, switching and retry passed");
}
} // namespace

int main(int argc, char** argv) {
    namespace vm = wbsdk::vm;
    assert(!wbsdk::Init());
    assert(!wbsdk::Init({.resolveAob = false}));
    assert(!vm::RegisterOpcode(5001, {}));
    assert(!vm::RegisterOpcode(5001, [](auto&) { return true; }));
    assert(!vm::CallScript(0, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}));
    assert(vm::GetReg(-1) == 0 && vm::GetPosReg(128) == nullptr);
    assert(!wb::IsKeyDown(-1) && !wb::IsKeyJustPressed(256));
    vm::Operation op{};
    op.numOperands = 17;
    int tag = 23;
    assert(vm::OpcodeContext{&op}.ReadArg(16, &tag) == 0 && tag == 0);
    std::puts("unsupported host and VM checks passed");

    auto dir = fs::current_path() / "test-module";
    if (!fs::create_directory(dir)) return 1;
    auto read = [&] { return wb::ModuleData::ReadDirectory(dir.string()); };
    assert(!read().loaded);
    std::ofstream(dir / "factions.txt") << "factionsfile version 1\n2\nfac_a A 0 1\n0 fac_player_faction B 0 2\n";
    std::ofstream(dir / "mission_templates.txt") << "missionsfile version 1\n1\nmst_lead_charge test\n";
    std::ofstream(dir / "troops.txt") << "troopsfile version 2\n2\ntrp_npc X\ntrp_npc123 Y\n";
    auto parties = dir / "parties.txt";
    std::ofstream(parties) << "partiesfile version 1\n3 3\n1 0 3 p_town_a\n1 1 4 p_mine\n1 2 8 p_village_b\n";
    CheckSelection(fs::absolute(argv[0]).parent_path() / "Modules", dir);
    for (auto file : {"factions.txt", "parties.txt", "troops.txt", "mission_templates.txt"}) {
        std::ifstream in(dir / file, std::ios::binary);
        std::string body((std::istreambuf_iterator<char>(in)), {});
        in.close();
        std::ofstream(dir / file, std::ios::binary) << "\xef\xbb\xbf" << body;
        wb::ModuleIndex index;
        assert(index.Read(dir) && read().loaded);
    }
    auto info = read();
    assert(wb::ModuleData::ReadDirectory(dir.string() + "/\\").moduleName == "test-module");
    assert(info.loaded && info.facPlayerFaction == 1 && info.companionFirst == 1);
    assert(info.manhunterTroopNo == -1 && info.lordFirst == -1);
    assert(info.HasCenter(3) && info.HasCenter(8) && !info.HasCenter(4) && !info.HasCenter(-1));
    std::ofstream(parties) << "partiesfile version 1\n1 1\n1 0 0 p_main_party\n";
    info = read();
    assert(info.loaded && !info.HasCenter(21) && info.centerFirst == -1);
    std::ofstream(parties) << "partiesfile version 1\n2 2\n1 0 0 p_town_a\n";
    assert(!read().loaded);
    std::ofstream(parties, std::ios::app) << "1 1 0 p_village_b\n";
    assert(!read().loaded);
    fs::remove_all(dir);
    std::puts("sparse, empty, missing, truncated and duplicate table checks passed");

    if (argc == 2) {
        info = wb::ModuleData::ReadDirectory(argv[1]);
        assert(info.loaded && info.totalFactions == 34 && info.mstFlags.size() == 50);
        assert(info.manhunterTroopNo == 123);
        assert(info.centerFirst == 21 && info.centerLast == 200);
        assert(std::count(info.centerMask.begin(), info.centerMask.end(), 1) == 180);
        for (int i = 0; i < 240; ++i) assert(info.HasCenter(i) == (i >= 21 && i <= 200));
        std::puts("Native passed, 180 centers from 21 to 200");
    }
}
