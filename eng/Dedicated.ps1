#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Setup','Install','Check','Uninstall','Run','Menu','Smoke')]
    [string]$Action = 'Run',
    [ValidateSet(3,5,6)][int]$Players = 6,
    [ValidateRange(1024,65535)][int]$Port = 27015,
    [ValidatePattern('^c[1-9][0-9]?m[1-5]_[a-z_]+$')]
    [string]$Map = 'c1m1_hotel',
    [ValidateSet('Local','LAN')][string]$Network = 'Local',
    [string]$ClientRoot,
    [switch]$Preview
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'Common.ps1')
$repo = Split-Path -Parent $PSScriptRoot
$root = Join-Path $repo 'build\dedicated'
$exe = Join-Path $root 'srcds.exe'
$mod = Join-Path $root 'left4dead2'
$manifest = Join-Path $root 'steamapps\appmanifest_222860.acf'

if ($Preview -and $Action -notin 'Run','Menu') { throw 'Preview is for Run or Menu only.' }
if ($Action -ne 'Check' -and (Get-Process -Name srcds -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq $exe })) {
    throw 'This dedicated server is already running. Join it with Campaign6.exe or stop it before updating.'
}
if ($Action -eq 'Setup') {
    & (Join-Path $PSScriptRoot 'build.cmd')
    if ($LASTEXITCODE) { throw 'Local build failed.' }
    & (Join-Path $PSScriptRoot 'Get-Server.ps1')
    $Action = 'Install'
}
if (!(Test-Path -LiteralPath $exe) -or !(Test-Path -LiteralPath $manifest)) {
    throw 'Run .\eng\Dedicated.ps1 -Action Setup to install Valve app 222860 and compile the plugin.'
}
Confirm-Campaign6Plugin -GameRoot $root -Dedicated -Action $Action

# Both panels are served from local files. Never replace Valve's host.txt /
# motd.txt or a custom server message. Only remove our own exact content.
$welcome = @()
foreach ($panel in 'host','motd') {
    $src = Join-Path $repo "server\campaign6-$panel.txt"
    $hash = (Get-FileHash -LiteralPath $src).Hash
    $name = "c6$($panel)_$($hash.Substring(0,12).ToLowerInvariant()).txt"
    $dst = Join-Path $mod $name
    if ($Action -eq 'Install' -and !(Test-Path -LiteralPath $dst)) {
        Copy-Item -LiteralPath $src -Destination $dst
    }
    $matchesSource = (Test-Path -LiteralPath $dst) -and (Get-FileHash -LiteralPath $dst).Hash -eq $hash
    if ($Action -eq 'Uninstall') {
        if ($matchesSource) { Remove-Item -LiteralPath $dst }
    } elseif (!$matchesSource) {
        throw "Missing or changed $name. Check the file and run .\eng\Dedicated.ps1 -Action Install."
    }
    $welcome += @("+$($panel)file",$name)
}
if ($Action -in 'Install','Check','Uninstall') { return }

if ($Action -eq 'Menu') {
    Write-Host 'LEFT 4 DEAD 2    /    DEDICATED CAMPAIGN' -ForegroundColor Cyan
    Write-Host 'The server does not take a player slot. This session uses -insecure.'
    $selection = Read-Campaign6Menu
    $Players = $selection.Players
    $Map = $selection.Map
    do { $choice = Read-Host '1 This PC only  /  2 Trusted LAN [1]' } until (!$choice -or $choice -in '1','2')
    $Network = if ($choice -eq '2') { 'LAN' } else { 'Local' }
}
if ($Action -eq 'Smoke') {
    if ($Network -ne 'Local') { throw 'Tests only run on loopback.' }
    $Map = 'c8m2_subway'
}
Assert-Campaign6Map $root $Map
$flags = Get-Campaign6ServerFlags -Network $Network -Players $Players -Port $Port -Map $Map -Welcome $welcome
if ($Action -eq 'Smoke') {
    & (Join-Path $repo 'tests\integration\dedicated.ps1') -ServerRoot $root -ClientRoot $ClientRoot -Flags $flags -Players $Players -Port $Port
    return
}
Write-Host "SRCDS | $Map | $Players survivors | UDP $Port | -insecure (trusted players only)"
if ($Network -eq 'Local') {
    Write-Host "Local only. After the map loads, open Campaign6.exe and paste: connect 127.0.0.2:$Port"
} else {
    Write-Host 'LAN only. Paste the line for your shared network into Campaign6.exe or the game console:'
    Write-Campaign6Addresses -Port $Port
}
if ($Preview) {
    Write-Host "Preview only: srcds.exe $($flags -join ' ')"
    return
}
Write-Host 'In the server console: status shows the roster. Use sv_shutdown during play to stop after everyone leaves.'
Write-Host 'Do not use quit with players still connected.'
# This is the interactive SRCDS console, independent of the game client.
Push-Location -LiteralPath $root
try { & $exe @flags } finally { Pop-Location }
