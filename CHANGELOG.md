# Changelog

## 0.1.0-alpha

The API and binary layout are still evolving. Rebuild plugins with the headers and library from the same ZIP. See the [API guide](docs/API.md) for lifetime and error handling rules.

### Changes since the first draft

- Frame handlers read the current game and window before each call. Reopening the main menu invalidates the old callback sequence, even if the window address stays the same.
- `MissionSpawnAgentAt` checks the troop before touching the spawn position. Relation reads and writes validate both faction IDs and the size of the relation table.
- `blow_off::kDamageType` now matches `AgentBlow::damageType` at 0x4C. Use `kSoakedDamage` for 0x48 and `kFlags` for the first word. The old `kTime` name is deprecated.
- `Shutdown()`, `Memory::RemoveDetour`, `MultiInstance::Uninstall` and `vm::UninstallOpcodeHook` now return a boolean. If shutdown fails, keep the DLL loaded and retry outside callbacks. A failed restore blocks reinitialization until cleanup succeeds.
- Script calls pass the parameter count by address. Custom opcodes respect negation and mixed `this_or_next` chains. Position registers start at the matrix base, with translation at indices 12 to 14.
- Positional sound keeps its flags and XYZ coordinates. Both sound helpers return the game's last sound handle.
- Added fallback logging, a minimal plugin, Windows CI, offline regression tests and nine live Module System test scripts.

### Scope

One plugin per game process. Stock single-player Warband 1.174 for Windows, with separate Steam and GOG build checks. The live tests cover startup, shutdown, menus and VM calls. They do not cover every campaign or mission operation.
