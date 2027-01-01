param([string]$ToolchainBin = $env:WARBFUNCS_TOOLCHAIN)

$ErrorActionPreference = 'Stop'
if (!$ToolchainBin) { $ToolchainBin = $env:WBSDK_TOOLCHAIN }
$root = Split-Path -Parent $PSScriptRoot
$compiler = 'i686-w64-mingw32-clang++.exe'
if ($ToolchainBin) { $compiler = Join-Path $ToolchainBin $compiler }
$archive = Join-Path $root 'build\warbfuncs-0.3.0-alpha-win32.zip'
$stage = Join-Path $root ('build\package-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
$files = @(Get-Content -LiteralPath "$PSScriptRoot\sdk-files.txt")
if (!$files) { throw 'No release source files listed' }
$files += 'build/libwarbfuncs.a','build/WarbfuncsLoader.exe','build/WarbfuncsShowcase.dll',
          'build/warbfuncs-inspect.exe','build/CampaignJournal.dll'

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
& "$unpacked\tests\inspect.ps1" -Inspector "$unpacked\build\warbfuncs-inspect.exe"
$flags = @('-std=c++20','-O2','-static','-shared','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN',"-I$unpacked\include")
foreach ($name in 'minimal','showcase','campaign_journal') {
    & $compiler @flags "$unpacked\examples\$name\plugin_main.cpp" "$unpacked\build\libwarbfuncs.a" -ldbghelp -luser32 -o "$stage\$name.dll"
    if ($LASTEXITCODE) { throw "Could not link $name from ZIP" }
}
$fixture = New-Item -ItemType Directory -Path "$stage\module test"
@('partiesfile version 1','2 2','1 1 26 p_town_6 Praven','1 0 0 p_main_party Main') |
    Set-Content -LiteralPath "$fixture\parties.txt" -Encoding ascii
$party = & "$unpacked\build\warbfuncs-inspect.exe" $fixture.FullName party p_town_6
if ($LASTEXITCODE -or $party -ne "26`tp_town_6`tPraven") { throw 'Inspector failed from ZIP' }

Copy-Item -LiteralPath "$stage\sdk.zip" -Destination $archive
$hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$archive.sha256", "$hash  $(Split-Path $archive -Leaf)" + [Environment]::NewLine, [Text.Encoding]::ASCII)
Write-Host "Checked three examples and inspector, packaged $archive"
