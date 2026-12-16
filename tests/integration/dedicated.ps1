#requires -Version 5.1
# Run via .\eng\Dedicated.ps1 -Action Smoke, with a real, separate Steam client.
param(
    [Parameter(Mandatory)][string]$ServerRoot,
    [string]$ClientRoot,
    [Parameter(Mandatory)][string[]]$Flags,
    [Parameter(Mandatory)][int]$Port,
    [ValidateSet(3,5,6)][int]$Players = 6
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot '..\..\eng\Common.ps1')
. (Join-Path $PSScriptRoot 'host-profile.ps1')
if (!(Get-Process -Name steam -ErrorAction SilentlyContinue)) { throw 'Start Steam before testing.' }
if (Get-Process -Name left4dead2 -ErrorAction SilentlyContinue) { throw 'Close Left 4 Dead 2 before testing.' }
if (!$ClientRoot) { $ClientRoot = Find-Campaign6Game }
$ClientRoot = (Resolve-Path -LiteralPath $ClientRoot).Path
Confirm-Campaign6Plugin -GameRoot $clientRoot -Action Check
$clientMod = Join-Path $clientRoot 'left4dead2'
$serverLog = Join-Path $ServerRoot 'left4dead2\console.log'
$clientLog = Join-Path $clientMod 'console.log'
$backup = Join-Path $PSScriptRoot ('..\..\build\dedicated-test-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $backup | Out-Null
$settings = @('cfg\config.cfg','cfg\video.txt','cfg\videodefaults.txt','serverconfig.vdf')
foreach ($name in $settings) {
    $file = Join-Path $clientMod $name
    if (Test-Path -LiteralPath $file) { Copy-Item -LiteralPath $file -Destination $backup }
}

function Test-Campaign6Sequence([string]$Path, [string[]]$Expected) {
    $step = 0
    foreach ($line in Get-Content -LiteralPath $Path) {
        if ($line -match $Expected[$step]) { $step++ }
        if ($step -eq $Expected.Count) { return }
    }
    throw "Missing in $Path : $($Expected[$step])"
}

$server = $null
$client = $null
$oldClient = Join-Path $backup 'previous-client.log'
$oldServer = Join-Path $backup 'previous-server.log'
$probe = Join-Path $ServerRoot ('left4dead2\cfg\c6check_' + [Guid]::NewGuid().ToString('N') + '.cfg')
try {
    New-Campaign6ProfileProbe $probe
    if (Test-Path -LiteralPath $serverLog) { Move-Item -LiteralPath $serverLog -Destination $oldServer }
    if (Test-Path -LiteralPath $clientLog) { Move-Item -LiteralPath $clientLog -Destination $oldClient }
    Write-Host "Starting loopback SRCDS and client ($Players players). The game may show its windows."
    # sv_shutdown waits for the last client to leave. The long final wait
    # is a fallback for a client that never connects.
    $query = @('+exec',(Split-Path -Leaf $probe))
    $serverFlags = @('-condebug') + $Flags + @('+wait','1200','+status') + $query +
        @('+changelevel','c8m5_rooftop','+wait','780','+status') + $query + @(
        '+sv_shutdown','+wait','2700','+quit')
    $server = Start-Process -FilePath "$ServerRoot\srcds.exe" -WorkingDirectory $ServerRoot -WindowStyle Hidden -ArgumentList $serverFlags -PassThru
    $deadline = (Get-Date).AddSeconds(45)
    while (!(Test-Path -LiteralPath $serverLog) -or
           !(Select-String -LiteralPath $serverLog -Pattern '\[Campaign6\] coop:' -Quiet)) {
        if ($server.HasExited -or (Get-Date) -gt $deadline) { throw 'Dedicated server did not activate.' }
        Start-Sleep -Milliseconds 200
    }
    $clientFlags = @('-windowed','-w','800','-h','600','-nosound','-nojoy','-condebug') +
        (Get-Campaign6LocalClient -Port $Port) + @('+engine_no_focus_sleep','0','+fps_max','90','+wait','6800','+status','+quit')
    $client = Start-Process -FilePath "$clientRoot\left4dead2.exe" -WorkingDirectory $clientRoot -WindowStyle Hidden -ArgumentList $clientFlags -PassThru
    if (!$client.WaitForExit(150000)) { throw 'Client timed out. Close the test game.' }
    if ($client.ExitCode -ne 0) { throw "Client exit $($client.ExitCode)" }
    if (!$server.WaitForExit(160000)) { throw 'Server did not stop after disconnect.' }
    Assert-Campaign6HostProfile $serverLog

    $expected = "coop: humans=$Players gameSlots=$Players .*survivor_limit=$Players visible=$Players lobbyOnly=0"
    $filled = "1 humans, $Players survivors \($($Players-1) bots, $Players alive\)"
    if ($Players -eq 5) { $filled += ' characters=0x2f' }
    if ($Players -eq 6) { $filled += ' characters=0xaf' }
    Test-Campaign6Sequence $serverLog @('Loaded for SRCDS',"Network: IP 127\.0\.0\.2, .*dedicated Yes, ports $Port SV",
        'Level: c8m2_subway',$expected,$filled,'Stock settings restored',
        'Level: c8m5_rooftop',$expected,$filled,'Stock settings restored')
    if ($Players -gt 4 -and !(Select-String -LiteralPath $serverLog -Pattern "Rescue positions: $Players" -Quiet)) {
        throw 'Wrong number of rescue positions.'
    }
    $check = @('Guest HUD only', "127\.0\.0\.2:$Port", 'Map: c8m2_subway', 'Map: c8m5_rooftop')
    Test-Campaign6Sequence $clientLog $check
    if ($Players -gt 4) {
        $verified = 0
        $map = ''
        foreach ($line in Get-Content -LiteralPath $clientLog) {
            if ($line -match '^Map: (\S+)') { $map = $Matches[1] }
            if ($verified -lt 2 -and $map -eq @('c8m2_subway','c8m5_rooftop')[$verified] -and
                (Test-Campaign6Hud $line $Players)) { $verified++ }
        }
        if ($verified -ne 2) { throw 'Missing full teammate bindings on one or both maps.' }
    }
    Write-Host "SRCDS: $Players survivors, guest HUD, map change and rescue checks passed."
    if ($server.ExitCode -ne 0) { throw "SRCDS exited with $($server.ExitCode) after gameplay checks." }
    Write-Host 'Dedicated smoke test passed, both processes stopped cleanly.'
} finally {
    if (Test-Path -LiteralPath $probe) { Remove-Item -LiteralPath $probe }
    if (!$client -or $client.HasExited) {
        if ($client -and (Test-Path -LiteralPath $clientLog)) { Move-Item -LiteralPath $clientLog -Destination "$backup\client.log" }
        if (Test-Path -LiteralPath $oldClient) { Move-Item -LiteralPath $oldClient -Destination $clientLog }
        foreach ($name in $settings) {
            $original = Join-Path $backup (Split-Path -Leaf $name)
            if (Test-Path -LiteralPath $original) { Copy-Item -LiteralPath $original -Destination (Join-Path $clientMod $name) -Force }
        }
    }
    if (!$server -or $server.HasExited) {
        if ($server -and (Test-Path -LiteralPath $serverLog)) { Move-Item -LiteralPath $serverLog -Destination "$backup\server.log" }
        if (Test-Path -LiteralPath $oldServer) { Move-Item -LiteralPath $oldServer -Destination $serverLog }
    }
    Write-Host "Logs and settings backup: $backup"
}
