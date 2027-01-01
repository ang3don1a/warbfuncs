param(
    [string]$ToolchainBin = "",
    [switch]$Test,
    [string]$NativeDir = ""
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
$BuildDir = Join-Path $Root "build"
$ObjDir   = Join-Path $BuildDir "obj"

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
New-Item -ItemType Directory -Force -Path $ObjDir   | Out-Null

if (!$ToolchainBin) {
    foreach ($dir in $env:WARBFUNCS_TOOLCHAIN, $env:WBSDK_TOOLCHAIN, "$Root\tools\llvm-mingw\bin") {
        if ($dir -and (Test-Path -LiteralPath "$dir\i686-w64-mingw32-clang++.exe")) {
            $ToolchainBin = $dir
            break
        }
    }
}

if ($ToolchainBin) {
    $CXX = Join-Path $ToolchainBin "i686-w64-mingw32-clang++.exe"
    $AR  = Join-Path $ToolchainBin "llvm-ar.exe"
} else {
    $CXX = "i686-w64-mingw32-clang++"
    $AR  = "llvm-ar"
}

Write-Host "[warbfuncs] compiler: $CXX"

$CommonFlags = @(
    "-std=c++20", "-O2", "-Wall", "-Wextra",
    "-I$Root\include",
    "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX"
)

$SdkSources = @(
    "src\aob_scanner.cpp",
    "src\crash_handler.cpp",
    "src\events.cpp",
    "src\index.cpp",
    "src\logger.cpp",
    "src\memory.cpp",
    "src\module_data.cpp",
    "src\multi_instance.cpp",
    "src\sdk.cpp",
    "src\ui.cpp",
    "src\vm.cpp"
)

$ObjFiles = @()
foreach ($src in $SdkSources) {
    $inPath  = Join-Path $Root $src
    $base    = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $outPath = Join-Path $ObjDir "$base.o"
    Write-Host "  CC  $src"
    & $CXX @CommonFlags -c $inPath -o $outPath
    if ($LASTEXITCODE -ne 0) { throw "compile failed: $src" }
    $ObjFiles += $outPath
}

$LibPath = Join-Path $BuildDir "libwarbfuncs.a"
Write-Host "  AR  build\libwarbfuncs.a"
& $AR rcs $LibPath @ObjFiles
if ($LASTEXITCODE -ne 0) { throw "archive failed" }

$RC = "i686-w64-mingw32-windres"
if ($ToolchainBin) { $RC = Join-Path $ToolchainBin "$RC.exe" }
& $RC -I "$Root\inspect" -i "$Root\inspect\inspect.rc" -o "$ObjDir\inspect.res.o" -O coff
if ($LASTEXITCODE) { throw 'inspector manifest failed' }
$InspectOut = Join-Path $BuildDir "warbfuncs-inspect.exe"
Write-Host "  LD  build\warbfuncs-inspect.exe"
& $CXX @CommonFlags -static -municode -DUNICODE -D_UNICODE "$Root\inspect\main.cpp" "$Root\inspect\window.cpp" "$ObjDir\inspect.res.o" $LibPath -lcomctl32 -lole32 -lshell32 -lgdi32 -luser32 -o $InspectOut
if ($LASTEXITCODE) { throw 'inspector build failed' }

$LoaderOut = Join-Path $BuildDir "WarbfuncsLoader.exe"
Write-Host "  LD  build\WarbfuncsLoader.exe"
& $CXX @CommonFlags -static (Join-Path $Root "loader\main.cpp") -o $LoaderOut
if ($LASTEXITCODE -ne 0) { throw "loader build failed" }

$DllLinkFlags = @("-shared", "-static", "-ldbghelp", "-luser32")

$ShowcaseOut = Join-Path $BuildDir "WarbfuncsShowcase.dll"
Write-Host "  LD  build\WarbfuncsShowcase.dll"
& $CXX @CommonFlags (Join-Path $Root "examples\showcase\plugin_main.cpp") $LibPath @DllLinkFlags -o $ShowcaseOut
if ($LASTEXITCODE -ne 0) { throw "showcase build failed" }

$JournalOut = Join-Path $BuildDir "CampaignJournal.dll"
Write-Host "  LD  build\CampaignJournal.dll"
& $CXX @CommonFlags "$Root\examples\campaign_journal\plugin_main.cpp" $LibPath @DllLinkFlags -o $JournalOut
if ($LASTEXITCODE) { throw 'journal build failed' }

if ($Test -or $NativeDir) {
    $testDir = Join-Path $BuildDir 'tests'
    New-Item -ItemType Directory -Force -Path $testDir | Out-Null
    & $CXX @CommonFlags "$Root\tests\live\plugin.cpp" $LibPath @DllLinkFlags -o "$testDir\VmCheck.dll"
    if ($LASTEXITCODE) { throw 'live test plugin build failed' }
    & "$Root\tests\inspect.ps1" -Inspector $InspectOut
    if ($NativeDir) { $NativeDir = (Resolve-Path -LiteralPath $NativeDir).Path }
    foreach ($suite in 'startup','modules','vm','boundaries','cleanup','panels','events','trace','index','journal') {
        $exe = Join-Path $testDir "$suite.exe"
        & $CXX @CommonFlags "$Root\tests\$suite.cpp" $LibPath -static -ldbghelp -luser32 -o $exe
        if ($LASTEXITCODE) { throw "test build failed: $suite" }
        $testArgs = @()
        if ($NativeDir -and $suite -in 'modules','index') { $testArgs += $NativeDir }
        Push-Location -LiteralPath $testDir
        try {
            & $exe @testArgs
            if ($LASTEXITCODE) { throw "test failed: $suite" }
        } finally { Pop-Location }
    }
}

Write-Host "[warbfuncs] done -> $BuildDir"
