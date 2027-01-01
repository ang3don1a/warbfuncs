#include <warbfuncs.h>

#include <cassert>
#include <cstdio>

namespace {
void* widgets[5]{};
int next, destroyed;
void* __attribute__((thiscall)) DestroyPanel(void*, uint32_t flags) {
    assert(flags == 1);
    ++destroyed;
    return nullptr;
}
void __attribute__((thiscall)) Construct(wb::RglString*, const char*) {}
void __attribute__((thiscall)) Destroy(wb::RglString*) {}
void* __cdecl Container(const wb::RglString*, uint8_t) { return &widgets[next++]; }
void* __cdecl TextBox(void*, const wb::RglString*, const wb::RglString*, const float*,
                      const float*, const float*, const float*, const uint32_t*) {
    return &widgets[3];
}
struct Manager {
    void* reserved;
    void** first;
    void** last;
    void** end;
    void* active;
};
static_assert(offsetof(Manager, active) == 0x10);
} // namespace

int main() {
    using namespace wb::addr;
    kRglStringCtorCstr = reinterpret_cast<uintptr_t>(&Construct);
    kRglStringDtor = reinterpret_cast<uintptr_t>(&Destroy);
    kCreateContainerWidget = reinterpret_cast<uintptr_t>(&Container);
    kCreateTextBox = reinterpret_cast<uintptr_t>(&TextBox);
    kWidgetSetPos = 0;
    uint8_t typing = 1;
    kWindowManagerTyping = reinterpret_cast<uintptr_t>(&typing);
    void* list[]{&widgets[0], &widgets[1]};
    Manager wm{nullptr, list, list + 2, list + 2, list[1]};
    kWindowManager = reinterpret_cast<uintptr_t>(&wm);
    warbfuncs::ui::ParchmentPanel a, b;
    assert(a.Open("a", 0, 0, 1, 1, nullptr));
    assert(b.Open("b", 0, 0, 1, 1, nullptr));
    void* vtable[]{reinterpret_cast<void*>(&DestroyPanel)};
    widgets[0] = vtable;
    a.Close();
    assert(destroyed == 1);
    assert(wm.last == list + 1 && list[0] == b.Raw());
    assert(typing && wm.active == b.Raw());
    wm.active = b.AddTextBox("box", "", 0, 0, 1);
    assert(wm.active == &widgets[3]);
    b.Close();
    assert(wm.last == list && !typing && !wm.active);
    b.Close();
    assert(a.Open("again", 0, 0, 1, 1, nullptr));
    typing = 1;
    *wm.last++ = a.Raw();
    wm.active = a.Raw();
    a.Close();
    assert(!typing && !wm.active);
    assert(b.Open("detached", 0, 0, 1, 1, nullptr));
    typing = 1;
    wm.active = b.Raw();
    void* removed = wm.active;
    b.DetachAfterClear();
    b.Close();
    assert(typing && wm.active == removed);
    assert(a.Open("cleared", 0, 0, 1, 1, nullptr));
    widgets[4] = vtable;
    a.Close();
    assert(destroyed == 1 && typing && wm.active == removed && !a.Raw());
    std::puts("panel focus, detach and close after screen clear passed");
}
