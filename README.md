# Warband SDK

A C++20 toolkit for writing single-player plugins for Mount & Blade: Warband 1.174 on Windows. It grew out of [WarbandCoop](https://forums.taleworlds.com/index.php?threads/wip-warbandcoop-2-player-co-op-campaign.471609/).

Start with the [SDK Info example](examples/showcase/plugin_main.cpp). It adds a button to the main menu, reads items and scripts, and registers a Module System opcode. [RealTimeCampaign](https://github.com/ang3don1a/warband-realtime-campaign) is a separate plugin that uses the SDK to keep the campaign clock running.

## Try the example

The SDK zip includes an x86 library, a loader and the example DLL under `build`. From a source checkout, build them first. Set the path to your own copy of the game.

```powershell
$game = 'C:\Games\Warband\mb_warband.exe'
.\build\WarbandSdkLoader.exe --exe $game --dll .\build\WarbandSdkShowcase.dll
```

Pick Native. Open **SDK Info** at the main menu, then **Module Info** to see the faction and settlement counts. The plugin writes `warband_sdk.log` beside the game executable. That folder needs to be writable. If the loader fails, check this log first.

The loader starts a fresh game process and loads one plugin into it. Only use DLLs you trust. Keep a backup of your saves when experimenting. Start the game normally to play without the plugin.

## Build from source

Use PowerShell and LLVM-MinGW with the i686 target and `llvm-ar`. The game is 32-bit. The SDK uses the MinGW C++ ABI, so build your DLL with the same toolchain as the library.

```powershell
$env:WBSDK_TOOLCHAIN = 'C:\tools\llvm-mingw\bin'
.\build.ps1 -Test
```

You can also pass `-ToolchainBin` or put the tools on PATH. Add `-NativeDir 'C:\Games\Warband\Modules\Native'` to check your installed tables. The offline tests cover partially failed startup, retries, callback registration, unsupported hosts and module parsing.

To build a plugin from your own `plugin.cpp` in the SDK root, use the example's entry point and replace its callbacks.

```powershell
& "$env:WBSDK_TOOLCHAIN\i686-w64-mingw32-clang++.exe" -std=c++20 -O2 -shared -static -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Iinclude plugin.cpp build\libwbsdk.a -ldbghelp -luser32 -o build\MyPlugin.dll
.\build\WarbandSdkLoader.exe --exe $game --dll .\build\MyPlugin.dll
```

## What the SDK exposes

| Header | Use |
| --- | --- |
| [sdk.h](include/wbsdk/sdk.h) | Startup, shutdown, frame and main menu callbacks |
| [types.h](include/wbsdk/types.h) | Campaign, party, window, mission and agent access |
| [module_data.h](include/wbsdk/module_data.h) | Read factions, troops, mission templates and parties, including offline with `ReadDirectory` |
| [items.h](include/wbsdk/items.h) | Look up live item data by ID or index |
| [vm.h](include/wbsdk/vm.h) | Registers, scripts, custom opcodes and their operands |
| [ui.h](include/wbsdk/ui.h) | Menu buttons, labels, text boxes and parchment panels |
| [render.h](include/wbsdk/render.h) | D3D9 device, backbuffer, screenshot and terrain helpers |
| [sound.h](include/wbsdk/sound.h) | `PlayGlobal` and `PlayAtPosition` |
| [addresses.h](include/wbsdk/addresses.h) | Build-specific addresses and field offsets |

Check `wbsdk::Init()` before calling game functions. Register callbacks on the game thread or at startup. A handler registered during a callback starts on the next dispatch. Call `Shutdown()` outside callbacks. Discard borrowed pointers when the game reloads, a scene ends or the menu gets rebuilt.

The example reserves opcode 5001 for `(5001, destination, a, b)`. Check the return value of `RegisterOpcode` and pick an unused ID for your module. Script calls accept at most 16 arguments. Missing IDs in parsed tables are -1. Settlement detection uses the `p_town_`, `p_castle_` and `p_village_` prefixes. Custom modules may use other names.

## Compatibility and checks

This alpha targets the two stock Windows executables below. The SDK checks the image layout and code checksum, selects the corresponding address table and verifies 39 signatures by default. An unknown build fails initialization. The version string alone is insufficient.

| Game | SHA-256 of the tested mb_warband.exe |
| --- | --- |
| GOG 1.174 | `16a266d718b7af74ce90e87ee3a97b48689f07f60be7677c6451657a9ba9e71e` |
| Steam 1.174 | `ff4a28c51bed49fe4bbb4bb96389f7611894f6d031bf68fff661efdc946dae13` |

For a live check, select Native once and close the game. With Steam, leave the client running. Use DirectX 9.

```powershell
$env:WARBAND_SDK_AUTOPLAY = '1'
try {
    .\build\WarbandSdkLoader.exe --exe $game --dll .\build\WarbandSdkShowcase.dll
} finally {
    Remove-Item Env:\WARBAND_SDK_AUTOPLAY
}
```

This mode skips the launcher and intro, requests windowed mode and mutes audio. The game stays open. Look for `SDK_SMOKE_PASS` in the log after the main menu loads. The check creates and closes a panel, checks Native data and D3D9 pointers, and writes then restores reg120 and s60. Both listed builds passed. This checks opcode registration only. Exercise your actual Module System scripts, scenes and saves separately.

## License

[MIT](LICENSE). Unofficial project. Game files are not included.
