// the addresses here point at test data except for the two layout checks
#include "wbsdk/vm.h"
#include "wbsdk/sound.h"
#include "../src/conditions.h"
#include <cstring>
#include "../src/steam_1174.h"

#include <cassert>
#include <cstdio>

namespace {
using namespace wb::addr;
using wbsdk::vm::CallScript;
using wbsdk::vm::GetPosReg;

void CheckPositions(uintptr_t base) {
    assert(GetPosReg(-1) == nullptr && GetPosReg(128) == nullptr);
    for (int i = 0; i < 128; ++i)
        assert(reinterpret_cast<uintptr_t>(GetPosReg(i)) == base + i * 0x40u);
    assert(reinterpret_cast<uintptr_t>(GetPosReg(127)) + 0x40u == kVmStringRegisters);
}

alignas(8) uint8_t scripts[2 * script_off::kStride]{};
int calls = 0;
int lastScript = -1;
bool __attribute__((thiscall)) Record(void* block, int, int, const int*, int64_t*, int) {
    for (int i = 0; i < 2; ++i) {
        if (block == scripts + i * script_off::kStride + script_off::kStatementBlock) {
            lastScript = i;
            return true;
        }
    }
    assert(false);
    return false;
}

void CheckNames() {
    using namespace wbsdk::vm;
    int n = 2;
    auto* base = scripts;
    kNumScripts = reinterpret_cast<uintptr_t>(&n);
    kScriptsPtr = reinterpret_cast<uintptr_t>(&base);
    kStatementBlockExec = reinterpret_cast<uintptr_t>(&Record);
    auto name = [](int i) {
        return wb::Field<wb::RglString>(scripts + i * script_off::kStride, script_off::kId).static_buffer;
    };
    std::strcpy(name(0), "one");
    std::strcpy(name(1), "two");
    assert(FindScriptById("one") == 0 && FindScriptById("two") == 1);
    assert(CallScriptById("two") && lastScript == 1);
    lastScript = -1;
    assert(!CallScriptById(nullptr) && !CallScriptById("") && !CallScriptById("missing"));
    std::strcpy(name(1), "one");
    assert(FindScriptById("one") == -1);
    assert(!CallScriptById("one") && lastScript == -1);
    assert(CallScript(0) && lastScript == 0);
    assert(CallScript(1) && lastScript == 1);
}
bool __attribute__((thiscall)) Execute(void* block, int flags, int depth,
                                      const int* count, int64_t* args, int debug) {
    assert(block == scripts + script_off::kStride + script_off::kStatementBlock);
    assert(flags == 0x200000 && depth == 0 && debug == -1);
    // catch a count passed by value before dereferencing it
    assert(reinterpret_cast<uintptr_t>(count) > 16);
    const int expected[] = {0, 2, 16};
    assert(calls < 3 && *count == expected[calls]);
    if (*count == 2) assert(args[0] == -42 && args[1] == 0x100000001LL);
    if (*count == 16) for (int i = 0; i < 16; ++i) assert(args[i] == i);
    ++calls;
    return *count != 2;
}

void CheckConditions() {
    using wbsdk::vm::detail::Evaluate;
    constexpr uint32_t more = 0x40000000u;
    constexpr uint32_t negate = 0x80000000u;
    int skip = 0, count = 0;
    auto fail = [&] { ++count; return false; };
    assert(Evaluate(more | negate, skip, fail) && count == 1 && skip);
    assert(Evaluate(more, skip, fail) && count == 1 && skip);
    assert(Evaluate(0, skip, fail) && count == 1 && !skip);
    assert(Evaluate(more, skip, fail) && count == 2 && !skip);
    assert(!Evaluate(0, skip, fail) && count == 3 && !skip);
}

alignas(16) uint8_t gameData[game_off::kLastSoundHandle + 4]{};
int plays;

void __attribute__((thiscall)) InitSound(void* data, int flags) {
    std::memcpy(static_cast<uint8_t*>(data) + 8, &flags, 4);
}

void __attribute__((thiscall)) PlaySoundTest(void*, int id, void* raw, int* variation) {
    auto* data = static_cast<uint8_t*>(raw);
    assert(variation && *variation == 0 && id == 1);
    int* handle;
    int flags;
    float pos[3];
    std::memcpy(&handle, data, sizeof(handle));
    std::memcpy(&flags, data + 8, 4);
    std::memcpy(pos, data + 12, sizeof(pos));
    assert(reinterpret_cast<uint8_t*>(handle) == gameData + game_off::kLastSoundHandle);
    assert(flags == 7);
    if (plays == 0) assert(pos[0] == 1 && pos[1] == 2 && pos[2] == 3);
    else assert(pos[0] == 0 && pos[1] == 0 && pos[2] == 0);
    *handle = plays++ == 0 ? 99 : -1;
}

void CheckSound() {
    using namespace wbsdk::sound;
    wb::Game* current = nullptr;
    kCurGamePtr = reinterpret_cast<uintptr_t>(&current);
    kSoundDataInit = reinterpret_cast<uintptr_t>(&InitSound);
    kSoundPlay = reinterpret_cast<uintptr_t>(&PlaySoundTest);
    assert(PlayAtPosition(1, 1, 2, 3, 7) == -1 && PlayGlobal(1) == -1);
    current = reinterpret_cast<wb::Game*>(gameData);
    assert(PlayAtPosition(1, 1, 2, 3, 7) == 99);
    assert(PlayGlobal(1, 7) == -1);
    assert(plays == 2);
}

void CheckCalls() {
    int n = 2;
    uint8_t* base = scripts;
    kNumScripts = reinterpret_cast<uintptr_t>(&n);
    kScriptsPtr = reinterpret_cast<uintptr_t>(&base);
    kStatementBlockExec = reinterpret_cast<uintptr_t>(&Execute);
    assert(!CallScript(-1) && !CallScript(2));
    assert(CallScript(1));
    assert(!CallScript(1, {-42, 0x100000001LL}));
    assert(CallScript(1, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}));
    assert(!CallScript(1, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}));
    assert(calls == 3);
}
} // namespace

int main() {
    CheckPositions(0x00DCC210u);
    wbsdk::detail::UseSteamAddresses();
    CheckPositions(0x00DD1570u);
    CheckCalls();
    CheckNames();
    CheckConditions();
    CheckSound();
    std::puts("position layout, script arguments, OR chains and sound data passed");
}
