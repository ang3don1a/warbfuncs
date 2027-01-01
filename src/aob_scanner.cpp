#include "wbsdk/aob_scanner.h"
#include "wbsdk/addresses.h"
#include "wbsdk/logger.h"

#include "steam_1174.h"

#include <windows.h>
#include <cstring>
#include <vector>

namespace wbsdk {
namespace {

struct ParsedByte {
    uint8_t val;
    bool    mask;
};

struct BindEntry {
    const char* name;
    uintptr_t*  slot;
    const char* pattern;
};

std::vector<ParsedByte> ParsePattern(const char* pat) {
    std::vector<ParsedByte> out;
    if (!pat) return out;
    const char* p = pat;
    while (*p) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        if (*p == '?') {
            out.push_back({0, false});
            while (*p == '?') ++p;
        } else {
            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int hi = hex(p[0]);
            int lo = p[1] ? hex(p[1]) : -1;
            if (hi >= 0 && lo >= 0) {
                out.push_back({static_cast<uint8_t>((hi << 4) | lo), true});
                p += 2;
            } else {
                return {};
            }
        }
    }
    return out;
}

bool GetTextSection(const uint8_t*& outBase, size_t& outSize) {
    auto* mod = reinterpret_cast<const uint8_t*>(GetModuleHandleA(nullptr));
    if (!mod) return false;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(mod);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(mod + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0) {
            outBase = mod + sec[i].VirtualAddress;
            outSize = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
            return true;
        }
    }
    return false;
}

GameBuild g_build = GameBuild::Unknown;

uint32_t TextCrc(const uint8_t* bytes, size_t size) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

} // namespace

GameBuild AobScanner::Build() { return g_build; }

bool AobScanner::SelectBuild() {
    if (g_build != GameBuild::Unknown) return true;
    const uint8_t* text = nullptr;
    size_t size = 0;
    if (!GetTextSection(text, size)) return false;
    const auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    if (reinterpret_cast<uintptr_t>(base) != 0x400000u || text != base + 0x1000) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    const auto stamp = nt->FileHeader.TimeDateStamp;
    const auto imageSize = nt->OptionalHeader.SizeOfImage;
    // some game functions have identical prologues. don't guess on a new build.
    if (stamp == wb::addr::kExpectedPeTimestamp && imageSize == 0x2a5e000u &&
        size == 0x3b784du && TextCrc(text, size) == 0x68267cf1u) {
        g_build = GameBuild::Gog1174;
    } else if (stamp == wb::addr::kSteamPeTimestamp && imageSize == 0x2a67000u &&
               size == 0x3bcb6du && TextCrc(text, size) == 0xebae9462u) {
        detail::UseSteamAddresses();
        g_build = GameBuild::Steam1174;
    } else {
        return false;
    }
    LOG_INFO("SDK", "Warband 1.174 %s", g_build == GameBuild::Steam1174 ? "Steam" : "GOG");
    return true;
}

uintptr_t AobScanner::FindInText(const char* pattern) {
    const uint8_t* base = nullptr;
    size_t size = 0;
    if (!GetTextSection(base, size)) return 0;

    auto bytes = ParsePattern(pattern);
    if (bytes.empty() || bytes.size() > size) return 0;

    const size_t limit = size - bytes.size();
    const uint8_t first = bytes[0].val;
    const bool firstMask = bytes[0].mask;

    for (size_t i = 0; i <= limit; ++i) {
        if (firstMask && base[i] != first) continue;
        bool ok = true;
        for (size_t j = 1; j < bytes.size(); ++j) {
            if (bytes[j].mask && base[i + j] != bytes[j].val) {
                ok = false;
                break;
            }
        }
        if (ok) return reinterpret_cast<uintptr_t>(base + i);
    }
    return 0;
}

