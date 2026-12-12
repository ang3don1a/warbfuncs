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

if (-not $ToolchainBin) {
    if ($env:WBSDK_TOOLCHAIN -and (Test-Path (Join-Path $env:WBSDK_TOOLCHAIN "i686-w64-mingw32-clang++.exe"))) {
        $ToolchainBin = $env:WBSDK_TOOLCHAIN
    } else {
        $candidates = @(
            (Join-Path $Root "tools\llvm-mingw\bin")
        )
        foreach ($c in $candidates) {
            if (Test-Path (Join-Path $c "i686-w64-mingw32-clang++.exe")) {
                $ToolchainBin = (Resolve-Path $c).Path
                break
            }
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

Write-Host "[wbsdk] compiler: $CXX"

$CommonFlags = @(
    "-std=c++20", "-O2", "-Wall", "-Wextra",
    "-I$Root\include",
    "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX"
)

$SdkSources = @(
    "src\aob_scanner.cpp",
    "src\crash_handler.cpp",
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

$LibPath = Join-Path $BuildDir "libwbsdk.a"
Write-Host "  AR  build\libwbsdk.a"
& $AR rcs $LibPath @ObjFiles
if ($LASTEXITCODE -ne 0) { throw "archive failed" }

$LoaderOut = Join-Path $BuildDir "WarbandSdkLoader.exe"
Write-Host "  LD  build\WarbandSdkLoader.exe"
& $CXX @CommonFlags -static (Join-Path $Root "loader\main.cpp") -o $LoaderOut
if ($LASTEXITCODE -ne 0) { throw "loader build failed" }

$DllLinkFlags = @("-shared", "-static", "-ldbghelp", "-luser32")

$ShowcaseOut = Join-Path $BuildDir "WarbandSdkShowcase.dll"
Write-Host "  LD  build\WarbandSdkShowcase.dll"
& $CXX @CommonFlags (Join-Path $Root "examples\showcase\plugin_main.cpp") $LibPath @DllLinkFlags -o $ShowcaseOut
if ($LASTEXITCODE -ne 0) { throw "showcase build failed" }

if ($Test -or $NativeDir) {
    $testDir = Join-Path $BuildDir 'tests'
    New-Item -ItemType Directory -Force -Path $testDir | Out-Null
    & $CXX @CommonFlags "$Root\tests\live\plugin.cpp" $LibPath @DllLinkFlags -o "$testDir\VmCheck.dll"
    if ($LASTEXITCODE) { throw 'live test plugin build failed' }
    if ($NativeDir) { $NativeDir = (Resolve-Path -LiteralPath $NativeDir).Path }
    foreach ($suite in 'startup','modules','vm','boundaries','cleanup') {
        $exe = Join-Path $testDir "$suite.exe"
        & $CXX @CommonFlags "$Root\tests\$suite.cpp" $LibPath -static -ldbghelp -luser32 -o $exe
        if ($LASTEXITCODE) { throw "test build failed: $suite" }
        $testArgs = @()
        if ($NativeDir -and $suite -eq 'modules') { $testArgs += $NativeDir }
        Push-Location -LiteralPath $testDir
        try {
            & $exe @testArgs
            if ($LASTEXITCODE) { throw "test failed: $suite" }
        } finally { Pop-Location }
    }
}

Write-Host "[wbsdk] done -> $BuildDir"
