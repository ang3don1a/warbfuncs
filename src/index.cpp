#include "wbsdk/index.h"
#include "site.h"
#include "opcodes.h"

#include <algorithm>
#include <charconv>
#include <climits>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <unordered_map>

namespace wb {
namespace {
using Text = std::string_view;

int64_t Integer(Text text) {
    int64_t value;
    auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || p != text.data() + text.size())
        throw std::runtime_error("expected integer, got '" + std::string(text.substr(0, 40)) + "'");
    return value;
}

struct Words {
    Text rest;
    Text Pop() {
        auto start = rest.find_first_not_of(" \t\r");
        if (start == Text::npos) throw std::runtime_error("missing field");
        rest.remove_prefix(start);
        auto word = rest.substr(0, rest.find_first_of(" \t\r"));
        rest.remove_prefix(word.size());
        return word;
    }
    bool Empty() const { return rest.find_first_not_of(" \t\r") == Text::npos; }
    void End() const {
        if (!Empty()) throw std::runtime_error("trailing fields");
    }
    int Count(int max = 1000000) {
        int64_t n = Integer(Pop());
        if (n < 0 || n > max) throw std::runtime_error("count or index out of range");
        return static_cast<int>(n);
    }
};

int Number(const Symbol* s) { return s ? s->number : -1; }
}

OpcodeInfo DescribeOpcode(uint32_t opcode) {
    const uint32_t id = opcode & 0x0fffffffu;
    const auto& ops = detail::operations;
    auto it = std::lower_bound(std::begin(ops), std::end(ops), id,
                               [](const auto& op, uint32_t n) { return op.id < n; });
    return it != std::end(ops) && it->id == id ? *it : OpcodeInfo{id, {}, false};
}

struct IndexReader {
    ModuleIndex& out;
    std::filesystem::path root;
    bool full;
    std::string file, text;
    int line = 0;
    std::ifstream in;
    std::unordered_map<std::string, int> names;
    std::unordered_map<int, int> numbers;

    IndexReader(ModuleIndex& dst, std::filesystem::path path, bool refs)
        : out(dst), root(std::move(path)), full(refs) {}

    bool Next(bool blank = false) {
        while (std::getline(in, text)) {
            ++line;
            if (line == 1 && text.starts_with("\xef\xbb\xbf")) text.erase(0, 3);
            if (blank || !Words{text}.Empty()) return true;
        }
        if (in.bad()) throw std::runtime_error("read failed");
        return false;
    }

    Words Row(bool blank = false) {
        if (!Next(blank)) throw std::runtime_error("unexpected end of file");
        return {text};
    }

    bool Open(const char* path) {
        file = path;
        line = 0;
        numbers.clear();
        names.clear();
        in = std::ifstream(root / file, std::ios::binary);
        if (!in && (full || std::filesystem::exists(root / file))) throw std::runtime_error("cannot open table");
        return bool(in);
    }

    int Header(Text magic) {
        auto header = Row();
        if (header.Pop() != magic) throw std::runtime_error("wrong table header");
        return Row().Count();
    }

    void Add(Table table, int id, Text key, Text name = {}) {
        // Diplomacy defines dplmc_copy_upgrade_to_all_heroes twice. Calls use the number.
        auto existing = names.emplace(key, line);
        if (!existing.second && table != Table::Script) throw std::runtime_error("duplicate '" + std::string(key) +
            "' (first on line " + std::to_string(existing.first->second) + ")");
        auto number = numbers.emplace(id, line);
        if (!number.second) throw std::runtime_error("duplicate number " + std::to_string(id) +
            " (first on line " + std::to_string(number.first->second) + ")");
        out.tables[static_cast<unsigned>(table)].push_back({id, std::string(key), std::string(name), line});
    }

    void Globals() {
        if (!Open("variables.txt")) return;
        int id = 0;
        while (Next(true)) {
            // Viking Conquest has spaces in two variable names. One line still means one slot.
            Text key(text);
            const auto start = key.find_first_not_of(" \t\r");
            if (start == Text::npos) throw std::runtime_error("empty variable name");
            const auto last = key.find_last_not_of(" \t\r");
            Add(Table::Global, id++, key.substr(start, last - start + 1));
        }
    }

    void Objects(Table table, const char* path, Text header, Text prefix) {
        if (!Open(path)) return;
        int count = Header(header), rows = 0;
        while (Next()) {
            Words w{text};
            Text key = w.Pop();
            int id = rows;
            if (table == Table::Party) {
                if (w.Empty()) continue;
                w.Pop();
                id = w.Count(); // the field before p_... is the party number
                key = w.Pop();
            }
            if (table == Table::Faction && !key.starts_with(prefix) && !w.Empty()) key = w.Pop();
            if (!key.starts_with(prefix)) continue;
            Add(table, id, key, w.Empty() ? Text{} : w.Pop());
            ++rows;
        }
        if (count != rows) throw std::runtime_error("wrong number of records");
    }

