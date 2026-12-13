# Warbfuncs API

This is the 0.1.0 alpha API for Windows x86. Rebuild your plugin with the headers and static library from the same archive. Signatures, layouts and return types can change between alpha builds.

[Minimal plugin](../examples/minimal/plugin_main.cpp) · [Showcase](../examples/showcase/plugin_main.cpp) · [Live VM checks](../tests/live/plugin.cpp) · [Changes](../CHANGELOG.md)

## Plugin lifetime

Include `warbfuncs.h`. The [entry points](../include/wbsdk/sdk.h) live in `warbfuncs`. Live game objects and accessors live in `wb`. Use the game thread for game calls and callback registration. The SDK does not synchronize access to engine data across threads.

| Call | When to use it | Result |
| --- | --- | --- |
| `Init(options)` | Once at plugin startup, before any engine access | True after the build check and requested hooks succeed. Repeated calls reuse the active configuration. |
| `OnMainMenuOpen(fn)` | Register after initialization | Runs after the game builds the menu. Create widgets here. |
| `OnMainMenuTick(fn)` | Register after initialization | Runs after the game's menu handler while that menu is still current. The second argument is frame time in seconds. |
| `OnFrameTick(fn)` | Register after initialization | Runs after the game frame. Each handler gets the current game pointer, top window number and that frame's delta time. |
| `KeepLoadedAfterFailure()` | Only on failed startup in `DLL_PROCESS_ATTACH` | Return this value directly from the entry point. It retries cleanup and keeps the DLL loaded only if cleanup is still incomplete. |
| `Shutdown()` | Outside callbacks, with no other game calls in flight | True once cleanup completes, including repeated shutdown. False means keep the DLL loaded. |

A callback added while dispatching a list starts on its next dispatch. A nested menu open starts a fresh dispatch. Reopening the same window also invalidates the previous menu callbacks. The frame callbacks still run during loading. A null game and a top window of -1 are possible.

If you call `Shutdown()` from an SDK callback it returns false without starting cleanup. Retry after the callback returns. A restoration failure also returns false. In that case the SDK suspends callbacks, keeps the state needed for cleanup and rejects `Init()` until `Shutdown()` succeeds. Check the log before retrying. The same rule applies if rollback failed during startup.

If startup fails, skip callback registration. A clean rollback lets the entry point return false. If cleanup fails again, the examples return true to keep the DLL mapped. The SDK suspends callbacks and logs the failure. Loading the DLL alone does not confirm that the plugin started.

The supplied loader keeps the DLL for the lifetime of the game. A host managing unload must check `Shutdown()` **before** releasing the DLL. Windows cannot cancel an unload from `DLL_PROCESS_DETACH`. The examples use detach for process exit. Hot reload is outside this alpha's supported workflow.

### Startup options

`installFrameHook`, `installMainMenuHook`, `installCrashHandler` and `resolveAob` default to true. Disable hooks you do not use. Turning off signature checks still requires a recognized executable. All `multi` options default to false. The automated tests use launcher skipping, windowed mode and muted sound for a fresh process.

Use a plain filename for `logFileName`. Look beside the executable first, then in `%LOCALAPPDATA%\Warbfuncs`. `Logger::GetBaseDir()` reports the chosen directory after initialization. Crash reports use that same directory. Logs append across restarts. Each startup writes its process ID. Use `options.logFileName = "plugin-{pid}.log";` for separate files per process.

## Working with live objects

A pointer from the game is borrowed. Copy text or values you want to keep. Never delete an engine object. Reacquire objects after opening a window, running scripts, loading a save, changing scenes or changing a container. Numeric IDs can be reused between games and after removal.

```cpp
warbfuncs::OnFrameTick([](wb::Game* game, int top, float) {
    if (!game || top != static_cast<int>(wb::GameWindowType::Map)) return;
    auto* party = wb::FindActiveParty(game, 0);
    if (!party) return;
    // use the party here, before a script can change the map
});
```

### Campaign and windows

See [types.h](../include/wbsdk/types.h) for signatures and [addresses.h](../include/wbsdk/addresses.h) for the 1.174 layouts.

