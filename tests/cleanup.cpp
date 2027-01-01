// fail one restore at a time without touching game memory
#include "../src/multi_instance.cpp"
#include "../src/vm.cpp"

#include <cassert>
#include <cstdio>

namespace {
uintptr_t blocked;
int restored[4]{};
wbsdk::TrampolineHook* stuck = nullptr;
}

namespace wbsdk {
bool Memory::PatchBytes(uintptr_t site, const std::vector<uint8_t>&, const std::vector<uint8_t>&) {
    assert(site > 0 && site < 4);
    if (site == blocked) return false;
    ++restored[site];
    return true;
}

bool Memory::InstallDetour(uintptr_t, void*, size_t, const std::vector<uint8_t>&, TrampolineHook&) {
    return false;
}
bool Memory::RemoveDetour(TrampolineHook& h) {
    if (&h == stuck) return false;
    h = {};
    return true;
}

void __cdecl ReadOptions() {}
void __attribute__((thiscall)) WriteOptions(void* cfg, void* file) {
    std::memcpy(file, cfg, 0x15c);
}

void CheckOptions(bool mute, bool windowed) {
    using namespace wb::addr::config_off;
    alignas(int) uint8_t live[0x15c]{}, saved[0x15c]{}, other[0x15c]{};
    const auto original = wb::addr::kConfigManager;
    wb::addr::kConfigManager = reinterpret_cast<uintptr_t>(live);
    g_opts = {};
    g_opts.forceMute = mute;
    g_opts.forceWindowed = windowed;
    g_loadConfigHook.trampoline = reinterpret_cast<void*>(&ReadOptions);
    g_writeConfigHook.trampoline = reinterpret_cast<void*>(&WriteOptions);
    wb::Field<int>(live, kDisableMusic) = 1;
    HookedWriteRglConfig(live, saved);
    assert(!std::memcmp(live, saved, sizeof(live)));

    HookedLoadRglConfig();
    HookedLoadRglConfig(); // launcher, then game
    assert(wb::Field<int>(live, kStartWindowed) == windowed);
    assert(wb::Field<int>(live, kDisableMusic) == 1);
    assert(wb::Field<int>(live, kDisableSound) == mute);
    wb::Field<int>(live, kDisplayWidth) = 1280;
    wb::Field<int>(live, 0x158) = 27;
    if (!mute) wb::Field<int>(live, kDisableMusic) = 0;
    if (!windowed) wb::Field<int>(live, kStartWindowed) = 1;
    HookedWriteRglConfig(other, saved);
    assert(!std::memcmp(other, saved, sizeof(other)));
    HookedWriteRglConfig(live, saved);
    assert(wb::Field<int>(saved, kDisableSound) == 0);
    assert(wb::Field<int>(saved, kDisableMusic) == mute);
    assert(wb::Field<int>(saved, kStartWindowed) == !windowed);
    assert(wb::Field<int>(saved, kDisplayWidth) == 1280 && wb::Field<int>(saved, 0x158) == 27);
    assert(wb::Field<int>(live, kDisableSound) == mute && wb::Field<int>(live, kStartWindowed) == 1);

    stuck = &g_loadConfigHook;
    assert(!MultiInstance::Uninstall() && g_writeConfigHook.trampoline);
    stuck = &g_writeConfigHook;
    assert(!MultiInstance::Uninstall() && !std::memcmp(live, saved, sizeof(live)));
    stuck = nullptr;
    assert(MultiInstance::Uninstall());
    wb::addr::kConfigManager = original;
}

void CheckChanges() {
    g_installed = true;
    g_changes = {{1, {1}, {2}}, {2, {1}, {2}}};
    blocked = 1;
    assert(!MultiInstance::Uninstall());
    assert(g_installed && g_changes.size() == 1 && g_changes.front().address == 1);
    assert(!MultiInstance::Uninstall() && restored[2] == 1);
    blocked = 0;
    assert(MultiInstance::Uninstall() && MultiInstance::Uninstall());
    assert(!g_installed && g_changes.empty());
    assert(restored[1] == 1 && restored[2] == 1);
}

void CheckOpcode() {
    wb::addr::kOperationExecuteCall = 3;
    vm::g_opHookInstalled = true;
    vm::g_installedCall = {1,2,3,4,5};
    assert(vm::RegisterOpcode(5001, [](const auto&) { return true; }));
    blocked = 3;
    assert(!vm::UninstallOpcodeHook());
    assert(vm::g_opHookInstalled && vm::g_customOps.count(5001) && vm::g_installedCall.size() == 5);
    blocked = 0;
    assert(vm::UninstallOpcodeHook() && vm::UninstallOpcodeHook());
    assert(!vm::g_opHookInstalled && vm::g_customOps.empty() && restored[3] == 1);
}
} // namespace wbsdk

int main() {
    wbsdk::CheckOptions(true, true);
    wbsdk::CheckOptions(true, false);
    wbsdk::CheckOptions(false, true);
    std::puts("session overrides, config reload and save passed");
    wbsdk::CheckChanges();
    wbsdk::CheckOpcode();
    std::puts("partial cleanup, retry and duplicate shutdown checks passed");
}
