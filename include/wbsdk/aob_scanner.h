#pragma once

#include <cstdint>

namespace wbsdk {

enum class GameBuild { Unknown, Gog1174, Steam1174 };

class AobScanner {
public:
    static GameBuild Build();
    static bool SelectBuild();
    static uintptr_t FindInText(const char* pattern);
    static bool ResolveAll(int* outMatched = nullptr, int* outTotal = nullptr);
};

} // namespace wbsdk
