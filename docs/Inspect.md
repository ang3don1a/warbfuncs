# Inspecting a module

Run `build\warbfuncs-inspect.exe` and select the directory that contains `module.ini`. You can also drop the directory on the executable. Inspect reads the compiled text files on disk. It works without a game process, Python sources or a compiler.

Use **Ctrl+F** to find a name or number. Globals show references. **Known writes** keeps only instructions where the variable is a recognized destination. Scripts show direct `call_script` sites. The remaining tables show definitions. Use **Ctrl+C** on a result to copy the symbol and location, or **F5** after rebuilding your module.

## Try a path without Warband

Use the [Harbor tables](../examples/harbor) from the SDK. I kept only the fields Inspect needs. These tables are a parser example and cannot be launched as a Warband module.

```powershell
$inspect = '.\build\warbfuncs-inspect.exe'
$port = '.\examples\harbor'
& $inspect $port paths toll_paid
& $inspect $port path enter_harbor toll_paid
& $inspect $port site 7414bf3ecd724719
```

`paths` lists each possible starting script once. The first column is the minimum number of direct calls to a known write, followed by script number and name.

```text
2    0    enter_harbor
1    1    dock_ship
0    2    pay_toll
```

`path` takes the starting script first and the global second. Either can be a number. It prints one shortest path in call order, ending with the write. Each row contains the standard location fields, then `call` or `write`, the target number and the target name. Use the number when two scripts share a name.

In the desktop browser, select a global, then pick a script under **Path from**. **Ctrl+C** on the results copies the entire path. Pick **Show references** to return to the list of uses. **Known writes** applies to that list.

Try `path look_around toll_paid`. It returns 1 because the script only reads the variable. `inspect_cargo` calls a script through a local variable, so Inspect cannot follow it either. Only direct script calls form edges. A menu can write a global even if `paths` returns no scripts. Use `writes` for all recognized destinations, including menus and triggers.

## Build just the CLI

From a source checkout, a C++20 compiler is enough for offline queries. On Linux you can compile the two source files together.

```sh
g++ -std=c++20 -O2 -Iinclude src/index.cpp inspect/main.cpp -o warbfuncs-inspect
./warbfuncs-inspect examples/harbor path enter_harbor toll_paid
```

For a console-only build on Windows add `-DWARBFUNCS_CLI_ONLY`. The [Windows build](../README.md#build-from-source) includes the desktop browser and uses wide paths. Game plugins still require the Windows x86 SDK.

## Command line

```powershell
$inspect = '.\build\warbfuncs-inspect.exe'
$mod = 'C:\Games\Warband\Modules\Native'
& $inspect $mod --check
& $inspect $mod party 172
& $inspect $mod global '$g_encountered_party'
& $inspect $mod troop trp_player
& $inspect $mod mission mst_lead_charge
& $inspect $mod uses current_town
& $inspect $mod writes g_player_is_captive
& $inspect $mod callers game_get_item_sell_price_factor
& $inspect $mod paths player_right_to_rule
& $inspect $mod path game_start player_right_to_rule
& $inspect $mod site 4514bf3ecd0863a8
```

Lookup accepts `global`, `script`, `party`, `troop`, `faction`, `mission`, `menu` and `presentation`. Give a number or the exact ID in the table. If a script name occurs twice, the CLI lists both numbers and their lines in `scripts.txt`. Run `callers` with the number you need. Quote names containing spaces. Party numbers come from the record itself. Parties created during play won't have records in `parties.txt`. Quote a leading dollar sign in PowerShell with single quotes.

Output uses tab-separated fields. Lookups print number, ID and source name where one exists. Reference rows give file and line, block, operation position, operation, site key and use. Line and operation numbers start at one. IDs and trigger indices start at zero. Exit code 0 means the query ran, including an existing symbol with no references. 1 means a missing or ambiguous symbol, or a site with no matches. 2 means invalid arguments or a parse failure.

Direct calls include tagged script IDs and plain numeric targets. A call through a register or local variable has no static target. A `path` query with no known route returns 1. An empty `paths` list for a known global returns 0. The CLI also accepts a quoted journal line containing `site=...` as the argument to `site`.

The full index reads operations in scripts, menus, conversations, both trigger tables, mission templates and presentations. It also needs variables, parties, troops and factions. Stock Native 1.174 yields 83,227 operations and 4,069 direct calls across those seven sources. `--check` checks this parser's input. It cannot certify a mod's gameplay or verify every field in every table. A conversion with a different file layout can fail to parse.

If a trigger count is too low, the full index reports the first unexpected line. Check the count in the preceding presentation or mission template. Symbol lookup can still work because it skips the bodies of these records.

## Follow a write from the game to the module

1. Start from the SDK directory. Use a disposable save for plugin tests. Pick the same module in the launcher and the inspector.
2. Run the journal with a comma-separated list of up to 16 distinct globals. If you leave the variable unset, it watches `g_encountered_party`, `current_town` and `g_player_is_captive`.
3. Check `campaign-journal-<pid>.log` beside the game executable, or in `%LOCALAPPDATA%\Warbfuncs`. Look for `[watch]`. Paste the line or just the 16-digit key into Inspect.
4. Read the candidate locations. A key describes the encoded instruction and operands. Identical instructions share a key, and collisions are possible. A mod update can change operand IDs. Keep the matching text tables with your test notes.

```powershell
$game = 'C:\Games\Warband\mb_warband.exe'
$env:WARBFUNCS_WATCH = 'current_town,g_encountered_party'
try {
    .\build\WarbfuncsLoader.exe --exe $game --dll .\build\CampaignJournal.dll
} finally {
    Remove-Item Env:\WARBFUNCS_WATCH
}
```

In stock Native, the example key `4514bf3ecd0863a8` matches operations 67 and 184 of `menu_town_trade_assessment`. Both copy the same local back to the same global. Operation 72 copies a different local. These are **possible locations**. The static index has no record of which branches ran.

If the module changes while the plugin is loaded, the journal discards the pending batch and logs the count. It waits for the new module tables before resolving the watch list again. A slot number can mean two different things in two modules.

## Reproduce the same-frame case

[Stage the VM test](../README.md#test-scripts-and-custom-conditions) with an unmodified copy of Native. The test adds scripts to a throwaway directory. In `sdk_watch` the first assignment sets global zero to 12. A nested script sets it to 34. The caller then restores its original value. All three writes can happen in one frame.

```powershell
& $inspect "$stage\Modules\Native" site 7414bf3ecd0839ca
```

The staged module should point to `sdk_watch_inner` in `scripts.txt`. Unmodified Native has no such test script. A second run freezes the trace at 34 and checks that execution still reaches the restore.

## Limits

- The VM monitor samples changes around dispatched operations. Direct engine writes and paths outside this dispatcher can be missed. A change seen between samples is logged without a source. If an operation invokes other code, the key describes the observed boundary.
- A false condition is normal control flow. An increase in the VM error counter is reported separately. The trace has no source-level call stack or timing profiler.
- The [operation table](../src/opcodes.h) names 222 stock operations and recognizes 172 first-argument destinations. This includes `store_faction_of_party` (2204). I check `uses` too when investigating an unfamiliar operation. A blank `writes` list cannot rule out other writers, including custom opcodes, C++ and tables outside the seven sources.
- Tracing is opt-in. Watch a small number of globals. In busy scenes the cost of sampling each instruction and writing a log can matter. The journal reports overwritten records. See the [C++ API](API.md#vm-trace) for capacity and stop conditions.
