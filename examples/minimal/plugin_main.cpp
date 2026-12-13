#include <warbfuncs.h>
#include <windows.h>

namespace {

void OnMenu(void*) {
    LOG_INFO("hello", "%s has %d scripts", wb::GetCurModuleName(), warbfuncs::vm::GetScriptCount());
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        warbfuncs::InitOptions options;
        options.logFileName = "hello.log";
        options.installFrameHook = false;
        if (!warbfuncs::Init(options)) return warbfuncs::KeepLoadedAfterFailure();
        warbfuncs::OnMainMenuOpen(OnMenu);
    } else if (reason == DLL_PROCESS_DETACH) {
        warbfuncs::Shutdown();
    }
    return TRUE;
}
