#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace wbsdk {

struct TrampolineHook {
    uintptr_t targetAddr = 0;
    size_t stolenLen = 0;
    void* trampoline = nullptr;
    std::vector<uint8_t> originalBytes;
    bool active = false;
    std::vector<uint8_t> installedBytes;

    template <typename Fn>
    Fn Original() const {
        return reinterpret_cast<Fn>(trampoline);
    }
};

class Memory {
public:
    static bool VerifyBytes(uintptr_t addr, const std::vector<uint8_t>& expected);
    static bool PatchBytes(uintptr_t addr, const std::vector<uint8_t>& expected, const std::vector<uint8_t>& replacement);
    static bool WriteRelJmp(uintptr_t fromAddr, uintptr_t toAddr);
    static bool InstallDetour(uintptr_t targetAddr, void* detourFn, size_t stolenLen,
                              const std::vector<uint8_t>& expectedBytes, TrampolineHook& outHook);
    static bool RemoveDetour(TrampolineHook& hook);
};

} // namespace wbsdk
