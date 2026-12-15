#pragma once

#include <cstdint>

namespace wbsdk::detail {

// Use the encoded operands. The resolved values can change on every call.
inline uint64_t SiteKey(uint32_t opcode, const int64_t* args, int count) {
    uint64_t key = opcode + 1ull;
    for (int i = 0; i < count; ++i) {
        key ^= static_cast<uint64_t>(args[i]) + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2);
    }
    return key;
}

}
