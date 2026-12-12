#pragma once

#include <string>

namespace wbsdk {

class CrashHandler {
public:
    static void Install(const std::wstring& crashDir);
    static void Uninstall();
};

} // namespace wbsdk
