#pragma once

#include "wbsdk/addresses.h"
#include "wbsdk/types.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>

namespace wbsdk {
namespace vm {

// one compiled operation in a statement block
struct Operation {
    uint32_t opcode;        // +0x00 (low 28 bits = opcode, bit 31 = cf_negate, bit 30 = this_or_next)
    uint32_t pad04;         // +0x04
    int32_t  numOperands;   // +0x08
    uint32_t pad0C;         // +0x0C
    int64_t  operands[16];  // +0x10..+0x8F
    int32_t  jumpTarget;    // +0x90
    uint32_t pad94;         // +0x94
};

static_assert(sizeof(Operation) == 0x98);

struct OpcodeContext {
    Operation* op = nullptr;
    int64_t*   locals = nullptr;
    int*       contextFlags = nullptr;
    int*       errorCount = nullptr;

    uint32_t OpcodeId() const { return op ? (op->opcode & 0x0FFFFFFFu) : 0u; }
    bool     IsNegated() const { return op && ((op->opcode & 0x80000000u) != 0u); }
    int      NumArgs() const { return op ? op->numOperands : 0; }

    // Evaluates operand[idx] (handles immediates, :locals, $globals, reg0..127 natively).
    int64_t ReadArg(int idx, int* outTag = nullptr) const;
    // Writes a return value into operand[0] (destination :local / $global / regN).
    void    SetReturn(int64_t value) const;
};

// return false to fail a condition. the dispatcher handles negation.
using OpcodeHandler = std::function<bool(const OpcodeContext&)>;

bool InstallOpcodeHook();
bool UninstallOpcodeHook();

// false on a duplicate id, missing handler or failed hook
bool RegisterOpcode(uint32_t opcode, OpcodeHandler handler);
void UnregisterOpcode(uint32_t opcode);

// Registers: reg0..reg127, s0..s127, pos0..pos127, fixed_point_multiplier.
int64_t GetReg(int idx);
void    SetReg(int idx, int64_t value);

std::string GetStringReg(int idx);
void        SetStringReg(int idx, const char* text);

float* GetPosReg(int idx); // 16-float rgl::matrix (pos0..pos127), xyz at indices 12..14
int    GetFixedPointMultiplier();
void   SetFixedPointMultiplier(int mult);

// Scripts from scripts.txt: lookup by name/id and execute with up to 16 int64_t parameters.
int         GetScriptCount();
const char* GetScriptId(int scriptNo);
int         FindScriptById(const char* scriptId); // -1 for a missing or ambiguous name
bool        CallScript(int scriptNo, std::initializer_list<int64_t> params = {});
bool        CallScriptById(const char* scriptId, std::initializer_list<int64_t> params = {});

} // namespace vm
} // namespace wbsdk
