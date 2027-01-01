#include "wbsdk/vm.h"
#include "conditions.h"
#include "trace_buffer.h"
#include "callbacks.h"
#include "wbsdk/logger.h"
#include "wbsdk/memory.h"

#include <cstring>
#include <memory>
#include "wbsdk/aob_scanner.h"
#include <unordered_map>
#include <vector>

namespace wbsdk {
namespace vm {
namespace {

using OpExecuteFn   = bool(__attribute__((thiscall))*)(Operation*, int64_t*, int*, int*);
using GetOperandFn  = int64_t(__attribute__((thiscall))*)(Operation*, int64_t*, const int*, int*);
using SetReturnFn   = void(__attribute__((thiscall))*)(Operation*, int64_t*, const int64_t*);
using ExecBlockFn   = bool(__attribute__((thiscall))*)(void*, int, int, const int*, int64_t*, int);
using RglAssignFn   = void(__attribute__((thiscall))*)(wb::RglString*, const char*);

bool     g_opHookInstalled = false;
uint8_t  g_origCallBytes[5]{};
std::vector<uint8_t> g_installedCall;
std::unordered_map<uint32_t, std::shared_ptr<OpcodeHandler>> g_customOps;

detail::TraceBuffer trace;

bool Execute(Operation* op, int64_t* locals, int* ctxFlags, int* errCnt) {
    if (op && !g_customOps.empty()) {
        uint32_t id = op->opcode & 0x0FFFFFFFu;
        auto it = g_customOps.find(id);
        if (it != g_customOps.end()) {
            if (wbsdk::detail::stopping) return false;
            wbsdk::detail::CallbackScope scope;
            OpcodeContext ctx{op, locals, ctxFlags, errCnt};
            auto handler = it->second; // can unregister itself
            auto& skip = *reinterpret_cast<int*>(wb::addr::kVmSkipOr);
            return detail::Evaluate(op->opcode, skip, [&] { return (*handler)(ctx); });
        }
    }
    return reinterpret_cast<OpExecuteFn>(wb::addr::kOperationExecute)(op, locals, ctxFlags, errCnt);
}

bool __attribute__((thiscall)) HookedOperationExecute(Operation* op, int64_t* locals, int* flags, int* errors) {
    if (!trace.active || !op || wbsdk::detail::stopping) return Execute(op, locals, flags, errors);
    wbsdk::detail::CallbackScope scope;
    return trace.Observe(*op, wbsdk::detail::frameNumber, errors, wb::GetGlobalVar,
                         [&] { return Execute(op, locals, flags, errors); });
}

} // namespace

int64_t OpcodeContext::ReadArg(int idx, int* outTag) const {
    if (outTag) *outTag = 0;
    if (!op || idx >= 16 || !wb::addr::kOpGetOperandValue || idx < 0 || idx >= op->numOperands) return 0;
    int tag = 0;
    int64_t v = reinterpret_cast<GetOperandFn>(wb::addr::kOpGetOperandValue)(op, locals, &idx, &tag);
    if (outTag) *outTag = tag;
    return v;
}

void OpcodeContext::SetReturn(int64_t value) const {
    if (!op || op->numOperands < 1 || !wb::addr::kOpSetReturnValue) return;
    reinterpret_cast<SetReturnFn>(wb::addr::kOpSetReturnValue)(op, locals, &value);
}

bool InstallOpcodeHook() {
    if (wbsdk::detail::stopping) return false;
    if (g_opHookInstalled) return true;
    if (!AobScanner::SelectBuild()) return false;
    uintptr_t site = wb::addr::kOperationExecuteCall;
    if (!site || *reinterpret_cast<const uint8_t*>(site) != 0xE8u) {
        LOG_ERROR("VM", "invalid kOperationExecuteCall site 0x%08X", static_cast<unsigned>(site));
        return false;
    }
    std::memcpy(g_origCallBytes, reinterpret_cast<const void*>(site), 5);
    uint32_t target = 0;
    std::memcpy(&target, g_origCallBytes + 1, 4);
    if (site + 5u + target != wb::addr::kOperationExecute) return false;
    int32_t rel = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(&HookedOperationExecute) - (site + 5u));
    std::vector<uint8_t> patch(5);
    patch[0] = 0xE8u;
    std::memcpy(patch.data() + 1, &rel, 4);

