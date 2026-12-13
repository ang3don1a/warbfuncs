#include "wbsdk/ui.h"
#include "wbsdk/addresses.h"
#include "wbsdk/types.h"

#include <algorithm>

namespace wbsdk {
namespace ui {
namespace {

using CreateContFn     = void*(__cdecl*)(const wb::RglString*, uint8_t);
using CreateMenuBtnFn  = void*(__cdecl*)(void*, const wb::RglString*, const wb::RglString*,
                                         const float*, const float*, const float*, const uint32_t*);
using CreateMedBtnFn   = void*(__cdecl*)(void*, const wb::RglString*, const wb::RglString*,
                                         float, float, float);
using CreateLabelFn    = void*(__cdecl*)(void*, const wb::RglString*, const wb::RglString*,
                                         const float*, const float*, const float*);
using CreateTextBoxFn  = void*(__cdecl*)(void*, const wb::RglString*, const wb::RglString*,
                                         const float*, const float*, const float*, const float*, const uint32_t*);
using WidgetSetPosFn   = void(__attribute__((thiscall))*)(void*, const float*);
using ResMgrGetMeshFn  = void*(__attribute__((thiscall))*)(void*, const wb::RglString*);
using MeshCreateCopyFn = void*(__attribute__((thiscall))*)(void*);
using RglStrCtorFn     = void(__attribute__((thiscall))*)(wb::RglString*, const char*);
using RglStrDtorFn     = void(__attribute__((thiscall))*)(wb::RglString*);
using CheckWidgetEvtFn = bool(__attribute__((thiscall))*)(void*, uint32_t);
using SetVec2Fn        = void(__attribute__((thiscall))*)(void*, const float*);
using SetU32Fn         = void(__attribute__((thiscall))*)(void*, const uint32_t*);
using SetMeshFn        = void(__attribute__((thiscall))*)(void*, int, void*);
using SetTextFn        = void(__attribute__((thiscall))*)(void*, float*, const wb::RglString*);
using ScalarDtorFn     = void*(__attribute__((thiscall))*)(void*, uint32_t);

struct ScopedRglStr {
    wb::RglString s{};
    explicit ScopedRglStr(const char* txt) {
        reinterpret_cast<RglStrCtorFn>(wb::addr::kRglStringCtorCstr)(&s, txt ? txt : "");
    }
    ~ScopedRglStr() {
        reinterpret_cast<RglStrDtorFn>(wb::addr::kRglStringDtor)(&s);
    }
    ScopedRglStr(const ScopedRglStr&) = delete;
    ScopedRglStr& operator=(const ScopedRglStr&) = delete;
};

void** Vtbl(void* w) { return w ? *reinterpret_cast<void***>(w) : nullptr; }

} // namespace

void SetPos(void* widget, float x, float y) {
    if (!widget || !wb::addr::kWidgetSetPos) return;
    float p[2] = {x, y};
    reinterpret_cast<WidgetSetPosFn>(wb::addr::kWidgetSetPos)(widget, p);
}

void SetSize(void* widget, float sx, float sy) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0x74 / 4]) return;
    float v[2] = {sx, sy};
    reinterpret_cast<SetVec2Fn>(vt[0x74 / 4])(widget, v);
}

void SetTextSize(void* widget, float sx, float sy) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0x7C / 4]) return;
    float v[2] = {sx, sy};
    reinterpret_cast<SetVec2Fn>(vt[0x7C / 4])(widget, v);
}

void SetTextFlags(void* widget, uint32_t flags) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0x84 / 4]) return;
    reinterpret_cast<SetU32Fn>(vt[0x84 / 4])(widget, &flags);
}

void SetTextColor(void* widget, uint32_t argb) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0xBC / 4]) return;
    reinterpret_cast<SetU32Fn>(vt[0xBC / 4])(widget, &argb);
}

void SetHighlightColor(void* widget, uint32_t argb) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0xC0 / 4]) return;
    reinterpret_cast<SetU32Fn>(vt[0xC0 / 4])(widget, &argb);
}

void SetText(void* widget, const char* text, uint32_t argb) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0xC8 / 4]) return;
    SetTextColor(widget, argb);
    ScopedRglStr s(text);
    float outBounds[2] = {0.0f, 0.0f};
    reinterpret_cast<SetTextFn>(vt[0xC8 / 4])(widget, outBounds, &s.s);
}

bool IsClicked(void* widget) {
    auto** vt = Vtbl(widget);
    if (!vt || !vt[0x58 / 4]) return false;
    return reinterpret_cast<CheckWidgetEvtFn>(vt[0x58 / 4])(widget, 0x10000u);
}

bool IsTypingInTextBox() {
    return wb::addr::kWindowManagerTyping &&
           (*reinterpret_cast<const uint8_t*>(wb::addr::kWindowManagerTyping) != 0);
}

std::string GetText(void* widget) {
    if (!widget) return {};
    const char* s = wb::Field<wb::RglString>(widget, 0x1F8u).CStr();
    return s ? std::string(s) : std::string();
}

