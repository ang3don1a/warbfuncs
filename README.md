# Warbfuncs

A C++20 SDK and a set of debugging tools for **Mount & Blade: Warband 1.174** on Windows.

**0.3.0-alpha** · [Download for Windows](https://github.com/ang3don1a/warbfuncs/releases/download/v0.3.0-alpha/warbfuncs-0.3.0-alpha-win32.zip) · [Inspector guide](docs/Inspect.md) · [Plugin API](docs/API.md) · [Contributing](CONTRIBUTING.md)

Warbfuncs grew out of [WarbandCoop](https://forums.taleworlds.com/index.php?threads/wip-warbandcoop-2-player-co-op-campaign.471609/), my seamless two-player co-op campaign mod written in C++. Both players run the single-player game with their own parties. One can join a battle the other is already fighting. I wrote the inspector and tracer to track down what changed between frames.

## Why is my friend fighting a village?

Three different battles, same enemy on the second player's machine. Party 172. I had to dig through `parties.txt` to find out who that was.

```powershell
$mod = 'C:\Games\Warband\Modules\Native'
.\build\warbfuncs-inspect.exe $mod party 172
```

```text
172    p_village_82    Yalibe
```

The guest was picking up an old encounter. Looking up a party is easy. Working out who last changed `$g_encountered_party` is more interesting.

```powershell
.\build\warbfuncs-inspect.exe $mod writes g_encountered_party
```

One of the places you'll find is the trade assessment menu. It temporarily swaps in a town to calculate prices, then puts the old value back. Reading the variable once a frame can miss the entire thing. [Campaign Journal](examples/campaign_journal/plugin_main.cpp) can record those changes while scripts run. Paste a `site=...` key from its log into the inspector to find matching operations.

Double-click `build\warbfuncs-inspect.exe` to browse a module without starting Warband. The [inspector guide](docs/Inspect.md) covers the command line, watch list and limits of the trace. The co-op mod is a separate project.

## Can starting a new game change my right to rule?

In Native there's a `val_add` in `change_player_right_to_rule`. I wanted to know how I'd get there from `game_start`.

```powershell
.\build\warbfuncs-inspect.exe $mod path game_start player_right_to_rule
```

```text
game_start
  -> randomly_start_war_peace_new
    -> diplomacy_start_peace_between_kingdoms
      -> event_kingdom_make_peace_with_kingdom
        -> change_player_right_to_rule   scripts.txt:1126, op 2, val_add
```

Four calls. Whether I actually get any right to rule depends on the conditions along the way. I can watch `player_right_to_rule` in the journal to see what happened in a particular campaign.

## Try Inspect without Warband

The [Harbor example](examples/harbor) has five scripts. Run this from the extracted SDK folder. If you're starting from source, [build the SDK](#build-from-source) or [just the CLI](docs/Inspect.md#build-just-the-cli) first.

```powershell
.\build\warbfuncs-inspect.exe .\examples\harbor path enter_harbor toll_paid
```

Open [scripts.txt](examples/harbor/scripts.txt) next to the output. Line 4 calls `dock_ship`, line 6 calls `pay_toll` and line 8 adds five to `$toll_paid`. In the Windows browser, open `examples\harbor`, select `toll_paid` and pick `enter_harbor` under **Path from**.

## Writing a plugin

Windows x86. Rebuild plugins with headers and the static library from the same release. In 0.3, script lookup by name fails on duplicates. Use the script number to disambiguate. See the [API guide](docs/API.md) and [changelog](CHANGELOG.md).

The [minimal plugin](examples/minimal/plugin_main.cpp) logs the selected module and script count. The [showcase](examples/showcase/plugin_main.cpp) adds a menu panel, reads item data and registers a Module System opcode. [RealTimeCampaign](https://github.com/ang3don1a/warband-realtime-campaign) is a standalone mod built on this SDK. Its [frame callback](https://github.com/ang3don1a/warband-realtime-campaign/blob/main/src/plugin_main.cpp) keeps the campaign moving while you browse menus.

## Try the example

The Warbfuncs zip includes an x86 library, a loader and the example DLL under `build`. From a source checkout, build them first. Set the path to your own copy of the game.

```powershell
$game = 'C:\Games\Warband\mb_warband.exe'
.\build\WarbfuncsLoader.exe --exe $game --dll .\build\WarbfuncsShowcase.dll
```

Pick Native. Open **Warbfuncs** at the main menu, then **Module Info** to see the faction and settlement counts. The plugin appends to `warbfuncs.log` beside the game executable. Check the latest `starting (PID=...)` line to find the current session. If the game folder is read-only, look in `%LOCALAPPDATA%\Warbfuncs` for logs and crash reports. Use a simple log filename to allow this fallback. The loader uses Windows ANSI paths, so use short paths representable in the system code page.

The loader starts a fresh game process and loads one plugin into it. Only use DLLs you trust. Keep a backup of your saves when experimenting. Start the game normally to play without the plugin.

## Build from source

Use PowerShell and [LLVM-MinGW 20261202, MSVCRT](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202) with the i686 target, `llvm-ar` and `i686-w64-mingw32-windres`. The game is 32-bit. The SDK uses the MinGW C++ ABI, so build your DLL with the same toolchain as the library.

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
| [index.h](include/wbsdk/index.h) | Symbol lookup, direct callers and compiled operation locations |
| [events.h](include/wbsdk/events.h) | Campaign, scene and window events with removable subscriptions |
| [trace.h](include/wbsdk/trace.h) | Watch globals and keep a bounded history of VM operations |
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

This alpha targets the two stock Windows executables below. The SDK checks the image layout and code checksum, selects the corresponding address table and verifies 40 signatures by default. An unknown build fails initialization. The version string alone is insufficient.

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

This mode skips the launcher and intro, requests windowed mode and mutes audio for this run. The game stays open. Look for `SDK_SMOKE_PASS` in the current session after the main menu loads. The check creates and closes a panel, checks Native data and D3D9 pointers, and writes then restores reg120 and s60. This checks opcode registration only. Exercise your actual Module System scripts, scenes and saves separately.

### Test scripts and custom conditions

Build with `-Test`. The [staging script](tests/live/stage.ps1) creates a new local game folder, copies Native's text tables and appends thirteen small scripts there. The last two share the name `sdk_same` and write different values to reg120. The live check requires a name lookup to fail and both numbered calls to work. Asset directories are shared through Windows junctions. Keep their contents unchanged. Use a new path on a drive that supports junctions. The staged game uses the same user settings as your installation.

```powershell
$stage = Join-Path $env:TEMP 'WarbandVmTest'
.\tests\live\stage.ps1 -GameDir (Split-Path $game) -Destination $stage
.\build\WarbfuncsLoader.exe --exe "$stage\mb_warband.exe" --dll .\build\tests\VmCheck.dll
```

Wait for the main menu and check the latest session in `vm_check.log` for `VM_CHECK_PASS`. Close the game after the check. The test shuts down the SDK twice, reinitializes it, then calls a two-parameter script by number and by name, checks opcode 5001, and counts calls to 5002 in eight mixed condition chains. It also writes and restores pos127 while checking that s0 stays intact. The same-frame trace test checks three changes to a global across two scripts and freezes a second recording before the final restore. Run the inspector against the staged directory to resolve the [nested write](docs/Inspect.md#reproduce-the-same-frame-case). The offline suite and ZIP checks run on Windows CI without game files.

## License

[MIT](LICENSE). Unofficial project. Game files are not included.
