#pragma once

#include "wbsdk/addresses.h"
#include "wbsdk/types.h"

#include <cstdint>
#include <cstring>

namespace wbsdk {
namespace sound {

// needs a live game for the listener
inline int PlayGlobal(int soundNo, int flags = 0) {
    wb::Game* game = wb::GetCurGame();
    if (!game || soundNo < 0 || !wb::addr::kSoundPlay || !wb::addr::kSoundDataInit) return -1;

    alignas(16) uint8_t sndData[0x120]{};
    alignas(16) uint8_t outHandle[0x40]{};

    using InitFn = void(__attribute__((thiscall))*)(void*, int);
    using PlayFn = int(__attribute__((thiscall))*)(void*, int, void*, void*);

    reinterpret_cast<InitFn>(wb::addr::kSoundDataInit)(sndData, flags);
    // opcode 600 uses the listener at game + 0x198d8
    *reinterpret_cast<void**>(sndData) = reinterpret_cast<uint8_t*>(game) + 0x198D8u;
    return reinterpret_cast<PlayFn>(wb::addr::kSoundPlay)(
        reinterpret_cast<void*>(wb::addr::kSoundManager), soundNo, sndData, outHandle);
}

// use the module sound number from sounds.txt
inline int PlayAtPosition(int soundNo, float x, float y, float z, int flags = 0) {
    if (soundNo < 0 || !wb::addr::kSoundPlay || !wb::addr::kSoundDataInit) return -1;

    alignas(16) uint8_t sndData[0x120]{};
    alignas(16) uint8_t outHandle[0x40]{};

    using InitFn = void(__attribute__((thiscall))*)(void*, int);
    using PlayFn = int(__attribute__((thiscall))*)(void*, int, void*, void*);

    reinterpret_cast<InitFn>(wb::addr::kSoundDataInit)(sndData, flags);
    // position for opcode 599
    auto* pos = reinterpret_cast<float*>(sndData + 0x08u);
    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    return reinterpret_cast<PlayFn>(wb::addr::kSoundPlay)(
        reinterpret_cast<void*>(wb::addr::kSoundManager), soundNo, sndData, outHandle);
}

} // namespace sound
} // namespace wbsdk