| Call | Preconditions and result |
| --- | --- |
| `GetCurGame()`, `GetCurMission()` | Can return null. A live game pointer alone does not imply an active campaign or mission. |
| `GetTopWindowType()` | Returns the current window number, or -1 for an empty or invalid stack. |
| `IsWindowOpen(type)` | Checks the whole stack. A scene can remain active behind Notes. |
| `OpenGameWindow(id)`, `CloseGameWindow()` | Opening a window may replace the current one. Closing the last window is ignored. Some windows require their own setup before opening. |
| `FindActiveParty(game, id)` | Returns null for a missing party. Party IDs have gaps. Use this before working with an arbitrary ID. |
| `TroopSetFaction(game, troop, faction)` | Returns false without writing if either ID or table is missing. |
| `TroopSetInventoryItem`, `TroopSetEquippedItem` | Return false on invalid troop, slot or item. Inventory slots are 0–95 and equipment slots are 0–9. Item -1 clears the slot and flags even when the item table is empty. |
| `GetTroop(game, id)`, `GetFaction(game, id)` | Return a borrowed row or null for an invalid ID or missing table. |
| `FactionGetRelation(game, a, b)` | Returns a float. Invalid IDs give zero, which is also a valid neutral relation. |
| `FactionSetRelation(game, a, b, value)` | Updates both directions only when both IDs exist and fit the 128 columns. Invalid input leaves both rows untouched. |
| `SlotMgrGet(manager, slot)` | Missing slots read as zero. A write may grow the backing storage. |
| `LoadSavePath(path, slotHint)` | True means the load was requested. Wait until loading ends and reacquire the game pointer. |

### Missions and agents

Use a current mission and its matching game. `MissionGetAgent(mission, id)` rejects absent and invalid entries. An existing agent may still lack a live scene entity. Check `AgentIsAliveAndHasEntity` before operations that depend on it. Refresh the agent pointer after spawning, removal and scene changes.

`MissionSpawnAgentAt` returns the engine's agent number on success. Missing game, mission, troop table or troop ID yields -1 before the spawn position changes. Supply a team and party appropriate for the mission. The default party ID 0 refers to the player in Native.

`AgentBlow` has a 0x84-byte layout. Use the named fields. `soakedDamage` is at 0x48 and `damageType` is at 0x4C. Use `blow_off::kFlags` for the first word. The old `kTime` name is deprecated.

## Module System

[VM header](../include/wbsdk/vm.h) · [Test scripts](../tests/live/scripts.txt)

Register opcodes at startup. Wait for the module to load before looking up scripts. Scripts that depend on a party, campaign or scene need those objects to exist when called.

```cpp
bool registered = warbfuncs::vm::RegisterOpcode(5002, [](const warbfuncs::vm::OpcodeContext& ctx) {
    return ctx.NumArgs() == 1 && ctx.ReadArg(0) != 0;
});
```

- `RegisterOpcode` returns false for an empty handler, duplicate registration, ID outside the low 28 bits or installation failure. Check the result. Pick an ID unused by the module and engine.
- `ReadArg(i)` resolves an operand. Indexing starts at zero. Check `NumArgs()` first because invalid indices also read as zero. `SetReturn(value)` writes to operand zero for operations with a destination.
- Return the plain truth value. The dispatcher applies negation and shares the `this_or_next` state with native conditions. A skipped condition never calls the handler.
- `FindScriptById(name)` returns -1 if missing. `CallScript(number, args)` and `CallScriptById(name, args)` accept up to 16 integer parameters. False can mean a missing script, an invalid call or a failed condition. Read any script output from the registers it documents.
- The 128 integer, string and position registers are shared with Module System code. Save and restore temporary values. `GetStringReg` returns a copy. `GetPosReg` returns a borrowed 16-float matrix, or null for a bad index. Translation uses elements 12 to 14.

## Module tables, items and UI

- [ModuleData](../include/wbsdk/module_data.h) can parse a directory offline with `ReadDirectory(path)`. Check `loaded` before using the result. Missing named IDs are -1. `Get()` returns an unloaded result until a module is selected. It refreshes when the name changes and retries missing tables on the next lookup after one second. `Reload()` forces an immediate read. Copy values before switching modules, reloading or resetting. `wb::GetSelectedModuleName()` returns an empty string before selection. The older `wb::GetCurModuleName()` still falls back to Native.
- [Items](../include/wbsdk/items.h) are available once the module is loaded. `FindById` returns -1 on a miss. Test the view returned by `Get` or `GetById` before reading fields. Its references point into the live table.
- [UI](../include/wbsdk/ui.h) buttons and labels belong to a container. Use `ParchmentPanel::Close()` while your panel is still live. Closing a panel releases input only if the manager points at that panel or one of its widgets. If Warband has already cleared the containers, call `DetachAfterClear()` and discard all child pointers. Rebuild them on the next menu open.
- [Rendering](../include/wbsdk/render.h) exposes borrowed D3D9 pointers. Check for null, especially during startup and a device reset. Terrain queries need an active mission.
- [Sound](../include/wbsdk/sound.h) calls need a live game. Use a module sound number. The helpers return the last sound handle or -1 when unavailable. Muted playback and the parameter layout are covered by tests. Audible playback still needs manual verification.