bool AobScanner::ResolveAll(int* outMatched, int* outTotal) {
    const BindEntry table[] = {
        // Core loop & windows
        {"kCoreGameRunFrame",     &wb::addr::kCoreGameRunFrame,     "83 EC 08 57 8B F9 E8 ?? ?? ?? ?? DD 07 D9 5C 24 08 D9 44 24 08"},
        {"kGameUpdateMap",        &wb::addr::kGameUpdateMap,        "D9 EE ?? ?? ?? ?? 00 00 53 56 8B F1 80 BE E8 06 00 00 00 BB 01 00 00 00"},
        {"kMapWindowRun",         &wb::addr::kMapWindowRun,         "81 EC 9C 08 00 00 53 55 56 C7 44 24 14 00 00 00 00 83 3D ?? ?? ?? ?? 00"},
        {"kInitialWinOpen",       &wb::addr::kInitialWinOpen,       "81 EC 64 04 00 00 55 56 8B F1 33 ED 68 ?? ?? ?? ?? B9 ?? ?? ?? ??"},
        {"kInitialWinRun",        &wb::addr::kInitialWinRun,        "56 57 8B F1 8D 44 24 0C 50 ?? ?? ?? ?? 00 00 E8 ?? ?? ?? ??"},
        {"kGameScreenOpenWindow", &wb::addr::kGameScreenOpenWindow, "83 EC 08 53 55 56 57 6A 01 8B F1 33 ED 55 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??"},
        {"kGameScreenPushWindow", &wb::addr::kGameScreenPushWindow, "56 57 6A 01 8B F1 6A 00 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8D 44 24 0C"},
        {"kGameLogAddMessage",    &wb::addr::kGameLogAddMessage,    "81 EC 18 02 00 00 80 3D ?? ?? ?? ?? 00 56 8B F1 0F 84 ?? ?? ?? ?? 8D 4C 24 2C E8 ?? ?? ?? ??"},
        // Campaign & saves
        {"kPartiesFindRawIndex",  &wb::addr::kPartiesFindRawIndex,  "56 8B 74 24 08 81 FE 17 27 00 00 73 0D 39 34 F1 75 08 8B 44"},
        {"kGameStartEncounter",   &wb::addr::kGameStartEncounter,   "8B 44 24 08 83 EC 10 53 55 56 57 50 8B F1 E8 ?? ?? ?? ?? 8B E8"},
        {"kPartyUpdateMovePath",  &wb::addr::kPartyUpdateMovePath,  "56 57 8B F9 ?? ?? ?? ?? 00 00 83 F8 09 75 58 ?? ?? ?? ?? 00 00"},
        {"kMeetingRedirRun",      &wb::addr::kMeetingRedirRun,      "56 57 8B F9 80 3F 00 74 42 83 7F 08 00 A1 ?? ?? ?? ?? 7F 15"},
        {"kMapEventFinish",       &wb::addr::kMapEventFinish,       "81 EC 24 04 00 00 53 55 8B D9 56 33 ED ?? ?? ?? ?? 57 89 5C 24 18"},
        {"kSaveGame",             &wb::addr::kSaveGame,             "8B 0D ?? ?? ?? ?? 81 EC C4 0A 00 00 53 33 DB 3B CB 75 1F A1 ?? ?? ?? ??"},
        {"kFormatSavegamePath",   &wb::addr::kFormatSavegamePath,   "81 EC 08 01 00 00 68 ?? ?? ?? ?? 8D 44 24 08 68 04 01 00 00 50 E8 ?? ?? ?? ?? 83 C4 0C"},
        // 3D Missions, combat & agents
        {"kMissionSetupWeather",  &wb::addr::kMissionSetupWeather,  "D9 EE 83 EC 54 53 55 56 8B F1 D8 ?? ?? ?? ?? 00 57 DF E0 F6 C4 41"},
        {"kMissionFinish",        &wb::addr::kMissionFinish,        "8B 44 24 04 F7 D8 89 44 24 04 DB 44 24 04 56 8B F1 57 DC 0D ?? ?? ?? ??"},
        {"kMissionGroundElev",    &wb::addr::kMissionGroundElev,    "51 D9 EE 8B 01 D9 1C 24 85 C0 74 23 8B 40 64 85 C0 74 1C 8D"},
        {"kMissionGetCamera",     &wb::addr::kMissionGetCamera,     "83 EC 74 56 8B F1 83 BE B8 C8 00 00 00 57 0F 8D 7D 03 00 00"},
        {"kAgentReceiveBlow",     &wb::addr::kAgentReceiveBlow,     "53 56 8B 74 24 0C D9 46 40 8B D9 DC 1D ?? ?? ?? ?? DF E0 F6 C4 05"},
        {"kAgentSetWieldedSlot",  &wb::addr::kAgentSetWieldedSlot,  "53 8B 5C 24 0C 56 57 8B 7C 24 10 8B 07 8B F1 8B 84 86 30 08 00 00"},
        {"kAgentUpdateMoveCall",  &wb::addr::kAgentUpdateMoveCall,  "E8 ?? ?? ?? ?? ?? ?? ?? ?? 00 00 00 7C 0E 8D 44 24 14 50 8B CE"},
        {"kAgentUpdateAiCall",    &wb::addr::kAgentUpdateAiCall,    "E8 ?? ?? ?? ?? ?? ?? ?? ?? 00 00 FF 75 47 39 3D ?? ?? ?? ??"},
        {"kAgentUpdateWepAtkCall",&wb::addr::kAgentUpdateWepAtkCall,"E8 ?? ?? ?? ?? D9 44 24 38 D9 ?? ?? ?? ?? 00 A1 ?? ?? ?? ??"},
        {"kMissionMissileCall1",  &wb::addr::kMissionMissileCall1,  "E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 5F 5E 5D 89 44 24 3C 5B 83 F9 02"},
        {"kMissionMissileCall2",  &wb::addr::kMissionMissileCall2,  "E8 ?? ?? ?? ?? 5F 5E 33 C0 5B 83 C4 44 C2 10 00 8B 44 24 04"},
        // Module System VM, items, sound & render
        {"kStatementBlockExec",   &wb::addr::kStatementBlockExec,   "55 8B EC 83 E4 F8 81 EC A4 0B 00 00 53 56 57 8B F1 33 FF 89 74 24"},
        {"kOperationExecuteCall", &wb::addr::kOperationExecuteCall, "E8 ?? ?? ?? ?? 83 7C 24 0C 00 8A D8 7E 7B 8D 4E 0C E8"},
        {"kOpGetOperandValue",    &wb::addr::kOpGetOperandValue,    "8B 44 24 08 8B 00 56 8B 74 C1 14 57 8B 7C C1 10 85 F6 7F 0A 7C 04"},
        {"kOpSetReturnValue",     &wb::addr::kOpSetReturnValue,     "81 EC 08 02 00 00 56 8B 71 10 8B 49 14 85 C9 7F 0A 7C 04 85"},
        {"kItemKindLoad",         &wb::addr::kItemKindLoad,         "81 EC 04 02 00 00 53 55 56 8B B4 24 14 02 00 00 8B 16 57 8B"},
        {"kSoundPlay",            &wb::addr::kSoundPlay,            "83 EC 08 8B 44 24 10 8B 00 89 4C 24 04 85 C0 74 06 C7 00 FF"},
        {"kSaveBackbuffer",       &wb::addr::kSaveBackbuffer,       "8B 0D ?? ?? ?? ?? 32 C0 85 C9 74 19 8B 44 24 08 6A 00 6A 00"},
        // widgets and launcher
        {"kCreateLabel",          &wb::addr::kCreateLabel,          "81 EC 28 01 00 00 53 55 56 57 68 D0 02 00 00 E8 ?? ?? ?? ?? 83 C4 04"},
        {"kCreateTextBox",        &wb::addr::kCreateTextBox,        "81 EC 28 01 00 00 53 55 56 57 68 F8 02 00 00 E8 ?? ?? ?? ?? 8B F8 83 C4 04"},
        {"kLoadRglConfig",        &wb::addr::kLoadRglConfig,        "56 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? B9 ?? ?? ?? ?? E8 ?? ?? ?? ??"},
        {"kWriteRglConfig",       &wb::addr::kWriteRglConfig,       "81 EC 00 01 00 00 56 57 8B F1 8B 86 A4 00 00 00 50"},
        {"kPatchCreateMutexName", &wb::addr::kPatchCreateMutexName, "68 ?? ?? ?? ?? 6A 00 6A 00 FF 15 ?? ?? ?? ?? A3 ?? ?? ?? ??"},
        {"kPatchMapWinSpaceWait", &wb::addr::kPatchMapWinSpaceWait, "74 5C 39 1D ?? ?? ?? ?? 75 44 39 1D ?? ?? ?? ?? 75 3C 8B 91 CC 06 00 00"},
        {"kPatchUpdateMapAuto",   &wb::addr::kPatchUpdateMapAuto,   "8B ?? ?? ?? ?? 00 85 C0 75 0B D9 ?? ?? ?? ?? 00 E9 ?? ?? ?? ??"},
    };

    const int total = static_cast<int>(sizeof(table) / sizeof(table[0]));
    if (outTotal) *outTotal = total;
    if (outMatched) *outMatched = 0;
    if (!SelectBuild()) return false;

    int matched = 0;
    for (const auto& entry : table) {
        const auto bytes = ParsePattern(entry.pattern);
        const auto* ptr = reinterpret_cast<const uint8_t*>(*entry.slot);
        size_t i = 0;
        while (i < bytes.size() && (!bytes[i].mask || bytes[i].val == ptr[i])) ++i;
        if (i && i == bytes.size()) ++matched;
        else LOG_ERROR("AOB", "unexpected code at %s", entry.name);
    }
    LOG_INFO("AOB", "verified %d/%d signatures", matched, total);
    if (outMatched) *outMatched = matched;
    return matched == total;
}

} // namespace wbsdk
