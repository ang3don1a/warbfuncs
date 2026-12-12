#include "wbsdk/crash_handler.h"
#include "wbsdk/logger.h"

#include <windows.h>
#include <dbghelp.h>
#include <atomic>
#include <cstdio>
#include <string>

namespace wbsdk {

namespace {

std::wstring g_crashDir;
LPTOP_LEVEL_EXCEPTION_FILTER g_prevFilter = nullptr;
bool g_installed = false;
std::atomic<bool> g_handlingCrash{false};

void DescribeAddress(DWORD addr, char* out, size_t outSize) {
    HMODULE mod = nullptr;
    if (GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(addr)),
            &mod) && mod) {
        char modPath[MAX_PATH]{};
        GetModuleFileNameA(mod, modPath, MAX_PATH);
        const char* base = modPath;
        for (const char* p = modPath; *p; ++p) {
            if (*p == '\\' || *p == '/') base = p + 1;
        }
        DWORD offset = addr - reinterpret_cast<DWORD>(mod);
        snprintf(out, outSize, "%s+0x%08lX (0x%08lX)", base, static_cast<unsigned long>(offset), static_cast<unsigned long>(addr));
    } else {
        snprintf(out, outSize, "0x%08lX", static_cast<unsigned long>(addr));
    }
}

void WriteCrashReport(EXCEPTION_POINTERS* ep, const std::wstring& txtPath, const std::wstring& dmpPath) {
    HANDLE hFile = CreateFileW(dmpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool dumpOk = false;
    if (hFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei{};
        mei.ThreadId = GetCurrentThreadId();
        mei.ExceptionPointers = ep;
        mei.ClientPointers = FALSE;
        dumpOk = MiniDumpWriteDump(
            GetCurrentProcess(),
            GetCurrentProcessId(),
            hFile,
            static_cast<MINIDUMP_TYPE>(MiniDumpWithDataSegs | MiniDumpWithHandleData | MiniDumpWithThreadInfo),
            &mei,
            nullptr,
            nullptr
        ) != FALSE;
        CloseHandle(hFile);
    }

    FILE* f = _wfopen(txtPath.c_str(), L"w");
    if (!f) return;

    EXCEPTION_RECORD* er = ep->ExceptionRecord;
    CONTEXT* ctx = ep->ContextRecord;

    char eipDesc[256]{};
    DescribeAddress(ctx->Eip, eipDesc, sizeof(eipDesc));

    fprintf(f, "=== WARBAND SDK CRASH REPORT ===\n");
    fprintf(f, "Exception Code : 0x%08lX\n", static_cast<unsigned long>(er->ExceptionCode));
    fprintf(f, "Exception Flags: 0x%08lX\n", static_cast<unsigned long>(er->ExceptionFlags));
    fprintf(f, "Exception Addr : %s\n", eipDesc);
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        fprintf(f, "Access Violation: %s address 0x%08lX\n",
                er->ExceptionInformation[0] == 0 ? "READ" :
                er->ExceptionInformation[0] == 1 ? "WRITE" : "DEP",
                static_cast<unsigned long>(er->ExceptionInformation[1]));
    }
    fprintf(f, "MiniDump Saved : %s\n", dumpOk ? "YES" : "NO");
    fprintf(f, "\n--- Registers (x86) ---\n");
    fprintf(f, "EAX=0x%08lX EBX=0x%08lX ECX=0x%08lX EDX=0x%08lX\n",
            static_cast<unsigned long>(ctx->Eax), static_cast<unsigned long>(ctx->Ebx),
            static_cast<unsigned long>(ctx->Ecx), static_cast<unsigned long>(ctx->Edx));
    fprintf(f, "ESI=0x%08lX EDI=0x%08lX EBP=0x%08lX ESP=0x%08lX\n",
            static_cast<unsigned long>(ctx->Esi), static_cast<unsigned long>(ctx->Edi),
            static_cast<unsigned long>(ctx->Ebp), static_cast<unsigned long>(ctx->Esp));
    fprintf(f, "EIP=0x%08lX EFLAGS=0x%08lX\n",
            static_cast<unsigned long>(ctx->Eip), static_cast<unsigned long>(ctx->EFlags));

    fprintf(f, "\n--- Stack Walk ---\n");
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);

    CONTEXT walkCtx = *ctx;
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = walkCtx.Eip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = walkCtx.Ebp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = walkCtx.Esp;
    frame.AddrStack.Mode = AddrModeFlat;

    for (int i = 0; i < 32; ++i) {
        if (!StackWalk64(
                IMAGE_FILE_MACHINE_I386,
                GetCurrentProcess(),
                GetCurrentThread(),
                &frame,
                &walkCtx,
                nullptr,
                SymFunctionTableAccess64,
                SymGetModuleBase64,
                nullptr)) {
            break;
        }
        if (frame.AddrPC.Offset == 0) break;
        char frameDesc[256]{};
        DescribeAddress(static_cast<DWORD>(frame.AddrPC.Offset), frameDesc, sizeof(frameDesc));
        fprintf(f, "  [%02d] %s\n", i, frameDesc);
    }

    SymCleanup(GetCurrentProcess());
    fflush(f);
    fclose(f);
}

LONG WINAPI TopLevelExceptionFilter(EXCEPTION_POINTERS* ep) {
    if (g_handlingCrash.exchange(true)) {
        return EXCEPTION_EXECUTE_HANDLER;
    }

    CreateDirectoryW(g_crashDir.c_str(), nullptr);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t name[64]{};
    swprintf(name, 64, L"\\crash_%04u%02u%02u_%02u%02u%02u_%lu",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, GetCurrentProcessId());
    const auto path = g_crashDir + name;
    WriteCrashReport(ep, path + L".txt", path + L".dmp");
    g_handlingCrash.store(false);

    if (g_prevFilter) {
        return g_prevFilter(ep);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

void CrashHandler::Install(const std::wstring& crashDir) {
    if (g_installed) return;
    g_crashDir = crashDir;
    g_handlingCrash.store(false);
    // first chance exceptions include ones Warband handles itself.
    g_prevFilter = SetUnhandledExceptionFilter(TopLevelExceptionFilter);
    g_installed = true;
}

void CrashHandler::Uninstall() {
    if (!g_installed) return;
    auto current = SetUnhandledExceptionFilter(g_prevFilter);
    if (current != TopLevelExceptionFilter) SetUnhandledExceptionFilter(current);
    g_prevFilter = nullptr;
    g_installed = false;
}

} // namespace wbsdk
