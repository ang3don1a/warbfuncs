#pragma once

#include <cstdarg>
#include <cstdint>
#include <string>

namespace wbsdk {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error,
};

class Logger {
public:
    static bool Init(const std::wstring& logPath);
    static void Shutdown();
    static void Write(LogLevel level, const char* tag, const char* fmt, ...);
    static void WriteV(LogLevel level, const char* tag, const char* fmt, va_list args);
    static std::wstring GetBaseDir();
};

} // namespace wbsdk

#define LOG_DEBUG(tag, ...) ::wbsdk::Logger::Write(::wbsdk::LogLevel::Debug, tag, __VA_ARGS__)
#define LOG_INFO(tag, ...)  ::wbsdk::Logger::Write(::wbsdk::LogLevel::Info,  tag, __VA_ARGS__)
#define LOG_WARN(tag, ...)  ::wbsdk::Logger::Write(::wbsdk::LogLevel::Warn,  tag, __VA_ARGS__)
#define LOG_ERROR(tag, ...) ::wbsdk::Logger::Write(::wbsdk::LogLevel::Error, tag, __VA_ARGS__)
