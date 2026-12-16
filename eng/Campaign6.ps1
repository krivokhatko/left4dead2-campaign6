#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Play','Menu','Check','Install','Uninstall','Smoke','Checkpoint','Handoff','Idle','Evacuation')]
    [string]$Action = 'Play',
    [ValidatePattern('^c[1-9][0-9]?m[1-5]_[a-z_]+$')]
    [string]$Map = 'c1m1_hotel',
    [ValidateRange(1024,65535)]
    [int]$Port = 27015,
    [ValidateSet(3,5,6)]
    [int]$Players = 6,
    [switch]$Internet,
    [switch]$Preview,
    [string]$GameRoot
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

. (Join-Path $PSScriptRoot 'Common.ps1')

if (!$GameRoot) { $GameRoot = Find-Campaign6Game }
$GameRoot = (Resolve-Path -LiteralPath $GameRoot).Path
$game = Join-Path $GameRoot 'left4dead2'
$exe = Join-Path $GameRoot 'left4dead2.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf) -or
    !((Get-Content -LiteralPath (Join-Path $game 'steam.inf')) -match '^appID=550\s*$')) {
    throw 'This is not a Steam Left 4 Dead 2 installation.'
}
if ($Action -ne 'Check' -and (Get-Process -Name left4dead2 -ErrorAction SilentlyContinue)) {
    throw 'Exit Left 4 Dead 2 before installing, removing, or starting Campaign6.'
}
Confirm-Campaign6Plugin -GameRoot $GameRoot -Action $Action
if ($Action -in 'Check','Install','Uninstall') { return }

if (!(Get-Process -Name steam -ErrorAction SilentlyContinue)) { throw 'Start Steam and sign in before playing.' }
if ($Action -eq 'Menu') {
    Write-Host 'LEFT 4 DEAD 2    /    CAMPAIGN 6' -ForegroundColor Cyan
    Write-Host 'Three, five or six survivors including the host. Direct connect, not a Steam lobby.'
    Write-Host 'This launch uses -insecure for the server plugin. Play only with trusted friends.'
    Write-Host ''
    $selection = Read-Campaign6Menu
    $Map = $selection.Map
    $Players = $selection.Players
    do { $network = Read-Host '1 LAN  /  2 Internet (password) [1]' } until (!$network -or $network -in '1','2')
    $Internet = $network -eq '2'
}
Assert-Campaign6Map $GameRoot $Map

$flags = @('-steam','-insecure','-campaign6','-c6players',"$Players",'-novid','-nomaster','-port',"$Port",
           '+plugin_load','left4dead2/addons/campaign6')
$flags += @(Get-Campaign6HostFlags)
if ($Action -in 'Smoke','Checkpoint','Handoff','Idle','Evacuation') {
    if ($Preview -or $Internet) { throw 'Game tests are local loopback only.' }
    & (Join-Path $PSScriptRoot '..\tests\integration\smoke.ps1') -GameRoot $GameRoot -Flags $flags -Players $Players -Action $Action -Map $Map -Port $Port
    return
}
Write-Host ''
Write-Host "Hosting $Map on UDP $Port. Wait for all $Players survivors to appear."
Write-Host 'Friends: paste the invite into Campaign6.exe for the expanded HUD, or into the regular L4D2 console.'
if ($Internet) {
    # Disposable game-only password. No personal passwords, persistent config or port changes.
    $bytes = New-Object byte[] 8
    $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
    $pass = [BitConverter]::ToString($bytes).Replace('-','').ToLowerInvariant()
    $flags += @('-c6private','+sv_lan','0','+sv_password',$pass)
    Write-Host "Invite: setinfo c6invite $pass; connect <reachable-host-IP>:$Port" -ForegroundColor Yellow
    Write-Host 'Use an address that your friends can already reach. No firewall/router settings changed.'
    Write-Campaign6Addresses -Port $Port -Prefix "setinfo c6invite $pass; "
} else {
    $flags += @('+sv_lan','1')
    Write-Host 'Use the line for your shared LAN (normally Ethernet or Wi-Fi):'
    Write-Campaign6Addresses -Port $Port
}
$flags += @('+map',$Map,'coop')
if ($Preview) {
    Write-Host "Preview only: left4dead2.exe $($flags -join ' ')"
    return
}
$process = Start-Process -FilePath $exe -WorkingDirectory $GameRoot -ArgumentList $flags -PassThru
if ($Action -eq 'Menu') {
    Write-Host ''
    Write-Host 'Leave this window open for the join information. Use status in game to check the port.'
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw "Left 4 Dead 2 exited with code $($process.ExitCode)." }
}
