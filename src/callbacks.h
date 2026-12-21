#pragma once

#include <cstdint>

namespace wbsdk::detail {

// the game can reopen a menu or run another script inside a callback
inline unsigned callbackDepth = 0;
inline bool stopping = false;
inline bool frames = false;
inline bool running = false;

struct CallbackScope {
    CallbackScope() { ++callbackDepth; }
    ~CallbackScope() { --callbackDepth; }
    CallbackScope(const CallbackScope&) = delete;
    CallbackScope& operator=(const CallbackScope&) = delete;
};

} // namespace wbsdk::detail
