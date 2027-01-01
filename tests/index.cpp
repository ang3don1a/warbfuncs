#include "wbsdk/index.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace wb;

void Fixture(const fs::path& dir) {
    std::ofstream(dir / "variables.txt") << "town\nplayer\n";
    std::ofstream(dir / "scripts.txt") << "scriptsfile version 1\n2\nstart -1\n"
        "3 2133 2 144115188075855872 12 31 2 144115188075855872 144115188075855872 1 1 936748722493063169\n"
        "nested -1\n1 2133 2 144115188075855872 12\n";
    std::ofstream(dir / "parties.txt") << "partiesfile version 1\n2 2\n1 0 9 p_far Far\n1 1 0 p_main Main\n";
    std::ofstream(dir / "factions.txt") << "factionsfile version 1\n1\nfac_kingdom Kingdom\n";
    std::ofstream(dir / "troops.txt") << "troopsfile version 2\n1\ntrp_player Player\n";
    std::ofstream(dir / "menus.txt") << "menusfile version 1\n1\nmenu_town 0 Town none 0 1\n"
        "mno_back 0 Back 1 2133 2 144115188075855873 0 .\n";
    std::ofstream(dir / "mission_templates.txt") << "missionsfile version 1\n1\nmst_visit visit 0 0\nTavern\n\n0 1\n"
        "1 0 0 0 1 31 2 144115188075855872 0\n";
    std::ofstream(dir / "presentations.txt") << "presentationsfile version 1\n1\nprsnt_test 1 0 1\n-60 0\n";
    std::ofstream(dir / "conversation.txt") << "dialogsfile version 2\n1\ndlga_test 0 0 0 Test 1 0 NO_VOICEOVER\n";
    std::ofstream(dir / "simple_triggers.txt") << "simple_triggers_file version 1\n1\n1 0\n";
    std::ofstream(dir / "triggers.txt") << "triggersfile version 1\n1\n1 0 0 0 0\n";
}

void ExtraTriggers(const fs::path& dir) {
    ModuleIndex db;
    for (bool mission : {false, true}) {
        std::string file = mission ? "mission_templates.txt" : "presentations.txt";
        for (bool another : {false, true}) {
            Fixture(dir);
            std::ofstream out(dir / file);
            out << (mission ? "missionsfile" : "presentationsfile") << " version 1\n" << (another ? 2 : 1) << "\n";
            if (mission) {
                out << "mst_a a 0 0\nVisit\n0 0\n-60 0 0 0 1 2133 2 144115188075855872 7\n";
                if (another) out << "mst_b b 0 0\nVisit\n0 0\n";
            } else {
                out << "prsnt_a 1 0 0\n-60 1 2133 2 144115188075855872 7\n";
                if (another) out << "prsnt_b 1 0 0\n";
            }
            out.close();
            assert(db.Read(dir));
            assert(db.Symbols(mission ? Table::Mission : Table::Presentation).size() == (another ? 2u : 1u));
            assert(!db.Read(dir, true));
            assert(db.error.starts_with(file + (mission ? ":6:" : ":4:")));
            assert(db.sites.empty() && db.refs.empty());
        }
    }
}

void Routes(const fs::path& dir) {
    Fixture(dir);
    // 0 -> 1 -> 2 -> 0 is a cycle. 0 -> 3 -> 4 is the shorter route.
    // #3 and #5 have the same name. #5 only has an indirect call.
    std::ofstream(dir / "scripts.txt") << "scriptsfile version 1\n6\n"
        "start -1\n2 1 1 1 1 1 936748722493063171\n"
        "a -1\n1 1 1 2\n"
        "b -1\n2 1 1 0 1 1 4\n"
        "same -1\n1 1 1 4\n"
        "writer -1\n2 2204 2 144115188075855872 144115188075855873 5001 1 144115188075855873\n"
        "same -1\n1 1 1 1224979098644774912\n";
    ModuleIndex db;
    assert(db.Read(dir) && db.PathsToWrite(0).From(0).empty());
    assert(db.Read(dir, true));
    const auto paths = db.PathsToWrite(db.FindGlobal("town"));
    auto route = paths.From(0);
    assert(route.size() == 3 && paths.CallsFrom(0) == 2);
    assert(route[0].number == 3 && route[1].number == 4 && route[2].write && route[2].number == 0);
    assert(db.sites[route[0].site].position == 2);
    assert(db.blocks[db.sites[route[1].site].block].script == 3);
    assert(paths.CallsFrom(4) == 0 && paths.From(4).size() == 1);
    assert(paths.CallsFrom(5) == -1 && paths.From(5).empty());
    assert(paths.From(-1).empty() && paths.From(6).empty());
    assert(db.PathsToWrite(-1).From(0).empty());
    assert(db.PathsToWrite(1).From(0).empty()); // only the menu writes player
}

