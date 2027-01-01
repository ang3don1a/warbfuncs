#include "wbsdk/module_data.h"
#include "wbsdk/index.h"
#include "wbsdk/types.h"
#include "wbsdk/logger.h"

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace wb {
namespace {

ModuleInfo g_mod;
std::string g_failedModule;
ULONGLONG g_retryAt = 0;

int ReadCount(std::ifstream& in, const char* header) {
    std::string line, tag, version;
    int format = 0, count = 0;
    if (!std::getline(in, line)) return -1;
    if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
    std::istringstream meta(line);
    if (!(meta >> tag >> version >> format) || tag != header || version != "version" || format < 1)
        return -1;
    if (!std::getline(in, line)) return -1;
    std::istringstream row(line);
    return (row >> count) && count > 0 ? count : -1;
}

std::string ToLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool Contains(const std::string& hay, const char* needle) {
    return hay.find(needle) != std::string::npos;
}

std::string GetExeDir() {
    char path[MAX_PATH]{};
    DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return ".";
    std::string s(path, n);
    size_t slash = s.find_last_of("\\/");
    return (slash != std::string::npos) ? s.substr(0, slash) : ".";
}

uint8_t ClassifyMissionTemplate(const std::string& rawId) {
    std::string id = ToLower(rawId);
    uint8_t f = 0;

    if (Contains(id, "multiplayer_")) return 0;
    if (Contains(id, "tutorial") || Contains(id, "camera_test") || Contains(id, "ai_training")) return 0;

    if (Contains(id, "conversation_encounter")) return 0;

    if (Contains(id, "besiege") || Contains(id, "castle_attack_walls") || Contains(id, "quick_battle_siege")) {
        f |= ModuleInfo::kMstCombat | ModuleInfo::kMstSiege | ModuleInfo::kMstFootOnly;
        return f;
    }
    if (Contains(id, "arena") || Contains(id, "tournament")) {
        f |= ModuleInfo::kMstCombat | ModuleInfo::kMstArena | ModuleInfo::kMstSoloHero;
        return f;
    }
    if (Contains(id, "duel")) {
        f |= ModuleInfo::kMstCombat | ModuleInfo::kMstSoloHero;
        return f;
    }
    if (Contains(id, "bandits_at_night") || Contains(id, "back_alley") ||
        Contains(id, "alley_fight") || Contains(id, "sneak_caught") || Contains(id, "town_fight")) {
        f |= ModuleInfo::kMstCombat | ModuleInfo::kMstFootOnly | ModuleInfo::kMstSoloHero;
        return f;
    }
    if (Contains(id, "bandit_lair")) {
        f |= ModuleInfo::kMstCombat | ModuleInfo::kMstFootOnly;
        return f;
    }
    if (Contains(id, "lead_charge") || Contains(id, "village_raid") ||
        Contains(id, "village_attack") || Contains(id, "village_training") ||
        Contains(id, "quick_battle_battle")) {
        f |= ModuleInfo::kMstCombat;
        return f;
    }
    if (Contains(id, "town_default") || Contains(id, "town_center") ||
        Contains(id, "village_center") || Contains(id, "visit_town_castle") ||
        Contains(id, "castle_visit") || Contains(id, "wedding") || Contains(id, "meeting_merchant")) {
        f |= ModuleInfo::kMstPeaceful;
        return f;
    }
    return 0;
}

bool ParseMissionTemplates(ModuleInfo& info) {
    std::ifstream in(info.moduleDir + "\\mission_templates.txt");
    const int count = ReadCount(in, "missionsfile");
    if (count < 0) return false;
    info.mstFlags.clear();
    std::string line;
    while (std::getline(in, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos) continue;
        if (line.compare(pos, 4, "mst_") == 0) {
            std::istringstream iss(line.substr(pos));
            std::string id;
            iss >> id;
            info.mstFlags.push_back(ClassifyMissionTemplate(id));
        }
    }
    return !in.bad() && static_cast<int>(info.mstFlags.size()) == count;
}

bool ParseFactions(ModuleInfo& info) {
    std::ifstream in(info.moduleDir + "\\factions.txt");
    const int count = ReadCount(in, "factionsfile");
    if (count < 0) return false;
    std::string line;
    int idx = 0;
    int kFirst = -1, kLast = -1;
    while (std::getline(in, line)) {
        // the next faction can start on the same line as the last one's rank count.
        std::istringstream iss(line);
        std::string id;
        while (iss >> id && id.rfind("fac_", 0) != 0) {}
        if (!iss) continue;
        if (id == "fac_player_faction") info.facPlayerFaction = idx;
        else if (id == "fac_player_supporters_faction") info.facPlayerSupporters = idx;
        else if (id.rfind("fac_kingdom_", 0) == 0 && id.find("end") == std::string::npos) {
            if (kFirst < 0) kFirst = idx;
            kLast = idx;
        }
        ++idx;
    }
    if (idx > 0) info.totalFactions = idx;
    if (kFirst >= 0 && kLast >= kFirst) {
        info.kingdomFirst = kFirst;
        info.kingdomLast = kLast;
    }
    return !in.bad() && idx == count;
}

bool ParseTroops(ModuleInfo& info) {
    std::ifstream in(info.moduleDir + "\\troops.txt");
    const int count = ReadCount(in, "troopsfile");
    if (count < 0) return false;
    std::string line;
    int idx = 0;
    int cFirst = -1, cLast = -1;
    int lFirst = -1, lLast = -1;
    int ladyF = -1, ladyL = -1;
    while (std::getline(in, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos || line.compare(pos, 4, "trp_") != 0) continue;
        std::istringstream iss(line.substr(pos));
        std::string id;
        iss >> id;

        if (id == "trp_manhunter") info.manhunterTroopNo = idx;
        if (id.rfind("trp_npc", 0) == 0 && id.size() > 7 && id.find_first_not_of("0123456789", 7) == std::string::npos) {
            if (cFirst < 0) cFirst = idx;
            cLast = idx;
        }
        bool isNoblePrefix = (id.rfind("trp_kingdom_", 0) == 0 || id.rfind("trp_knight_", 0) == 0);
        bool isLady = isNoblePrefix && (Contains(id, "_lady") || Contains(id, "_wife") || Contains(id, "_daughter"));
        if (isLady) {
            if (ladyF < 0) ladyF = idx;
            ladyL = idx;
        } else if ((id.rfind("trp_kingdom_", 0) == 0 && Contains(id, "_lord")) ||
                   id.rfind("trp_knight_", 0) == 0 ||
                   (id.rfind("trp_kingdom_", 0) == 0 && Contains(id, "_pretender"))) {
            if (lFirst < 0) lFirst = idx;
            lLast = idx;
        }
        ++idx;
    }
    if (cFirst >= 0 && cLast >= cFirst) { info.companionFirst = cFirst; info.companionLast = cLast; }
    if (lFirst >= 0 && lLast >= lFirst) { info.lordFirst = lFirst; info.lordLast = lLast; }
    if (ladyF >= 0 && ladyL >= ladyF)   { info.ladyFirst = ladyF; info.ladyLast = ladyL; }
    return !in.bad() && idx == count;
}

bool ParseParties(ModuleInfo& info) {
    std::ifstream in(info.moduleDir + "\\parties.txt");
    const int count = ReadCount(in, "partiesfile");
    if (count < 0) return false;
    info.centerMask.clear();
    std::string line;
    int first = -1, last = -1;
    int rows = 0;
    std::vector<bool> seen;
    while (std::getline(in, line)) {
        std::istringstream iss(line);
        int typeFlag = 0, index = -1, idNum = -1;
        std::string pid;
        if (!(iss >> typeFlag >> index >> idNum >> pid)) continue;
        // native writes both the array index and the party number before p_...
        if (pid.rfind("p_", 0) != 0) continue;
        if (idNum < 0 || idNum > 1000000 || ++rows > count) return false;
        if (seen.size() <= static_cast<size_t>(idNum)) seen.resize(idNum + 1);
        if (seen[idNum]) return false;
        seen[idNum] = true;
        bool isCenter = (pid.rfind("p_town_", 0) == 0 ||
                         pid.rfind("p_castle_", 0) == 0 ||
                         pid.rfind("p_village_", 0) == 0);
        if (isCenter) {
            if (static_cast<size_t>(idNum) >= info.centerMask.size()) {
                info.centerMask.resize(static_cast<size_t>(idNum) + 1, 0);
            }
            info.centerMask[static_cast<size_t>(idNum)] = 1;
            if (first < 0 || idNum < first) first = idNum;
            if (idNum > last) last = idNum;
        }
    }
    if (first >= 0 && last >= first) {
        info.centerFirst = first;
        info.centerLast = last;
    }
    return !in.bad() && rows == count;
}

void EnsureLoaded() {
    const char* name = GetSelectedModuleName();
    if (!*name) {
        if (g_mod.loaded || !g_failedModule.empty()) ModuleData::Reset();
        return;
    }
    if (g_mod.loaded && g_mod.moduleName == name) return;
    // a missing table shouldn't trigger a full parse every frame
    if (g_failedModule == name && GetTickCount64() < g_retryAt) return;
    ModuleData::Reload();
}

} // namespace

ModuleInfo ModuleData::ReadDirectory(const std::string& path) {
    ModuleInfo info;
    const auto last = path.find_last_not_of("\\/");
    if (last == std::string::npos) return info;
    info.moduleDir = path.substr(0, last + 1);
    const auto sep = info.moduleDir.find_last_of("\\/");
    info.moduleName = info.moduleDir.substr(sep == std::string::npos ? 0 : sep + 1);
    if (!ParseMissionTemplates(info) || !ParseFactions(info) ||
        !ParseTroops(info) || !ParseParties(info)) return {};
    info.loaded = true;
    return info;
}

namespace {
ModuleIndex g_index;
bool indexed = false;
}

const ModuleIndex& ModuleData::Index() {
    EnsureLoaded();
    if (g_mod.loaded && !indexed) {
        indexed = true;
        g_index.Read(g_mod.moduleDir);
    }
    return g_index;
}

void ModuleData::Reset() {
    indexed = false;
    g_index = {};
    g_mod = {};
    g_failedModule.clear();
    g_retryAt = 0;
}

bool ModuleData::Reload() {
    const std::string name = GetSelectedModuleName();
    Reset();
    if (name.empty()) return false;
    const auto path = GetExeDir() + "\\Modules\\" + name;
    g_mod = ReadDirectory(path);
    if (!g_mod.loaded) {
        g_failedModule = name;
        g_retryAt = GetTickCount64() + 1000;
        LOG_ERROR("MOD", "missing or incomplete module tables in %s", path.c_str());
        return false;
    }

    LOG_INFO("MOD", "parsed '%s': mst=%u fac=%d(k=%d..%d) comp=%d..%d lords=%d..%d ladies=%d..%d centers=%d..%d",
             g_mod.moduleName.c_str(), static_cast<unsigned>(g_mod.mstFlags.size()),
             g_mod.totalFactions, g_mod.kingdomFirst, g_mod.kingdomLast,
             g_mod.companionFirst, g_mod.companionLast,
             g_mod.lordFirst, g_mod.lordLast, g_mod.ladyFirst, g_mod.ladyLast,
             g_mod.centerFirst, g_mod.centerLast);
    return true;
}

const ModuleInfo& ModuleData::Get() {
    EnsureLoaded();
    return g_mod;
}

bool ModuleData::IsCombatTemplate(int mst) {
    EnsureLoaded();
    if (mst >= 0 && static_cast<size_t>(mst) < g_mod.mstFlags.size()) {
        return (g_mod.mstFlags[static_cast<size_t>(mst)] & ModuleInfo::kMstCombat) != 0;
    }
    return false;
}

bool ModuleData::IsFootOnlyTemplate(int mst) {
    EnsureLoaded();
    if (mst >= 0 && static_cast<size_t>(mst) < g_mod.mstFlags.size()) {
        return (g_mod.mstFlags[static_cast<size_t>(mst)] & ModuleInfo::kMstFootOnly) != 0;
    }
    return false;
}

bool ModuleData::IsSiegeTemplate(int mst) {
    EnsureLoaded();
    if (mst >= 0 && static_cast<size_t>(mst) < g_mod.mstFlags.size()) {
        return (g_mod.mstFlags[static_cast<size_t>(mst)] & ModuleInfo::kMstSiege) != 0;
    }
    return false;
}

bool ModuleData::IsArenaTemplate(int mst) {
    EnsureLoaded();
    if (mst >= 0 && static_cast<size_t>(mst) < g_mod.mstFlags.size()) {
        return (g_mod.mstFlags[static_cast<size_t>(mst)] & ModuleInfo::kMstArena) != 0;
    }
    return false;
}

bool ModuleData::IsSoloHeroTemplate(int mst) {
    EnsureLoaded();
    if (mst >= 0 && static_cast<size_t>(mst) < g_mod.mstFlags.size()) {
        return (g_mod.mstFlags[static_cast<size_t>(mst)] & ModuleInfo::kMstSoloHero) != 0;
    }
    return false;
}

bool ModuleData::IsCenterPartyNo(int partyNo) {
    EnsureLoaded();
    return g_mod.HasCenter(partyNo);
}

} // namespace wb
