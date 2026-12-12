#include "wbsdk/sdk.h"
#include <windows.h>

namespace {

void OnMenu(void*) {
    LOG_INFO("hello", "%s has %d scripts", wb::GetCurModuleName(), wbsdk::vm::GetScriptCount());
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        wbsdk::InitOptions options;
        options.logFileName = "hello.log";
        options.installFrameHook = false;
        if (!wbsdk::Init(options)) return FALSE;
        wbsdk::OnMainMenuOpen(OnMenu);
    } else if (reason == DLL_PROCESS_DETACH) {
        wbsdk::Shutdown();
    }
    return TRUE;
}