    void Ops(Words& w, const std::string& name, int script = -1) {
        const int count = w.Count();
        if (!count) return;
        uint32_t block = static_cast<uint32_t>(out.blocks.size());
        out.blocks.push_back({file, name, line, script});
        for (int i = 1; i <= count; ++i) {
            auto raw = Integer(w.Pop());
            if (raw < INT32_MIN || raw > UINT32_MAX) throw std::runtime_error("bad opcode");
            auto opcode = static_cast<uint32_t>(raw);
            auto id = opcode & 0x0fffffffu;
            int n = w.Count(16);
            int64_t args[16]{};
            auto site = static_cast<uint32_t>(out.sites.size());
            for (int j = 0; j < n; ++j) {
                args[j] = Integer(w.Pop());
                auto tag = static_cast<uint64_t>(args[j]) >> 56;
                auto number = args[j] & 0x00ffffffffffffffll;
                // Some compilers strip the script tag. A register or local is still an indirect call.
                bool direct = id == 1 && j == 0 && (tag == 13 || tag == 0);
                if (tag != 2 && !direct) continue;
                Table type = tag == 2 ? Table::Global : Table::Script;
                if (number > INT_MAX || (tag == 2 && size_t(number) >= out.Symbols(type).size()))
                    throw std::runtime_error("bad symbol index in " + name + " op " + std::to_string(i));
                bool duplicate = false;
                for (int k = 0; k < j; ++k) duplicate |= args[k] == args[j];
                if (!duplicate) out.refs.push_back({site, type, static_cast<int>(number), !j && DescribeOpcode(id).writesFirst});
            }
            out.sites.push_back({block, line, i, opcode, wbsdk::detail::SiteKey(opcode, args, n)});
        }
    }

    void End() {
        if (Next()) throw std::runtime_error("unexpected extra record");
    }

    void Scripts() {
        if (!Open("scripts.txt")) return;
        int count = Header("scriptsfile");
        for (int i = 0; i < count; ++i) {
            auto head = Row();
            std::string name(head.Pop());
            Add(Table::Script, i, name);
            auto w = Row();
            if (full) {
                Ops(w, name, i);
                w.End();
            }
        }
        End();
    }

    void Menus() {
        if (!Open("menus.txt")) return;
        int count = Header("menusfile");
        for (int i = 0; i < count; ++i) {
            auto w = Row();
            std::string name(w.Pop());
            Add(Table::Menu, i, name);
            if (!full) { Row(true); continue; }
            w.Pop(); w.Pop(); w.Pop();
            Ops(w, name);
            int options = w.Count();
            w.End();
            auto items = Row(true);
            for (int j = 0; j < options; ++j) {
                auto label = name + "/" + std::string(items.Pop());
                Ops(items, label + ".conditions");
                items.Pop();
                Ops(items, label + ".actions");
                items.Pop();
            }
            items.End();
        }
        End();
    }

    void Dialogs() {
        Open("conversation.txt");
        int count = Header("dialogsfile");
        for (int i = 0; i < count; ++i) {
            auto w = Row();
            std::string label(w.Pop());
            w.Pop(); w.Pop();
            Ops(w, label + ".conditions");
            w.Pop(); w.Pop();
            Ops(w, label + ".actions");
            w.Pop();
            w.End();
        }
        End();
    }

    void Trigger(Words w, const std::string& name, bool simple) {
        w.Pop();
        if (simple) {
            Ops(w, name);
        } else {
            w.Pop(); w.Pop();
            Ops(w, name + ".conditions");
            Ops(w, name + ".actions");
        }
        w.End();
    }

    void Triggers(bool simple) {
        Open(simple ? "simple_triggers.txt" : "triggers.txt");
        int count = Header(simple ? "simple_triggers_file" : "triggersfile");
        for (int i = 0; i < count; ++i)
            Trigger(Row(), "trigger[" + std::to_string(i) + "]", simple);
        End();
    }

    void Scenes(bool mission) {
        if (!Open(mission ? "mission_templates.txt" : "presentations.txt")) return;
        int count = Header(mission ? "missionsfile" : "presentationsfile");
        int i = 0;
        while (Next()) {
            Words w{text};
            auto id = w.Pop();
            if (!id.starts_with(mission ? "mst_" : "prsnt_")) {
                // only the full reader consumed the triggers above
                if (full) throw std::runtime_error("unexpected row, check the previous trigger count");
                continue;
            }
            Add(mission ? Table::Mission : Table::Presentation, i++, id);
            if (!full) continue;
            std::string name(id);
            if (mission) {
                Row(); // description
                w = Row();
                int spawns = w.Count();
                for (int j = 0; j < spawns; ++j) w = Row();
            } else {
                w.Pop(); w.Pop();
            }
            int triggers = w.Count();
            w.End();
            for (int j = 0; j < triggers; ++j)
                Trigger(Row(), name + "[" + std::to_string(j) + "]", !mission);
        }
        if (i != count) throw std::runtime_error("wrong number of records");
    }