int main(int argc, char** argv) {
    const auto dir = fs::current_path() / u8"index-\u0422\u0435\u0441\u0442";
    if (!fs::create_directory(dir)) return 1;
    ModuleIndex db;
    ExtraTriggers(dir);
    Routes(dir);
    assert(DescribeOpcode(0xc0000000u | 2204).name == "store_faction_of_party");
    assert(DescribeOpcode(2112).writesFirst && DescribeOpcode(522).writesFirst);
    assert(!DescribeOpcode(501).writesFirst && !DescribeOpcode(31).writesFirst);
    assert(DescribeOpcode(5001).name.empty() && !DescribeOpcode(5001).writesFirst);
    Fixture(dir);
    assert(db.Read(dir, true));
    assert(db.sites.size() == 6 && db.refs.size() == 6);
    assert(db.FindGlobal("$town") == 0 && db.FindGlobal("player") == 1 && db.FindGlobal("missing") == -1);
    assert(db.FindParty("p_main") == 0 && db.FindParty("p_far") == 9 && !db.Find(Table::Party, 1));
    assert(db.Find(Table::Party, 9)->name == "Far");
    assert(db.sites[0].key == db.sites[3].key);
    assert(db.refs[0].write && !db.refs[1].write && db.refs[2].table == Table::Script);
    assert(db.refs[2].number == 1 && db.sites[2].line == 4);
    // Two different script numbers can have the same name in shipped modules.
    std::ofstream(dir / "variables.txt") << "first time\r\nplayer\r\n";
    std::ofstream(dir / "scripts.txt") << "scriptsfile version 1\n2\nsame -1\n"
        "3 1 1 936748722493063169 1 2 0 7 1 1 1224979098644774912\n\nsame -1\n0\n";
    assert(db.Read(dir, true));
    assert(db.FindGlobal("first time") == 0 && db.FindGlobal("player") == 1);
    assert(!db.Find(Table::Script, "same"));
    assert(db.Find(Table::Script, 0)->line == 3 && db.Find(Table::Script, 1)->line == 6);
    assert(db.refs.size() == 4);
    assert(db.refs.front().table == Table::Script && db.refs.front().number == 1);
    assert(db.refs[1].table == Table::Script && db.refs[1].number == 0);
    assert(db.refs[2].table == Table::Global); // no static target for call_script :local
    std::ofstream(dir / "variables.txt") << "town\ntown\n";
    assert(!db.Read(dir, true) && db.error.find("variables.txt:2: duplicate") == 0);
    assert(db.FindParty("p_main") == -1 && db.sites.empty());
    Fixture(dir);
    std::ofstream(dir / "scripts.txt") << "scriptsfile version 1\n1\nbroken -1\n1 2133 17 1\n";
    assert(!db.Read(dir, true) && db.error.starts_with("scripts.txt:4:"));
    Fixture(dir);
    std::ofstream(dir / "scripts.txt") << "scriptsfile version 1\n1\nbroken -1\n1 1 1 99\n";
    assert(!db.Read(dir, true) && db.error == "scripts.txt:4: unknown script 99");
    Fixture(dir);
    fs::remove(dir / "variables.txt");
    assert(db.Read(dir) && db.FindGlobal("town") == -1 && db.FindParty("p_main") == 0);
    assert(!db.Read(dir, true));
    fs::remove_all(dir);
    std::puts("symbol lookup, sparse ids, cross references, malformed tables and Unicode paths passed");
    if (argc == 2) {
        if (!db.Read(argv[1], true)) {
            std::fprintf(stderr, "%s\n", db.error.c_str());
            return 1;
        }
        assert(db.FindGlobal("g_encountered_party") == 401 && db.FindParty("p_village_82") == 172);
        auto uses = std::count_if(db.refs.begin(), db.refs.end(), [](auto r) {
            return r.table == Table::Global && r.number == 401;
        });
        assert(db.sites.size() == 83227 && uses == 639);
        auto faction = db.FindGlobal("g_encountered_party_faction");
        assert(faction >= 0 && std::any_of(db.refs.begin(), db.refs.end(), [&](auto r) {
            return r.table == Table::Global && r.number == faction && r.write && db.sites[r.site].opcode == 2204;
        }));
        std::puts("Native index: 83227 operations, 639 references to g_encountered_party");
    }
}
