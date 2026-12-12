#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

static std::string GetExeDir() {
    char buf[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string s(buf);
    size_t pos = s.find_last_of("\\/");
    return (pos != std::string::npos) ? s.substr(0, pos) : ".";
}

static std::string DirName(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return (pos != std::string::npos) ? p.substr(0, pos) : ".";
}

static bool FileExists(const std::string& path) {
    DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::string QuoteArg(const std::string& s) {
    if (s.find_first_of(" \t\"") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else out += c;
    }
    out += "\"";
    return out;
}

static void PrintUsage() {
    std::printf(
        "Warbfuncs | Warband 1.174\n"
        "Usage:\n"
        "  WarbfuncsLoader.exe --dll <plugin.dll> [--exe <mb_warband.exe>] [--silent] [-- <game args>]\n"
        "\n"
        "Defaults:\n"
        "  --exe  mb_warband.exe next to the loader (or current directory)\n"
        "  --dll  WarbfuncsShowcase.dll next to the loader\n"
    );
}

static bool InjectDll(HANDLE process, const std::string& dllPath) {
    char fullPath[MAX_PATH] = {};
    DWORD len = GetFullPathNameA(dllPath.c_str(), MAX_PATH, fullPath, nullptr);
    if (len == 0 || len >= MAX_PATH) {
        std::fprintf(stderr, "GetFullPathNameA failed for %s (err=%lu)\n", dllPath.c_str(), GetLastError());
        return false;
    }

    size_t size = std::strlen(fullPath) + 1;
    void* remoteBuf = VirtualAllocEx(process, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteBuf) {
        std::fprintf(stderr, "VirtualAllocEx failed (err=%lu)\n", GetLastError());
        return false;
    }

    SIZE_T written = 0;
    if (!WriteProcessMemory(process, remoteBuf, fullPath, size, &written) || written != size) {
        std::fprintf(stderr, "WriteProcessMemory failed (err=%lu)\n", GetLastError());
        VirtualFreeEx(process, remoteBuf, 0, MEM_RELEASE);
        return false;
    }

    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    auto loadLib = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(k32, "LoadLibraryA"));
    if (!loadLib) {
        std::fprintf(stderr, "GetProcAddress(LoadLibraryA) failed\n");
        VirtualFreeEx(process, remoteBuf, 0, MEM_RELEASE);
        return false;
    }

    HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLib, remoteBuf, 0, nullptr);
    if (!thread) {
        std::fprintf(stderr, "CreateRemoteThread failed (err=%lu)\n", GetLastError());
        VirtualFreeEx(process, remoteBuf, 0, MEM_RELEASE);
        return false;
    }

    DWORD waitRes = WaitForSingleObject(thread, 15000);
    DWORD remoteModule = 0;
    GetExitCodeThread(thread, &remoteModule);
    CloseHandle(thread);
    VirtualFreeEx(process, remoteBuf, 0, MEM_RELEASE);

    if (waitRes != WAIT_OBJECT_0 || remoteModule == 0) {
        std::fprintf(stderr, "DLL injection failed (wait=%lu, hmod=0x%lX)\n", waitRes, remoteModule);
        return false;
    }
    return true;
}

int main(int argc, char** argv) {
    std::string exeDir = GetExeDir();
    std::string exePath;
    std::string dllPath;
    std::string extraArgs;
    bool silent = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            PrintUsage();
            return 0;
        } else if ((std::strcmp(argv[i], "--exe") == 0 || std::strcmp(argv[i], "--game") == 0) && i + 1 < argc) {
            exePath = argv[++i];
        } else if (std::strcmp(argv[i], "--dll") == 0 && i + 1 < argc) {
            dllPath = argv[++i];
        } else if (std::strcmp(argv[i], "--silent") == 0) {
            silent = true;
        } else if (std::strcmp(argv[i], "--") == 0) {
            for (int j = i + 1; j < argc; ++j) {
                extraArgs += " ";
                extraArgs += QuoteArg(argv[j]);
            }
            break;
        } else if (dllPath.empty() && std::strstr(argv[i], ".dll") != nullptr) {
            dllPath = argv[i];
        } else if (exePath.empty() && std::strstr(argv[i], ".exe") != nullptr) {
            exePath = argv[i];
        }
    }

    if (exePath.empty()) {
        if (FileExists(exeDir + "\\mb_warband.exe")) exePath = exeDir + "\\mb_warband.exe";
        else exePath = "mb_warband.exe";
    }
    if (dllPath.empty()) {
        dllPath = exeDir + "\\WarbfuncsShowcase.dll";
    }

    if (!FileExists(exePath)) {
        std::fprintf(stderr, "mb_warband.exe not found: %s\n", exePath.c_str());
        return 1;
    }
    if (!FileExists(dllPath)) {
        std::fprintf(stderr, "Plugin DLL not found: %s\n", dllPath.c_str());
        return 1;
    }

    char fullExe[MAX_PATH] = {};
    GetFullPathNameA(exePath.c_str(), MAX_PATH, fullExe, nullptr);
    std::string workDir = DirName(fullExe);
    std::string cmdLine = QuoteArg(fullExe) + extraArgs;

    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    std::string mutableCmd = cmdLine;

    if (!CreateProcessA(fullExe, mutableCmd.data(), nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED, nullptr, workDir.c_str(), &si, &pi)) {
        std::fprintf(stderr, "CreateProcessA failed for %s (err=%lu)\n", fullExe, GetLastError());
        return 2;
    }

    if (!InjectDll(pi.hProcess, dllPath)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 3;
    }

    ResumeThread(pi.hThread);
    if (!silent) {
        std::printf("SDK_CHILD_PID=%lu\n", pi.dwProcessId);
        std::fflush(stdout);
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
