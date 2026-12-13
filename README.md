# Warbfuncs

**Warbfuncs** is a C++20 SDK for single-player plugins for **Mount & Blade: Warband 1.174** on Windows. Call Module System scripts from C++, register custom operations, or add a panel to the game menu. The SDK grew out of [WarbandCoop](https://forums.taleworlds.com/index.php?threads/wip-warbandcoop-2-player-co-op-campaign.471609/).

**Alpha API.** Rebuild plugins with the headers and library from the same release. Signatures and layouts may change. Read the [API guide](docs/API.md) and [changelog](CHANGELOG.md) before updating.

Start with the [minimal plugin](examples/minimal/plugin_main.cpp). It logs the selected module and script count when the main menu opens. The [showcase plugin](examples/showcase/plugin_main.cpp) adds a menu panel, reads item data and registers a Module System opcode. For a working mod, see [RealTimeCampaign](https://github.com/ang3don1a/warband-realtime-campaign). Its [frame callback](https://github.com/ang3don1a/warband-realtime-campaign/blob/main/src/plugin_main.cpp) keeps the campaign moving while you browse menus. The [player download](https://github.com/ang3don1a/warband-realtime-campaign/releases/tag/v0.1.0-alpha) includes its own loader and plugin.

## Try the example

The Warbfuncs zip includes an x86 library, a loader and the example DLL under `build`. From a source checkout, build them first. Set the path to your own copy of the game.

```powershell
$game = 'C:\Games\Warband\mb_warband.exe'
.\build\WarbfuncsLoader.exe --exe $game --dll .\build\WarbfuncsShowcase.dll
```

Pick Native. Open **Warbfuncs** at the main menu, then **Module Info** to see the faction and settlement counts. The plugin appends to `warbfuncs.log` beside the game executable. Check the latest `starting (PID=...)` line to find the current session. If the game folder is read-only, look in `%LOCALAPPDATA%\Warbfuncs` for logs and crash reports. Use a simple log filename to allow this fallback. The loader uses Windows ANSI paths, so use short paths representable in the system code page.

The loader starts a fresh game process and loads one plugin into it. Only use DLLs you trust. Keep a backup of your saves when experimenting. Start the game normally to play without the plugin.

## Build from source

Use PowerShell and [LLVM-MinGW 20261202, MSVCRT](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202) with the i686 target and `llvm-ar`. The game is 32-bit. The SDK uses the MinGW C++ ABI, so build your DLL with the same toolchain as the library.

```powershell
$env:WARBFUNCS_TOOLCHAIN = 'C:\tools\llvm-mingw\bin'
.\build.ps1 -Test
```

You can also pass `-ToolchainBin` or put the tools on PATH. Add `-NativeDir 'C:\Games\Warband\Modules\Native'` to check your installed tables. Offline tests cover startup and shutdown failures, retries, callback lifetime, VM arguments, sound data, module selection, object ID bounds, panel focus and log retention.

Use `#include <warbfuncs.h>` in your plugin and call `warbfuncs::Init()` at startup. Build the minimal example from the SDK root. Substitute your own source file when ready.

```powershell
& "$env:WARBFUNCS_TOOLCHAIN\i686-w64-mingw32-clang++.exe" -std=c++20 -O2 -shared -static -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Iinclude .\examples\minimal\plugin_main.cpp build\libwarbfuncs.a -ldbghelp -luser32 -o build\MyPlugin.dll
.\build\WarbfuncsLoader.exe --exe $game --dll .\build\MyPlugin.dll
```

## What Warbfuncs exposes

| Header | Use |
| --- | --- |
| [warbfuncs.h](include/warbfuncs.h) | Startup, shutdown, frame and main menu callbacks |
| [types.h](include/wbsdk/types.h) | Campaign, party, window, mission and agent access |
| [module_data.h](include/wbsdk/module_data.h) | Read factions, troops, mission templates and parties, including offline with `ReadDirectory` |
| [items.h](include/wbsdk/items.h) | Look up live item data by ID or index |
| [vm.h](include/wbsdk/vm.h) | Registers, scripts, custom opcodes and their operands |
| [ui.h](include/wbsdk/ui.h) | Menu buttons, labels, text boxes and parchment panels |
| [render.h](include/wbsdk/render.h) | D3D9 device, backbuffer, screenshot and terrain helpers |
| [sound.h](include/wbsdk/sound.h) | `PlayGlobal` and `PlayAtPosition` |
| [addresses.h](include/wbsdk/addresses.h) | Build-specific addresses and field offsets |

## Lifetimes

| Stage | What is safe to use |
| --- | --- |
| Before startup | `wb::ModuleData::ReadDirectory` parses a module offline. Live addresses need a successful `warbfuncs::Init()`. |
| Plugin startup | Register callbacks and opcodes. The module tables may still be empty. |
| Main menu | Look up items and scripts after the module loads. Recreate widgets in `OnMainMenuOpen`. Drop old references with `DetachAfterClear` if the game removed their containers. |
| Frame callback | The game pointer can be null. Check the active window and reacquire the current game after loading. Opening a window or running a script can invalidate UI pointers immediately. |
| Mission | Resolve agents again after a spawn or removal. Drop scene and agent pointers when a mission ends. |
| Shutdown | Stop callbacks before unloading the plugin. Game objects and D3D9 pointers belong to the engine. |

Use game functions on the game thread. Run scripts only when their required objects exist. Register callbacks on the game thread or at startup. A handler registered during a callback starts on the next dispatch. Call `Shutdown()` outside callbacks and check the return value. On failure, keep the DLL loaded and retry before unloading.

The example reserves opcode 5001 for `(5001, destination, a, b)`. Check the return value of `RegisterOpcode` and pick an unused ID for your module. Script calls accept at most 16 arguments. Custom conditions share `this_or_next` with built-in conditions. Return the plain condition result and let the dispatcher apply negation.

`GetPosReg(i)` returns a borrowed 16-float matrix. Translation is at **12, 13, 14**. Earlier alpha drafts returned the translation address instead of the start of the matrix. Rebuild existing plugins and check their indices. Sound calls need a live game and return the last sound handle, or -1 if unavailable. Muted playback is covered by tests. Audible playback still needs an in-game check.

Missing IDs in parsed tables are -1. Settlement detection uses the `p_town_`, `p_castle_` and `p_village_` prefixes. Custom modules may use other names.

## Compatibility and checks

This alpha targets the two stock Windows executables below. The SDK checks the image layout and code checksum, selects the corresponding address table and verifies 39 signatures by default. An unknown build fails initialization. The version string alone is insufficient.

| Game | SHA-256 of the tested mb_warband.exe |
| --- | --- |
| GOG 1.174 | `16a266d718b7af74ce90e87ee3a97b48689f07f60be7677c6451657a9ba9e71e` |
| Steam 1.174 | `ff4a28c51bed49fe4bbb4bb96389f7611894f6d031bf68fff661efdc946dae13` |

For a live check, select Native once and close the game. With Steam, leave the client running. Use DirectX 9.

```powershell
$env:WARBFUNCS_AUTOPLAY = '1'
try {
    .\build\WarbfuncsLoader.exe --exe $game --dll .\build\WarbfuncsShowcase.dll
} finally {
    Remove-Item Env:\WARBFUNCS_AUTOPLAY
}
```

This mode skips the launcher and intro, requests windowed mode and mutes audio. The game stays open. Look for `SDK_SMOKE_PASS` in the current session after the main menu loads. The check creates and closes a panel, checks Native data and D3D9 pointers, and writes then restores reg120 and s60. Both listed builds passed. This checks opcode registration only. Exercise your actual Module System scripts, scenes and saves separately.

### Test scripts and custom conditions

Build with `-Test`. The [staging script](tests/live/stage.ps1) creates a new local game folder, copies Native's text tables and appends nine small scripts there. Asset directories are shared through Windows junctions. Keep their contents unchanged. Use a new path on a drive that supports junctions. The staged game uses the same user settings as your installation.

```powershell
$stage = Join-Path $env:TEMP 'WarbandVmTest'
.\tests\live\stage.ps1 -GameDir (Split-Path $game) -Destination $stage
.\build\WarbfuncsLoader.exe --exe "$stage\mb_warband.exe" --dll .\build\tests\VmCheck.dll
```

Wait for the main menu and check the latest session in `vm_check.log` for `VM_CHECK_PASS`. Close the game after the check. The test shuts down the SDK twice, reinitializes it, then calls a two-parameter script by number and by name, checks opcode 5001, and counts calls to 5002 in eight mixed condition chains. It also writes and restores pos127 while checking that s0 stays intact. Both listed builds passed. The offline suite and ZIP link check run on Windows CI without game files.

## License

[MIT](LICENSE). Unofficial project. Game files are not included.
