# Contributing to Warbfuncs

If something breaks, [open an issue](https://github.com/ang3don1a/warbfuncs/issues). Tell me which version or commit you used, what you expected and what happened.

For **Inspect** I need the command, module version and output. If `writes` missed a line, include the opcode and the same query with `uses`. A couple of lines changed in [Harbor](examples/harbor) are usually enough to show me a parser bug.

For a **plugin**, include Steam or GOG, game version, module and compiler. Tell me how to get to the point where it breaks. It matters whether you started a new campaign or loaded a save. Grab the relevant log lines from the latest PID.

Please keep game files, saves, dumps, credentials and personal paths out of public reports. Use synthetic records or code you can share.

## Run the checks

For the offline index and CLI, start with a C++20 compiler. From a Linux source checkout run

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Iinclude src/index.cpp tests/index.cpp -o index-test
./index-test
g++ -std=c++20 -O2 -Wall -Wextra -Iinclude src/index.cpp inspect/main.cpp -o warbfuncs-inspect
./warbfuncs-inspect examples/harbor path enter_harbor toll_paid
```

The last command should show two calls and one write. The [inspector guide](docs/Inspect.md) explains the columns. If you have PowerShell, run `./tests/inspect.ps1 -Inspector ./warbfuncs-inspect` for exact output checks.

For Windows plugins use the [x86 toolchain](README.md#build-from-source) and run `.\build.ps1 -Test`. No game files are required. Pass `-NativeDir` only with unmodified Native 1.174. Run live tests on the [separate staged copy](README.md#test-scripts-and-custom-conditions) and note which executable you tried.

## Send a change

Keep a pull request focused on one behavior. Include a small regression case that fails before the change, the commands you ran, and any checks you could not run.

- For an opcode, check the number and destination in the Module System. Add it in numeric order to [src/opcodes.h](src/opcodes.h). Test both the destination and a source operand. Flagged variants should use the same metadata.
- For a public API change, update [docs/API.md](docs/API.md) and note any rebuild or migration steps in [CHANGELOG.md](CHANGELOG.md).
- New files needed in the ZIP go in [.github/sdk-files.txt](https://github.com/ang3don1a/warbfuncs/blob/main/.github/sdk-files.txt). Run `.\.github\package.ps1` after building to check that all three examples link against the extracted SDK.