    void Run() {
        if (!std::filesystem::is_directory(root)) throw std::runtime_error("module directory not found");
        Globals();
        Objects(Table::Party, "parties.txt", "partiesfile", "p_");
        Objects(Table::Troop, "troops.txt", "troopsfile", "trp_");
        Objects(Table::Faction, "factions.txt", "factionsfile", "fac_");
        Scripts();
        Menus();
        Scenes(true);
        Scenes(false);
        if (full) {
            Dialogs();
            Triggers(true);
            Triggers(false);
        }
        size_t found = 0;
        for (auto& table : out.tables) {
            std::sort(table.begin(), table.end(), [](auto& a, auto& b) { return a.number < b.number; });
            found += table.size();
        }
        if (!found) throw std::runtime_error("no module tables");
        for (auto r : out.refs) {
            if (r.table == Table::Script && size_t(r.number) >= out.Symbols(Table::Script).size()) {
                auto& site = out.sites[r.site];
                file = out.blocks[site.block].file;
                line = site.line;
                throw std::runtime_error("unknown script " + std::to_string(r.number));
            }
        }
    }
};

bool ModuleIndex::Read(const std::filesystem::path& dir, bool references) {
    *this = {};
    IndexReader reader(*this, dir, references);
    try {
        reader.Run();
        return true;
    } catch (const std::exception& e) {
        *this = {};
        error = reader.file + ":" + std::to_string(reader.line) + ": " + e.what();
        return false;
    }
}

const std::vector<Symbol>& ModuleIndex::Symbols(Table table) const {
    static const std::vector<Symbol> empty;
    return table < Table::Global || table >= Table::Count ? empty : tables[static_cast<unsigned>(table)];
}

const Symbol* ModuleIndex::Find(Table table, Text id) const {
    if (table == Table::Global && id.starts_with('$')) id.remove_prefix(1);
    const Symbol* found = nullptr;
    for (const auto& s : Symbols(table)) {
        if (s.id != id) continue;
        if (found) return nullptr;
        found = &s;
        if (table != Table::Script) break;
    }
    return found;
}

const Symbol* ModuleIndex::Find(Table table, int id) const {
    const auto& rows = Symbols(table);
    auto it = std::lower_bound(rows.begin(), rows.end(), id, [](auto& s, int n) { return s.number < n; });
    return it != rows.end() && it->number == id ? &*it : nullptr;
}

int ModuleIndex::FindGlobal(Text key) const { return Number(Find(Table::Global, key)); }
int ModuleIndex::FindParty(Text key) const { return Number(Find(Table::Party, key)); }

WritePaths ModuleIndex::PathsToWrite(int global) const {
    WritePaths paths;
    if (!Find(Table::Global, global) || refs.empty()) return paths;
    paths.steps.resize(Symbols(Table::Script).size());
    std::vector<std::vector<Reference>> callers(paths.steps.size());
    std::vector<int> queue;
    auto owner = [&](Reference r) { return blocks[sites[r.site].block].script; };
    auto visit = [&](Reference r, int distance) {
        const int script = owner(r);
        if (script < 0 || paths.steps[script].distance >= 0) return;
        paths.steps[script] = {distance, r};
        queue.push_back(script);
    };

    // walk back from the writes so the first visit is always the shortest path
    for (auto r : refs) {
        if (r.table == Table::Script) {
            if (owner(r) >= 0) callers[r.number].push_back(r);
        } else if (r.write && r.number == global && r.table == Table::Global) {
            visit(r, 0);
        }
    }
    for (size_t i = 0; i < queue.size(); ++i) {
        int target = queue[i];
        for (auto call : callers[target]) visit(call, paths.steps[target].distance + 1);
    }
    return paths;
}

int WritePaths::CallsFrom(int script) const {
    return script >= 0 && size_t(script) < steps.size() ? steps[script].distance : -1;
}

std::vector<Reference> WritePaths::From(int script) const {
    const int calls = CallsFrom(script);
    if (calls < 0) return {};
    std::vector<Reference> path;
    path.reserve(calls + 1);
    while (true) {
        auto ref = steps[script].next;
        path.push_back(ref);
        if (ref.write) return path;
        script = ref.number;
    }
}

}
