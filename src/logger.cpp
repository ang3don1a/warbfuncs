#include "wbsdk/logger.h"

#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <mutex>

namespace wbsdk {

namespace {
std::mutex g_logMutex;
FILE* g_logFile = nullptr;
std::wstring g_baseDir;

const char* LevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO ";
}
} // namespace

bool Logger::Init(const std::wstring& logPath) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile) {
        fclose(g_logFile);
        g_logFile = nullptr;
    }

    size_t slash = logPath.find_last_of(L"\\/");
    g_baseDir.clear();
    if (slash != std::wstring::npos) {
        g_baseDir = logPath.substr(0, slash);
    }

    g_logFile = _wfopen(logPath.c_str(), L"a");
    if (!g_logFile) {
        return false;
    }

    setvbuf(g_logFile, nullptr, _IONBF, 0);
    return true;
}

void Logger::Shutdown() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile) {
        fflush(g_logFile);
        fclose(g_logFile);
        g_logFile = nullptr;
    }
}

std::wstring Logger::GetBaseDir() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_baseDir;
}

void Logger::Write(LogLevel level, const char* tag, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteV(level, tag, fmt, args);
    va_end(args);
}

void Logger::WriteV(LogLevel level, const char* tag, const char* fmt, va_list args) {
    std::lock_guard<std::mutex> lock(g_logMutex);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char msgBuf[4096];
    vsnprintf(msgBuf, sizeof(msgBuf), fmt, args);

    char lineBuf[4352];
    int len = snprintf(
        lineBuf,
        sizeof(lineBuf),
        "[%02u:%02u:%02u.%03u] [%s] [T:%04lu] [%s] %s\n",
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        LevelToString(level),
        static_cast<unsigned long>(GetCurrentThreadId()),
        tag ? tag : "CORE",
        msgBuf
    );

    if (len > 0) {
        OutputDebugStringA(lineBuf);
        if (g_logFile) {
            fwrite(lineBuf, 1, std::min(static_cast<size_t>(len), sizeof(lineBuf) - 1), g_logFile);
            fflush(g_logFile);
        }
    }
}

} // namespace wbsdk
