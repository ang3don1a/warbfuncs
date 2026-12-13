#pragma once

#include "wbsdk/types.h"

#include <cstdint>
#include <cstring>

namespace wbsdk::sound {
namespace detail {

inline int Play(int soundNo, int flags, const float* xyz) {
    if (soundNo < 0 || !wb::addr::kSoundPlay || !wb::addr::kSoundDataInit) return -1;
    auto* game = wb::GetCurGame();
    if (!game) return -1;

    using InitFn = void(__attribute__((thiscall))*)(void*, int);
    using PlayFn = void(__attribute__((thiscall))*)(void*, int, void*, int*);
    alignas(16) uint8_t data[0x120]{};
    reinterpret_cast<InitFn>(wb::addr::kSoundDataInit)(data, flags);

    // both 599 and 600 send the result to the game's last sound slot
    auto* handle = &wb::Field<int>(game, wb::addr::game_off::kLastSoundHandle);
    std::memcpy(data, &handle, sizeof(handle));
    // +8 holds the flags set by the constructor
    if (xyz) std::memcpy(data + 0x0c, xyz, 3 * sizeof(float));
    int variation = 0;
    reinterpret_cast<PlayFn>(wb::addr::kSoundPlay)(
        reinterpret_cast<void*>(wb::addr::kSoundManager), soundNo, data, &variation);
    return *handle;
}

} // namespace detail

inline int PlayGlobal(int soundNo, int flags = 0) {
    return detail::Play(soundNo, flags, nullptr);
}

inline int PlayAtPosition(int soundNo, float x, float y, float z, int flags = 0) {
    const float pos[] = {x, y, z};
    return detail::Play(soundNo, flags, pos);
}

} // namespace wbsdk::sound
