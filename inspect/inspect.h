#pragma once

#include "wbsdk/index.h"

namespace inspect {
inline constexpr const char* tables[] = {
    "global", "script", "party", "troop", "faction", "mission", "menu", "presentation"
};
static_assert(std::size(tables) == static_cast<unsigned>(wb::Table::Count));

std::wstring Wide(const std::string& text);
std::string Operation(uint32_t opcode);
std::string Hex(uint64_t site);
std::string Location(const wb::ModuleIndex& db, const wb::Site& site);
std::string PathLine(const wb::ModuleIndex& db, wb::Reference step);
int Browse(const std::filesystem::path& path);
}
