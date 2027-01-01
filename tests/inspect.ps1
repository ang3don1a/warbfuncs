param([Parameter(Mandatory)][string]$Inspector)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$cli = (Resolve-Path -LiteralPath $Inspector).Path
$dir = (Resolve-Path -LiteralPath "$PSScriptRoot/../examples/harbor").Path

function Test-InspectQuery([string[]]$Query, [int]$Code, [string[]]$Rows) {
    $ErrorActionPreference = 'Continue'
    $actual = @(& $cli $dir @Query 2>&1 | ForEach-Object { "$_" })
    if ($LASTEXITCODE -ne $Code -or ($actual -join "`n") -cne ($Rows -join "`n")) {
        throw "Inspect $Query returned $LASTEXITCODE with output $actual"
    }
}

$chain = @(
    "scripts.txt:4`tenter_harbor`t1`tcall_script`tab3779b97f4a7c94`tcall`t1`tdock_ship"
    "scripts.txt:6`tdock_ship`t2`tcall_script`t9e3779b97f4a7c95`tcall`t2`tpay_toll"
    "scripts.txt:8`tpay_toll`t1`tval_add`t7414bf3ecd724719`twrite`t0`ttoll_paid"
)
Test-InspectQuery @('paths', '$toll_paid') 0 @("2`t0`tenter_harbor", "1`t1`tdock_ship", "0`t2`tpay_toll")
Test-InspectQuery @('path', 'enter_harbor', 'toll_paid') 0 $chain
Test-InspectQuery @('path', '1', '0') 0 $chain[1..2]
Test-InspectQuery @('path', 'look_around', 'toll_paid') 1 @('No direct call path to a known write from that script.')
Test-InspectQuery @('path', 'inspect_cargo', 'toll_paid') 1 @('No direct call path to a known write from that script.')
Test-InspectQuery @('writes', 'harbor_faction') 0 @("scripts.txt:6`tdock_ship`t1`tstore_faction_of_party`t7d14bf3ecd05b26e`twrite")
Test-InspectQuery @('site', '[watch] frame=4 site=7414bf3ecd724719') 0 @("scripts.txt:8`tpay_toll`t1`tval_add`t7414bf3ecd724719")
Write-Host 'Harbor: paths, numeric targets, unknown routes, writes and journal lookup passed'
