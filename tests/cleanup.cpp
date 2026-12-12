// fail one restore at a time without touching game memory
#include "../src/multi_instance.cpp"
#include "../src/vm.cpp"

#include <cassert>
#include <cstdio>

namespace {
uintptr_t blocked;
int restored[4]{};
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
bool Memory::RemoveDetour(TrampolineHook&) { return true; }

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
    wbsdk::CheckChanges();
    wbsdk::CheckOpcode();
    std::puts("partial cleanup, retry and duplicate shutdown checks passed");
}
