param(
    [Parameter(Mandatory)][string]$GameDir,
    [Parameter(Mandatory)][string]$Destination
)

$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $GameDir).Path
$native = Join-Path $source 'Modules\Native'
$lines = [IO.File]::ReadAllLines((Join-Path $native 'scripts.txt'), [Text.Encoding]::ASCII)
if ($lines[1].Trim() -ne '610' -or $lines.Count -ne 1222) { throw 'Expected stock Native 1.174' }
if (Test-Path -LiteralPath $Destination) { throw 'Use a new, empty destination path' }
$stage = (New-Item -ItemType Directory -Path $Destination).FullName
$target = (New-Item -ItemType Directory -Path "$stage\Modules\Native").FullName

# only the asset directories are shared. scripts.txt is a fresh local file.
foreach ($name in 'CommonRes','Data','GLShaders','GLShadersOptimized','languages','music','Skins','Sounds','Textures','TexturesHD') {
    $path = Join-Path $source $name
    if (Test-Path -LiteralPath $path) {
        New-Item -ItemType Junction -Path "$stage\$name" -Target $path | Out-Null
    }
}
foreach ($dir in Get-ChildItem -LiteralPath $native -Directory) {
    New-Item -ItemType Junction -Path "$target\$($dir.Name)" -Target $dir.FullName | Out-Null
}
Get-ChildItem -LiteralPath $native -File | Where-Object Name -ne 'scripts.txt' | Copy-Item -Destination $target
foreach ($name in 'mb_warband.exe','fmodex.dll','SkinMagic.dll','zlib1.dll','steam_api.dll','steam_appid.txt',
                    'main.bmp','binkplay.exe','taleworlds_intro.bik','input.ini','warband_compatibility.ini',
                    'fx_configuration.h','bump_shader.pp','faceshader.pp','myshader.pp','earlyz.fxo','mb_2a.fxo','mb_2b.fxo','postFX.fx') {
    $path = Join-Path $source $name
    if (Test-Path -LiteralPath $path) { Copy-Item -LiteralPath $path -Destination $stage }
}
$extra = [IO.File]::ReadAllLines("$PSScriptRoot\scripts.txt")
if ($extra.Count % 2) { throw 'Each test script needs a name and a body' }
$lines[1] = [string](610 + $extra.Count / 2)
[IO.File]::WriteAllLines("$target\scripts.txt", ($lines + $extra), [Text.Encoding]::ASCII)
Write-Host "Test game prepared in $stage"
