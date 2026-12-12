#pragma once

#include "wbsdk/addresses.h"
#include "wbsdk/types.h"

#include <cstdint>

struct IDirect3DDevice9;
struct IDirect3DSurface9;

namespace wbsdk {
namespace render {

enum class ImageFormat : int {
    Bmp = 0,
    Jpg = 1,
    Tga = 2,
    Png = 3,
    Dds = 4,
};

inline IDirect3DDevice9* GetD3D9Device() {
    if (!wb::addr::kD3D9DevicePtr) return nullptr;
    return *reinterpret_cast<IDirect3DDevice9**>(wb::addr::kD3D9DevicePtr);
}

inline IDirect3DSurface9* GetBackBufferSurface() {
    if (!wb::addr::kD3D9BackBufferPtr) return nullptr;
    return *reinterpret_cast<IDirect3DSurface9**>(wb::addr::kD3D9BackBufferPtr);
}

// uses the current D3D9 backbuffer
inline bool SaveScreenshot(const char* path, ImageFormat fmt = ImageFormat::Png) {
    if (!path || !path[0] || !wb::addr::kSaveBackbuffer) return false;
    using Fn = bool(__cdecl*)(const char*, int);
    return reinterpret_cast<Fn>(wb::addr::kSaveBackbuffer)(path, static_cast<int>(fmt));
}

// terrain height in the current mission
inline float GetMissionGroundElevation(wb::Mission* m, float x, float y, float zHint = 0.0f) {
    if (!m || !wb::addr::kMissionGroundElev) return zHint;
    float p[3] = {x, y, zHint};
    using Fn = float(__attribute__((thiscall))*)(wb::Mission*, const float*);
    return reinterpret_cast<Fn>(wb::addr::kMissionGroundElev)(m, p);
}

// Reads the active 3D mission camera transform (4x4 column-major / rgl::matrix: 16 floats).
inline bool GetMissionCameraMatrix(wb::Mission* m, float outMat16[16]) {
    if (!m || !outMat16 || !wb::addr::kMissionGetCamera) return false;
    using Fn = float*(__attribute__((thiscall))*)(wb::Mission*, float*);
    reinterpret_cast<Fn>(wb::addr::kMissionGetCamera)(m, outMat16);
    return true;
}

} // namespace render
} // namespace wbsdk
