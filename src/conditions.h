#pragma once

#include <cstdint>

namespace wbsdk::vm::detail {

template<class Condition>
bool Evaluate(uint32_t opcode, int& skip, Condition condition) {
    // the rest of a successful chain can include native and custom conditions
    const bool more = (opcode & 0x40000000u) != 0;
    if (skip) {
        if (!more) skip = 0;
        return true;
    }
    bool passed = condition();
    if (opcode & 0x80000000u) passed = !passed;
    if (!more) return passed;
    skip = passed ? 1 : 0;
    return true;
}

} // namespace wbsdk::vm::detail