    if (!Memory::PatchBytes(site, std::vector<uint8_t>(g_origCallBytes, g_origCallBytes + 5), patch)) {
        LOG_ERROR("VM", "failed to patch operation::execute callsite at 0x%08X", static_cast<unsigned>(site));
        return false;
    }
    g_installedCall = std::move(patch);
    g_opHookInstalled = true;
    LOG_INFO("VM", "installed custom opcode hook at 0x%08X", static_cast<unsigned>(site));
    return true;
}

bool UninstallOpcodeHook() {
    if (!g_opHookInstalled) return true;
    if (wbsdk::detail::callbackDepth) return false;
    const auto site = wb::addr::kOperationExecuteCall;
    if (!site || !Memory::PatchBytes(site, g_installedCall,
            std::vector<uint8_t>(g_origCallBytes, g_origCallBytes + 5))) return false;
    trace = {};
    g_customOps.clear();
    g_installedCall.clear();
    g_opHookInstalled = false;
    return true;
}

bool StartTrace(const TraceOptions& opts) {
    if (!wbsdk::detail::running || wbsdk::detail::stopping || trace.active || trace.depth) return false;
    detail::TraceBuffer next;
    if (!next.Begin(opts, wb::GetGlobalVar) || !InstallOpcodeHook()) return false;
    trace = std::move(next);
    return true;
}

TraceBatch DrainTrace() {
    if (trace.depth) return {};
    trace.Sample(wbsdk::detail::frameNumber, wb::GetGlobalVar);
    return trace.Drain();
}

void StopTrace() {
    if (!trace.depth) trace.Sample(wbsdk::detail::frameNumber, wb::GetGlobalVar);
    trace.active = false;
}

bool Tracing() { return trace.active; }

bool RegisterOpcode(uint32_t opcode, OpcodeHandler handler) {
    if (!handler || opcode > 0x0fffffffu || g_customOps.count(opcode)) return false;
    if (!InstallOpcodeHook()) return false;
    return g_customOps.emplace(opcode, std::make_shared<OpcodeHandler>(std::move(handler))).second;
}

void UnregisterOpcode(uint32_t opcode) {
    g_customOps.erase(opcode & 0x0FFFFFFFu);
}

int64_t GetReg(int idx) {
    if (idx < 0 || idx >= 128 || !wb::addr::kVmRegisters) return 0;
    return reinterpret_cast<const int64_t*>(wb::addr::kVmRegisters)[idx];
}

void SetReg(int idx, int64_t value) {
    if (idx < 0 || idx >= 128 || !wb::addr::kVmRegisters) return;
    reinterpret_cast<int64_t*>(wb::addr::kVmRegisters)[idx] = value;
}

std::string GetStringReg(int idx) {
    if (idx < 0 || idx >= 128 || !wb::addr::kVmStringRegisters) return {};
    auto* arr = reinterpret_cast<uint8_t*>(wb::addr::kVmStringRegisters);
    const char* s = reinterpret_cast<wb::RglString*>(arr + static_cast<size_t>(idx) * 0x90u)->CStr();
    return s ? std::string(s) : std::string();
}

void SetStringReg(int idx, const char* text) {
    if (idx < 0 || idx >= 128 || !wb::addr::kVmStringRegisters) return;
    auto* arr = reinterpret_cast<uint8_t*>(wb::addr::kVmStringRegisters);
    auto* dst = reinterpret_cast<wb::RglString*>(arr + static_cast<size_t>(idx) * 0x90u);
    reinterpret_cast<RglAssignFn>(wb::addr::kRglStringAssignCstr)(dst, text ? text : "");
}

float* GetPosReg(int idx) {
    if (idx < 0 || idx >= 128 || !wb::addr::kVmPositions) return nullptr;
    auto* arr = reinterpret_cast<uint8_t*>(wb::addr::kVmPositions);
    return reinterpret_cast<float*>(arr + static_cast<size_t>(idx) * 0x40u);
}

int GetFixedPointMultiplier() {
    return wb::addr::kFixedPointMult ? *reinterpret_cast<const int*>(wb::addr::kFixedPointMult) : 1;
}

void SetFixedPointMultiplier(int mult) {
    if (wb::addr::kFixedPointMult && mult > 0) {
        *reinterpret_cast<int*>(wb::addr::kFixedPointMult) = mult;
    }
}

int GetScriptCount() {
    return wb::addr::kNumScripts ? *reinterpret_cast<const int*>(wb::addr::kNumScripts) : 0;
}

const char* GetScriptId(int scriptNo) {
    int n = GetScriptCount();
    if (scriptNo < 0 || scriptNo >= n || !wb::addr::kScriptsPtr) return "";
    auto* base = *reinterpret_cast<uint8_t**>(wb::addr::kScriptsPtr);
    if (!base) return "";
    auto* scr = base + static_cast<size_t>(scriptNo) * wb::addr::script_off::kStride;
    return wb::Field<wb::RglString>(scr, wb::addr::script_off::kId).CStr();
}

int FindScriptById(const char* scriptId) {
    if (!scriptId || !scriptId[0]) return -1;
    int n = GetScriptCount();
    int match = -1;
    for (int i = 0; i < n; ++i) {
        const char* cur = GetScriptId(i);
        if (!cur || std::strcmp(cur, scriptId) != 0) continue;
        // dplmc_copy_upgrade_to_all_heroes in Gekokujo, 15 ops vs 27
        if (match >= 0) return -1;
        match = i;
    }
    return match;
}

bool CallScript(int scriptNo, std::initializer_list<int64_t> params) {
    if (params.size() > 16) return false;
    int n = GetScriptCount();
    if (scriptNo < 0 || scriptNo >= n || !wb::addr::kScriptsPtr || !wb::addr::kStatementBlockExec) return false;
    auto* base = *reinterpret_cast<uint8_t**>(wb::addr::kScriptsPtr);
    if (!base) return false;

    int64_t paramBuf[16]{};
    int count = 0;
    for (int64_t v : params) {
        paramBuf[count++] = v;
    }
    void* sb = base + static_cast<size_t>(scriptNo) * wb::addr::script_off::kStride + wb::addr::script_off::kStatementBlock;
    // store_script_param reads the count through a pointer
    return reinterpret_cast<ExecBlockFn>(wb::addr::kStatementBlockExec)(sb, 0x200000, 0, &count, paramBuf, -1);
}

bool CallScriptById(const char* scriptId, std::initializer_list<int64_t> params) {
    int idx = FindScriptById(scriptId);
    return idx >= 0 ? CallScript(idx, params) : false;
}

} // namespace vm
} // namespace wbsdk
