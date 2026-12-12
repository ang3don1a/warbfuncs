#include "wbsdk/sdk.h"

#include <windows.h>
#include <cstring>

namespace {

namespace vm = wbsdk::vm;
int calls;
bool ran;

bool CheckPosition() {
    auto* last = vm::GetPosReg(127);
    auto* s0 = reinterpret_cast<const uint8_t*>(wb::addr::kVmStringRegisters);
    if (reinterpret_cast<uint8_t*>(last + 16) != s0) return false;
    float before[16];
    uint8_t string[0x90];
    std::memcpy(before, last, sizeof(before));
    std::memcpy(string, s0, sizeof(string));
    for (int i = 0; i < 16; ++i) last[i] = static_cast<float>(i + 1);
    bool ok = std::memcmp(string, s0, sizeof(string)) == 0;
    std::memcpy(last, before, sizeof(before));
    return ok;
}

void Check(void*, float) {
    if (ran) return;
    ran = true;
    const int script = vm::FindScriptById("sdk_add");
    if (script < 0) {
        LOG_ERROR("TEST", "VM_CHECK_FAIL: run tests/live/stage.ps1 first");
        return;
    }
    bool ok = CheckPosition();
    LOG_INFO("TEST", "pos127 and s0: %d", ok);
    const auto saved = vm::GetReg(120);
    vm::SetReg(120, 0);
    bool byNumber = vm::CallScript(script, {19, 23}) && vm::GetReg(120) == 42;
    bool byName = vm::CallScriptById("sdk_add", {120, -21}) && vm::GetReg(120) == 99;
    vm::SetReg(120, saved);
    LOG_INFO("TEST", "opcode 5001: by number=%d by name=%d", byNumber, byName);
    ok &= byNumber && byName && vm::GetReg(120) == saved;

    struct Test { const char* script; bool result; int calls; };
    const Test tests[] = {
        {"sdk_native_first", true, 0}, {"sdk_native_false", true, 1},
        {"sdk_custom_first", true, 1}, {"sdk_custom_false", true, 1},
        {"sdk_both_false", false, 1}, {"sdk_negated", true, 1},
        {"sdk_long_chain", true, 1}, {"sdk_last_negated", false, 2}
    };
    for (auto test : tests) {
        calls = 0;
        const bool result = vm::CallScriptById(test.script);
        const bool pass = result == test.result && calls == test.calls;
        LOG_INFO("TEST", "%s result=%d calls=%d pass=%d", test.script, result, calls, pass);
        ok &= pass;
    }
    LOG_INFO("TEST", "%s", ok ? "VM_CHECK_PASS" : "VM_CHECK_FAIL");
}

bool Start() {
    wbsdk::InitOptions opts;
    opts.logFileName = "vm_check.log";
    opts.multi.forceMute = opts.multi.forceWindowed = opts.multi.skipLauncherAndIntro = true;
    // repeat the full startup once, including the opcode dispatcher
    if (!wbsdk::Init(opts)) return false;
    if (!vm::RegisterOpcode(5001, [](const auto&) { return false; })) {
        wbsdk::Shutdown();
        return false;
    }
    if (!wbsdk::Shutdown() || !wbsdk::Shutdown() || !wbsdk::Init(opts)) return false;
    LOG_INFO("TEST", "shutdown and reinit passed");
    if (!vm::RegisterOpcode(5001, [](const vm::OpcodeContext& c) {
        if (c.NumArgs() != 3) return false;
        c.SetReturn(c.ReadArg(1) + c.ReadArg(2));
        return true;
    }) || !vm::RegisterOpcode(5002, [](const vm::OpcodeContext& c) {
        ++calls;
        return c.NumArgs() == 1 && c.ReadArg(0) != 0;
    })) {
        wbsdk::Shutdown();
        return false;
    }
    wbsdk::OnMainMenuTick(Check);
    return true;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        return Start();
    }
    if (reason == DLL_PROCESS_DETACH) wbsdk::Shutdown();
    return TRUE;
}
