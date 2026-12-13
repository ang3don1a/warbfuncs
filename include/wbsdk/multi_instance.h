#pragma once

namespace wbsdk {

struct MultiInstanceOptions {
    bool unlockMultiInstance = false;
    bool forceWindowed       = false;
    bool forceMute           = false;
    bool skipLauncherAndIntro= false;
};

class MultiInstance {
public:
    static bool Install(const MultiInstanceOptions& opts = {});
    static bool Uninstall();
};

} // namespace wbsdk
