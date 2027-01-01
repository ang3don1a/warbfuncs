#include "inspect.h"

#include <charconv>
#include <cstdio>
#if defined(_WIN32) && !defined(WARBFUNCS_CLI_ONLY)
#define WARBFUNCS_DESKTOP
#include <windows.h>
#endif

namespace inspect {
#ifdef WARBFUNCS_DESKTOP
using Arg = wchar_t;
std::wstring Wide(const std::string& text) {
    if (text.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (!len) return L"(invalid UTF-8)";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), len);
    return out;
}
#else
using Arg = char;
#endif

std::string Hex(uint64_t site) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(site));
    return buf;
}

std::string Operation(uint32_t op) {
    std::string flags;
    if (op & 0x80000000u) flags += "neg|";
    if (op & 0x40000000u) flags += "this_or_next|";
    auto info = wb::DescribeOpcode(op);
    return flags + (info.name.empty() ? std::to_string(info.id) : std::string(info.name));
}

std::string Location(const wb::ModuleIndex& db, const wb::Site& site) {
    auto& block = db.blocks[site.block];
    return block.file + ":" + std::to_string(site.line) + "\t" + block.name + "\t" +
           std::to_string(site.position) + "\t" + Operation(site.opcode) + "\t" + Hex(site.key);
}

#ifdef WARBFUNCS_DESKTOP
static std::string Utf8(const wchar_t* str) {
    int n = WideCharToMultiByte(CP_UTF8, 0, str, -1, nullptr, 0, nullptr, nullptr);
    if (n < 2) return {};
    std::string buf(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, str, -1, buf.data(), n, nullptr, nullptr);
    buf.pop_back();
    return buf;
}
#else
static std::string Utf8(const char* str) { return str; }
#endif

std::string PathLine(const wb::ModuleIndex& db, wb::Reference step) {
    auto& site = db.sites[step.site];
    auto* target = db.Find(step.table, step.number);
    return Location(db, site) + (step.write ? "\twrite\t" : "\tcall\t") +
           std::to_string(step.number) + "\t" + target->id;
}

static const wb::Symbol* Resolve(const wb::ModuleIndex& db, wb::Table table, const std::string& arg) {
    int id;
    auto end = arg.data() + arg.size();
    auto parsed = std::from_chars(arg.data(), end, id);
    auto* sym = parsed.ec == std::errc{} && parsed.ptr == end ? db.Find(table, id) : db.Find(table, arg);
    if (sym) return sym;
    if (table == wb::Table::Script) {
        bool ambiguous = false;
        for (const auto& s : db.Symbols(table)) {
            if (s.id != arg) continue;
            if (!ambiguous) std::fprintf(stderr, "More than one script named '%s'. Use its number:\n", arg.c_str());
            std::fprintf(stderr, "  %d  scripts.txt:%d\n", s.number, s.line);
            ambiguous = true;
        }
        if (ambiguous) return nullptr;
    }
    std::fprintf(stderr, "Unknown %s '%s'.%s\n", tables[static_cast<unsigned>(table)], arg.c_str(),
                 table == wb::Table::Party ? " Only static parties have entries in parties.txt." : "");
    return nullptr;
}

static int Usage(int status) {
#ifdef WARBFUNCS_DESKTOP
    std::puts("warbfuncs-inspect [module directory]    Open the desktop browser");
#endif
    std::puts("warbfuncs-inspect <directory> --check\n"
              "warbfuncs-inspect <directory> party|troop|faction|mission|menu|presentation|global|script <name or id>\n"
              "warbfuncs-inspect <directory> uses|writes <global>\n"
              "warbfuncs-inspect <directory> callers <script>\n"
              "warbfuncs-inspect <directory> paths <global>\n"
              "warbfuncs-inspect <directory> path <script> <global>\n"
              "warbfuncs-inspect <directory> site <hex key or journal line>\n"
              "Paths follow direct calls to known writes. They do not establish which branches ran.");
    return status;
}

int Main(int argc, Arg** argv) {
    using wb::Table;
    if (argc == 2 && Utf8(argv[1]) == "--help") return Usage(0);
#ifdef WARBFUNCS_DESKTOP
    if (argc < 3) return Browse(argc == 2 ? argv[1] : L"");
#else
    if (argc < 3) return Usage(2);
#endif

    auto op = Utf8(argv[2]);
    const bool check = op == "--check";
    if (argc != (check ? 3 : op == "path" ? 5 : 4)) return Usage(2);
    bool refs = op == "uses" || op == "writes" || op == "callers" || op == "paths" || op == "path";
    auto table = Table::Count;
    if (refs) table = op == "callers" || op == "path" ? Table::Script : Table::Global;
    else for (unsigned i = 0; i < std::size(tables); ++i) {
        if (op == tables[i]) table = static_cast<Table>(i);
    }
    if (!check && op != "site" && table == Table::Count) return Usage(2);
    wb::ModuleIndex db;
    if (!db.Read(argv[1], refs || check || op == "site")) {
        std::fprintf(stderr, "%s\n", db.error.c_str());
        return 2;
    }
    if (check) {
        for (unsigned i = 0; i < std::size(tables); ++i)
            std::printf("%s\t%zu\n", tables[i], db.Symbols(static_cast<Table>(i)).size());
        size_t calls = 0;
        for (auto r : db.refs) calls += r.table == Table::Script;
        std::printf("operations\t%zu\ndirect_calls\t%zu\n", db.sites.size(), calls);
        return 0;
    }
    auto arg = Utf8(argv[3]);
    if (op == "site") {
        if (auto at = arg.find("site="); at != std::string::npos) {
            arg.erase(0, at + 5);
            if (auto space = arg.find_first_of(" \t\r\n"); space != std::string::npos) arg.resize(space);
            if (arg.size() != 16) return Usage(2);
        }
        const char* end = arg.data() + arg.size();
        uint64_t key;
        auto parsed = std::from_chars(arg.data(), end, key, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end) return Usage(2);
        bool found = false;
        for (auto& site : db.sites) if (site.key == key) {
            std::puts(Location(db, site).c_str());
            found = true;
        }
        if (!found) std::fputs("No matching instruction in the indexed files.\n", stderr);
        return found ? 0 : 1;
    }
    const auto* sym = Resolve(db, table, arg);
    if (!sym) return 1;
    if (op == "paths") {
        const auto paths = db.PathsToWrite(sym->number);
        for (auto& s : db.Symbols(Table::Script)) {
            int calls = paths.CallsFrom(s.number);
            if (calls >= 0) std::printf("%d\t%d\t%s\n", calls, s.number, s.id.c_str());
        }
        return 0;
    }
    if (op == "path") {
        const auto* global = Resolve(db, Table::Global, Utf8(argv[4]));
        if (!global) return 1;
        auto path = db.PathsToWrite(global->number).From(sym->number);
        if (path.empty()) {
            std::fputs("No direct call path to a known write from that script.\n", stderr);
            return 1;
        }
        for (auto step : path) std::puts(PathLine(db, step).c_str());
        return 0;
    }
    if (!refs) {
        std::printf("%d\t%s\t%s\n", sym->number, sym->id.c_str(), sym->name.c_str());
        return 0;
    }
    for (auto r : db.refs) {
        if (r.table != table || r.number != sym->number || (op == "writes" && !r.write)) continue;
        std::printf("%s\t%s\n", Location(db, db.sites[r.site]).c_str(),
                    r.write ? "write" : table == Table::Script ? "call" : "ref");
    }
    return 0;
}
}

#ifdef WARBFUNCS_DESKTOP
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        return inspect::Main(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 2;
    }
}
