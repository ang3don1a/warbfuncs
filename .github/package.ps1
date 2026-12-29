param([string]$ToolchainBin = $env:WARBFUNCS_TOOLCHAIN)

$ErrorActionPreference = 'Stop'
if (!$ToolchainBin) { $ToolchainBin = $env:WBSDK_TOOLCHAIN }
$root = Split-Path -Parent $PSScriptRoot
$compiler = 'i686-w64-mingw32-clang++.exe'
if ($ToolchainBin) { $compiler = Join-Path $ToolchainBin $compiler }
$archive = Join-Path $root 'build\warbfuncs-0.1.0-alpha-win32.zip'
$stage = Join-Path $root ('build\package-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
$files = git -C $root ls-files -- README.md CHANGELOG.md docs LICENSE build.ps1 include src examples tests loader inspect
if ($LASTEXITCODE -or !$files) { throw 'Could not list SDK sources' }
$files += 'build/libwarbfuncs.a','build/WarbfuncsLoader.exe','build/WarbfuncsShowcase.dll','build/warbfuncs-inspect.exe','build/CampaignJournal.dll'

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::Open("$stage\sdk.zip", 'Create')
try {
    foreach ($file in $files) {
        $local = Join-Path $root $file
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $local, "warbfuncs/$file") | Out-Null
    }
} finally { $zip.Dispose() }

[IO.Compression.ZipFile]::ExtractToDirectory("$stage\sdk.zip", "$stage\extracted")
$unpacked = "$stage\extracted\warbfuncs"
$flags = @('-std=c++20','-O2','-static','-shared','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN',"-I$unpacked\include")
& $compiler @flags "$unpacked\examples\minimal\plugin_main.cpp" "$unpacked\build\libwarbfuncs.a" -ldbghelp -luser32 -o "$stage\hello.dll"
if ($LASTEXITCODE) { throw 'The minimal plugin failed to link against the archive' }
Copy-Item -LiteralPath "$stage\sdk.zip" -Destination $archive
$hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$archive.sha256", "$hash  $(Split-Path $archive -Leaf)" + [Environment]::NewLine, [Text.Encoding]::ASCII)
Write-Host "Verified minimal plugin and packaged $archive"