std::string GetTextTrimmed(void* widget) {
    std::string s = GetText(widget);
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

void* AddMainMenuButton(void* initialWin, const char* id, const char* caption, float insertY) {
    if (!initialWin || !wb::addr::kCreateMenuButton) return nullptr;
    void* container = wb::Field<void*>(initialWin, 0x13Cu);
    if (!container) return nullptr;

    // keep exit at the bottom
    const uintptr_t kVanillaSlots[] = {0x178u, 0x17Cu, 0x180u, 0x184u, 0x188u, 0x18Cu, 0x190u, 0x194u};
    for (uintptr_t off : kVanillaSlots) {
        void* b = wb::Field<void*>(initialWin, off);
        if (!b) continue;
        float bx = wb::Field<float>(b, 0x1A4u);
        float by = wb::Field<float>(b, 0x1A8u);
        if (by <= insertY + 0.005f) {
            SetPos(b, bx, by - 0.04f);
        }
    }

    ScopedRglStr sid(id), scap(caption);
    float posX = 0.05f, posY = insertY, scale = 0.025f;
    uint32_t flags = 0x10u;
    void* btn = reinterpret_cast<CreateMenuBtnFn>(wb::addr::kCreateMenuButton)(
        container, &sid.s, &scap.s, &posX, &posY, &scale, &flags);
    if (btn) {
        SetTextFlags(btn, 0x10u);
        SetSize(btn, 0.185f, 0.031f);
        SetTextSize(btn, 0.022f, 0.030f);
        SetHighlightColor(btn, 0xFFFFDD00u);
        SetText(btn, caption, 0xFF110000u);
    }
    return btn;
}

bool ParchmentPanel::Open(const char* name, float x, float y, float w, float h, const char* meshName) {
    if (panel_) return true;
    if (!wb::addr::kCreateContainerWidget) return false;

    ScopedRglStr sname(name ? name : "sdk_panel");
    void* p = reinterpret_cast<CreateContFn>(wb::addr::kCreateContainerWidget)(&sname.s, 0);
    if (!p) return false;

    SetPos(p, x, y);
    SetSize(p, w, h);

    if (meshName && meshName[0] && wb::addr::kResourceMgr && wb::addr::kResMgrGetMesh && wb::addr::kMeshCreateCopy) {
        ScopedRglStr smesh(meshName);
        void* src = reinterpret_cast<ResMgrGetMeshFn>(wb::addr::kResMgrGetMesh)(
            reinterpret_cast<void*>(wb::addr::kResourceMgr), &smesh.s);
        if (src) {
            void* copy = reinterpret_cast<MeshCreateCopyFn>(wb::addr::kMeshCreateCopy)(src);
            auto** vt = Vtbl(p);
            if (copy && vt && vt[0x90 / 4]) {
                reinterpret_cast<SetMeshFn>(vt[0x90 / 4])(p, 0, copy);
            }
        }
    }
    panel_ = p;
    return true;
}

void ParchmentPanel::Close() {
    if (!panel_) return;
    void* p = panel_;
    panel_ = nullptr;

    if (wb::addr::kWindowManager) {
        auto* wm = reinterpret_cast<uint8_t*>(wb::addr::kWindowManager);
        auto& active = wb::Field<void*>(wm, 0x10u);
        if (active == p || std::find(children_.begin(), children_.end(), active) != children_.end()) {
            active = nullptr;
            if (wb::addr::kWindowManagerTyping)
                *reinterpret_cast<uint8_t*>(wb::addr::kWindowManagerTyping) = 0;
        }
        auto** first = *reinterpret_cast<void***>(wm + 0x04u);
        auto** last  = *reinterpret_cast<void***>(wm + 0x08u);
        if (first && last && last > first) {
            for (void** it = first; it < last; ++it) {
                if (*it == p) {
                    for (void** q = it + 1; q < last; ++q) *(q - 1) = *q;
                    *reinterpret_cast<void***>(wm + 0x08u) = last - 1;
                    break;
                }
            }
        }
    }
    children_.clear();
    auto** vt = Vtbl(p);
    if (vt && vt[0]) {
        reinterpret_cast<ScalarDtorFn>(vt[0])(p, 1u);
    }
}

void* ParchmentPanel::AddTitle(const char* id, const char* text, float y, uint32_t color) {
    if (!panel_) return nullptr;
    void* w = AddLabel(id, text, 0.04f, y, 0.025f, color);
    if (w) {
        SetTextFlags(w, 0x11u);
        SetSize(w, 0.42f, 0.036f);
        SetTextSize(w, 0.024f, 0.030f);
        SetText(w, text, color);
    }
    return w;
}

void* ParchmentPanel::AddLabel(const char* id, const char* text, float x, float y, float scale, uint32_t color) {
    if (!panel_ || !wb::addr::kCreateLabel) return nullptr;
    ScopedRglStr sid(id), stxt(text);
    void* w = reinterpret_cast<CreateLabelFn>(wb::addr::kCreateLabel)(panel_, &sid.s, &stxt.s, &x, &y, &scale);
    if (w) {
        children_.push_back(w);
        SetText(w, text, color);
    }
    return w;
}

void* ParchmentPanel::AddTextBox(const char* id, const char* initText, float x, float y, float width,
                                 float scale, uint32_t color) {
    if (!panel_ || !wb::addr::kCreateTextBox) return nullptr;
    ScopedRglStr sid(id), stxt(initText);
    uint32_t flags = 0u;
    void* tb = reinterpret_cast<CreateTextBoxFn>(wb::addr::kCreateTextBox)(
        panel_, &sid.s, &stxt.s, &x, &y, &width, &scale, &flags);
    if (tb) {
        children_.push_back(tb);
        SetText(tb, initText, color);
    }
    return tb;
}

void* ParchmentPanel::AddButton(const char* id, const char* caption, float x, float y, float scale,
                                uint32_t color, uint32_t highlight) {
    if (!panel_ || !wb::addr::kCreateMediumButton) return nullptr;
    ScopedRglStr sid(id), stxt(caption);
    void* b = reinterpret_cast<CreateMedBtnFn>(wb::addr::kCreateMediumButton)(panel_, &sid.s, &stxt.s, x, y, scale);
    if (b) {
        children_.push_back(b);
        SetTextFlags(b, 0x11u);
        SetTextSize(b, scale * 0.85f, scale * 0.95f);
        SetHighlightColor(b, highlight);
        SetText(b, caption, color);
    }
    return b;
}

} // namespace ui
} // namespace wbsdk
