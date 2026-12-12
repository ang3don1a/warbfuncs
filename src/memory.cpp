#include "wbsdk/memory.h"
#include "wbsdk/logger.h"

#include <windows.h>
#include <cstring>

namespace wbsdk {

bool Memory::VerifyBytes(uintptr_t addr, const std::vector<uint8_t>& expected) {
    if (!addr) return false;
    if (expected.empty()) return true;
    const auto* ptr = reinterpret_cast<const uint8_t*>(addr);
    for (size_t i = 0; i < expected.size(); ++i) {
        if (ptr[i] != expected[i]) {
            LOG_ERROR("MEM", "Byte mismatch at 0x%08X+%zu: expected 0x%02X, got 0x%02X",
                      static_cast<unsigned>(addr), i, expected[i], ptr[i]);
            return false;
        }
    }
    return true;
}

bool Memory::PatchBytes(uintptr_t addr, const std::vector<uint8_t>& expected, const std::vector<uint8_t>& replacement) {
    if (replacement.empty() || (!expected.empty() && expected.size() != replacement.size())) return false;
    if (!VerifyBytes(addr, expected)) {
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), replacement.size(), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        LOG_ERROR("MEM", "VirtualProtect failed at 0x%08X (err=%lu)", static_cast<unsigned>(addr), GetLastError());
        return false;
    }

    std::memcpy(reinterpret_cast<void*>(addr), replacement.data(), replacement.size());

    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), replacement.size(), oldProtect, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), replacement.size());
    return true;
}

bool Memory::WriteRelJmp(uintptr_t fromAddr, uintptr_t toAddr) {
    uint8_t jmp[5];
    jmp[0] = 0xE9;
    int32_t rel = static_cast<int32_t>(toAddr - (fromAddr + 5));
    std::memcpy(jmp + 1, &rel, 4);

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(fromAddr), 5, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(fromAddr), jmp, 5);
    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(fromAddr), 5, oldProtect, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(fromAddr), 5);
    return true;
}

bool Memory::InstallDetour(uintptr_t targetAddr, void* detourFn, size_t stolenLen,
                           const std::vector<uint8_t>& expectedBytes, TrampolineHook& outHook) {
    if (outHook.active || !targetAddr || !detourFn || expectedBytes.size() != stolenLen) return false;
    if (stolenLen < 5 || stolenLen > 32) {
        LOG_ERROR("MEM", "Invalid stolenLen %zu for detour at 0x%08X", stolenLen, static_cast<unsigned>(targetAddr));
        return false;
    }
    if (!VerifyBytes(targetAddr, expectedBytes)) {
        return false;
    }

    void* tramp = VirtualAlloc(nullptr, stolenLen + 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        LOG_ERROR("MEM", "VirtualAlloc failed for trampoline (err=%lu)", GetLastError());
        return false;
    }

    auto* trampBytes = static_cast<uint8_t*>(tramp);
    std::memcpy(trampBytes, reinterpret_cast<const void*>(targetAddr), stolenLen);

    uintptr_t jmpBackSrc = reinterpret_cast<uintptr_t>(trampBytes + stolenLen);
    uintptr_t jmpBackDst = targetAddr + stolenLen;
    trampBytes[stolenLen] = 0xE9;
    int32_t relBack = static_cast<int32_t>(jmpBackDst - (jmpBackSrc + 5));
    std::memcpy(trampBytes + stolenLen + 1, &relBack, 4);
    FlushInstructionCache(GetCurrentProcess(), tramp, stolenLen + 5);

    outHook.targetAddr = targetAddr;
    outHook.stolenLen = stolenLen;
    outHook.trampoline = tramp;
    outHook.originalBytes.assign(
        reinterpret_cast<const uint8_t*>(targetAddr),
        reinterpret_cast<const uint8_t*>(targetAddr) + stolenLen
    );

    std::vector<uint8_t> patch(stolenLen, 0x90);
    patch[0] = 0xE9;
    int32_t relDetour = static_cast<int32_t>(reinterpret_cast<uintptr_t>(detourFn) - (targetAddr + 5));
    std::memcpy(patch.data() + 1, &relDetour, 4);

    if (!PatchBytes(targetAddr, expectedBytes, patch)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        outHook = {};
        return false;
    }

    outHook.active = true;
    LOG_INFO("MEM", "Detour installed: 0x%08X -> %p (trampoline=%p, stolen=%zu)",
             static_cast<unsigned>(targetAddr), detourFn, tramp, stolenLen);
    return true;
}

void Memory::RemoveDetour(TrampolineHook& hook) {
    if (!hook.active) return;
    DWORD oldProtect = 0;
    if (VirtualProtect(reinterpret_cast<void*>(hook.targetAddr), hook.stolenLen, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        std::memcpy(reinterpret_cast<void*>(hook.targetAddr), hook.originalBytes.data(), hook.stolenLen);
        DWORD dummy = 0;
        VirtualProtect(reinterpret_cast<void*>(hook.targetAddr), hook.stolenLen, oldProtect, &dummy);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(hook.targetAddr), hook.stolenLen);
    } else {
        LOG_ERROR("MEM", "could not restore original code (err=%lu)", GetLastError());
        return;
    }
    if (hook.trampoline) {
        VirtualFree(hook.trampoline, 0, MEM_RELEASE);
    }
    hook = {};
}

} // namespace wbsdk
