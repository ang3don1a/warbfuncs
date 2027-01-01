#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace wb {

enum class Table { Global, Script, Party, Troop, Faction, Mission, Menu, Presentation, Count };

struct OpcodeInfo {
    uint32_t id;
    std::string_view name;
    bool writesFirst;
};

// Ignores condition flags. Unknown IDs keep their number and have an empty name.
OpcodeInfo DescribeOpcode(uint32_t opcode);

struct Symbol {
    int number;
    std::string id;
    std::string name;
    int line;
};

struct Block {
    std::string file;
    std::string name;
    int line;
};

struct Site {
    uint32_t block;
    int line;
    int position; // one-based within the block
    uint32_t opcode;
    uint64_t key;
};

struct Reference {
    uint32_t site;
    Table table;
    int number;
    bool write;
};

class ModuleIndex {
public:
    // Symbols only by default. Cross references need the compiled operation tables.
    bool Read(const std::filesystem::path& dir, bool references = false);
    const std::vector<Symbol>& Symbols(Table table) const;
    // Missing or ambiguous names return nullptr. Use the script number to disambiguate.
    const Symbol* Find(Table table, std::string_view id) const;
    const Symbol* Find(Table table, int number) const;
    int FindGlobal(std::string_view id) const;
    int FindParty(std::string_view id) const;

    std::vector<Block> blocks;
    std::vector<Site> sites;
    std::vector<Reference> refs;
    std::string error;
private:
    friend struct IndexReader;
    std::vector<Symbol> tables[static_cast<unsigned>(Table::Count)];
};

namespace ModuleData {
// Borrowed until Reset, Reload or module switch. Does not build cross references.
const ModuleIndex& Index();
}

}
