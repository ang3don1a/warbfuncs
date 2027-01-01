# Warbfuncs changelog

## 0.3.0-alpha

### Follow a write across scripts

- [Inspect](docs/Inspect.md) can now follow direct script calls to a known write. Pick a global and a starting script in the browser, or run `path game_start player_right_to_rule` on Native. Use `paths player_right_to_rule` to list possible starting scripts.
- Try the [Harbor example](examples/harbor) without installing Warband. The offline CLI and index build separately with C++20. The Windows SDK still targets x86.
- Added `ModuleIndex::PathsToWrite`, `Block::script` and `DescribeOpcode`. The inspector and SDK share names for 222 operations and recognize 172 first-operand destinations. CLI site lookup accepts a quoted Campaign Journal line.

### Updating plugins

- Rebuild with the new headers and static library. The public `Block` layout changed.
- `FindScriptById` now returns -1 on duplicate names. `CallScriptById` returns false without running either script. Earlier versions chose the first. Use `CallScript(number)` when you know which definition you want.

### Fixes

- The full index reports the first unexpected row after a mission or presentation trigger block. A low trigger count used to hide operations from search.
- Campaign Journal drops and reports buffered entries on a module switch, waits for the new tables and resolves watched names again.
- Both SDK table readers accept a UTF-8 BOM at the start of a file. The game has its own parser.
- The Windows browser keeps the initial selection and first reference visible on startup. Ctrl+F works after an F5 reload from **Path from**.
- Warband used to save the test plugin's muted audio and windowed mode on exit. The SDK now keeps `forceMute` and `forceWindowed` local to the running game.

## 0.2.0-alpha

- Added [Warbfuncs Inspect](docs/Inspect.md) for Windows. Browse compiled tables offline, find references to globals, list direct callers and look up candidate instructions from a journal entry. The same index is available to C++ plugins.
- Added opt-in VM tracing. Watch up to 16 globals, record changes within a frame and freeze at a chosen value. The journal example logs changes and scene transitions.
- Added campaign, mission and window events with removable subscriptions. Existing frame and menu callbacks remain available.
- Closing a panel after Warband has removed it from the window manager no longer calls its destructor a second time.
- Added tests for sparse IDs, duplicate script names, incomplete tables, nested scripts, ring overflow and inventory across mission transitions.
- Rebuild plugins against this release. The inspector build uses the i686 windres executable included with LLVM-MinGW. The loader still starts one plugin per process.

## 0.1.0-alpha

The API and binary layout are still evolving. Rebuild plugins with the headers and library from the same ZIP. See the [API guide](docs/API.md) for lifetime and error handling rules.

### Changes since the first draft

- Troop faction, inventory and equipment setters now return `bool`. Invalid IDs leave the row untouched. Update any function pointers that used the old `void` signatures.
- The examples keep an inactive DLL loaded if startup and cleanup both fail. Use `KeepLoadedAfterFailure()` on the failed attach path.
- Early module lookups wait for a selection. Switching modules invalidates the cache and missing tables can be retried.
- Closing a panel preserves input in other panels. Rebuild plugins that use `ParchmentPanel` because its layout changed.
- Logs append across launches. Include `{pid}` in the log filename to separate game instances.
- The SDK is now called Warbfuncs. Include `warbfuncs.h` and link `libwarbfuncs.a`. Existing `wbsdk/*.h` includes and `wbsdk::` calls still work. Update build scripts to use `WarbfuncsLoader.exe` and `WarbfuncsShowcase.dll`.
- The default log is `warbfuncs.log`. Build scripts read `WARBFUNCS_TOOLCHAIN` first and still accept `WBSDK_TOOLCHAIN`.
- Frame handlers read the current game and window before each call. Reopening the main menu invalidates the old callback sequence, even if the window address stays the same.
- `MissionSpawnAgentAt` checks the troop before touching the spawn position. Relation reads and writes validate both faction IDs and the size of the relation table.
- `blow_off::kDamageType` now matches `AgentBlow::damageType` at 0x4C. Use `kSoakedDamage` for 0x48 and `kFlags` for the first word. The old `kTime` name is deprecated.
- `Shutdown()`, `Memory::RemoveDetour`, `MultiInstance::Uninstall` and `vm::UninstallOpcodeHook` now return a boolean. If shutdown fails, keep the DLL loaded and retry outside callbacks. A failed restore blocks reinitialization until cleanup succeeds.
- Script calls pass the parameter count by address. Custom opcodes respect negation and mixed `this_or_next` chains. Position registers start at the matrix base, with translation at indices 12 to 14.
- Positional sound keeps its flags and XYZ coordinates. Both sound helpers return the game's last sound handle.
- Added fallback logging, a minimal plugin, Windows CI, offline regression tests and nine live Module System test scripts.

### Scope

One plugin per game process. Stock single-player Warband 1.174 for Windows, with separate Steam and GOG build checks. The live tests cover startup, shutdown, menus and VM calls. They do not cover every campaign or mission operation.
