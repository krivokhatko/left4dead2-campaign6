# Run via .\eng\Campaign6.ps1. All tests run on loopback.
param(
    [Parameter(Mandatory)][string]$GameRoot,
    [Parameter(Mandatory)][string[]]$Flags,
    [ValidateSet(3,5,6)][int]$Players = 6,
    [ValidateSet('Smoke','Checkpoint','Handoff','Idle','Evacuation')][string]$Action = 'Smoke',
    [string]$Map,
    [int]$Port = 27015
)
$ErrorActionPreference = 'Stop'
$Checkpoint = $Action -eq 'Checkpoint'
$Handoff = $Action -eq 'Handoff'
$idleTest = $Action -eq 'Idle'
$evacuation = $Action -eq 'Evacuation'
if (($idleTest -or $evacuation -or $Handoff) -and $Players -ne 6) { throw "$Action requires -Players 6." }
if ($evacuation -and $Map -notin 'c8m5_rooftop','c6m3_port','c9m2_lots') {
    throw 'Use -Map c8m5_rooftop, c6m3_port or c9m2_lots for Evacuation.'
}
. (Join-Path $PSScriptRoot 'host-profile.ps1')
$game = Join-Path $GameRoot 'left4dead2'
$console = Join-Path $game 'console.log'
$backup = Join-Path $PSScriptRoot ('..\..\build\smoke-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $backup | Out-Null
$settings = @('cfg\config.cfg','cfg\video.txt','cfg\videodefaults.txt','serverconfig.vdf')
foreach ($name in $settings) {
    $item = Join-Path $game $name
    if (Test-Path -LiteralPath $item) { Copy-Item -LiteralPath $item -Destination $backup }
}
if (Test-Path -LiteralPath $console) {
    Move-Item -LiteralPath $console -Destination (Join-Path $backup 'console.log')
}
$scoreName = 'c6score_' + [Guid]::NewGuid().ToString('N')
$scoreFile = Join-Path $game "cfg\$scoreName.cfg"
$probe = Join-Path $game "scripts\vscripts\$scoreName.nut"
try {
    $Flags += @('-ip','127.0.0.1','-windowed','-w','800','-h','600','-nosound','-nojoy','-condebug',
                '+sv_lan','1','+engine_no_focus_sleep','0','+fps_max','120')
    if ($Handoff -or $idleTest -or $evacuation) {
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $probe))
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot "$Action.nut") -Destination $probe
    }
    if ($idleTest -or $evacuation) {
        $chapter = if ($idleTest) { 'c1m1_hotel' } else { $Map }
        Write-Host "Testing $Action on $chapter with six local survivors ..."
        @'
sv_cheats 1
sb_stop 1
director_no_mobs 1
director_no_specials 1
director_no_bosses 1
nb_delete_all infected
'@ | Set-Content -LiteralPath $scoreFile -Encoding Ascii
        $Flags += @('+map',$chapter,'coop','+wait','3050','+exec',$scoreName)
        if ($idleTest) {
            # A lone human cannot idle. A second loopback slot lets the
            # game run the real idle transition without another Steam PC.
            Add-Content -LiteralPath $scoreFile -Encoding Ascii -Value @(
                'sb_all_bot_game 1','ss_enable 1',"connect_splitscreen localhost:$Port 2")
            $Flags += @('+wait','4200','+sb_all_bot_game','0')
        }
        # L4D2 can reuse the first +wait value for every subsequent +wait.
        # The probe quits on success; keep a bounded fallback for errors.
        $Flags += @('+script_execute',$scoreName) + (@('+wait','3050') * 7) + @('+quit')
    } elseif ($Handoff) {
        Write-Host 'Testing bot takeovers on loopback with distinct health values ...'
        # Repeated +sb_takecontrol arguments on the command line can all
        # use the first name. Execute the two distinct swaps from one cfg.
        @"
sv_cheats 1
sb_stop 1
script_execute $scoreName
sb_takecontrol Zoey
script_execute $scoreName
sb_takecontrol Louis
script_execute $scoreName
"@ | Set-Content -LiteralPath $scoreFile -Encoding Ascii
        $Flags += @('+map','c1m1_hotel','coop','+wait','3000','+exec',$scoreName,
                    '+wait','3000','+script_execute',$scoreName,'+quit')
    } elseif ($Checkpoint) {
        Write-Host 'Testing the Subway safe room on loopback with local test commands ...'
        # Cross the starting boundary first. Warping straight from one
        # checkpoint to the other skips the Director's start-area event.
        @'
sv_cheats 1
sv_logfile 0
sv_logecho 1
log on
director_no_mobs 1
director_no_specials 1
director_no_bosses 1
nb_delete_all infected
sb_stop 1
ent_fire player sethealth 77
ent_fire checkpoint_exit unlock
ent_fire checkpoint_exit open
setpos 3190 2930 40
alias c6close "ent_fire checkpoint_entrance unlock; ent_fire checkpoint_entrance close; ent_fire prop_door_rotating_checkpoint close"
'@ | Set-Content -LiteralPath $scoreFile -Encoding Ascii
        $Flags += @('+map','c8m2_subway','coop','+wait','1500','+exec',$scoreName,
                    '+wait','55','+warp_all_survivors_here','+wait','130','+warp_all_survivors_to_checkpoint',
                    '+wait','130','+c6close','+wait','200','+status',
                    '+wait','2500','+status','+wait','2400','+quit')
    } else {
        # Execute the real Tab binding through a uniquely named config.
        New-Campaign6ProfileProbe $scoreFile
        Add-Content -LiteralPath $scoreFile -Value '+showscores' -Encoding Ascii
        Write-Host 'Testing both survivor casts and a changelevel on 127.0.0.1 ...'
        $Flags += @('+map','c1m1_hotel','coop',
                '+wait','2900','+status','+changelevel','c8m2_subway','+wait','2100',
                '+exec',$scoreName,'+wait','250','+status','+quit')
    }
    $p = Start-Process -FilePath (Join-Path $GameRoot 'left4dead2.exe') -ArgumentList $Flags -WorkingDirectory $GameRoot -WindowStyle Hidden -PassThru
    $timeout = if ($Checkpoint -or $evacuation -or $idleTest) { 480000 } else { 300000 }
    if (!$p.WaitForExit($timeout)) {
        throw "Game still running. Close the test game before restoring the files in $backup."
    }
    if ($p.ExitCode -ne 0) { throw "Test exited with code $($p.ExitCode)." }
    $log = Get-Content -LiteralPath $console
    if ($Action -eq 'Smoke') { Assert-Campaign6HostProfile $console -Samples 1 }
    $log | Select-String '\[Campaign6\]|MaxPlayers\s+:|players : |^C6 ' | ForEach-Object { Write-Host $_.Line }
    $limits = "coop: humans=$Players gameSlots=$Players .*survivor_limit=$Players visible=$Players lobbyOnly=0"
    $alone = "1 humans, $Players survivors \($($Players-1) bots, $Players alive\)"
    # More than four bodies isn't enough. The extra IDs must also survive
    # the safe room on original-cast maps, where models alone are ambiguous.
    if ($Players -eq 5) { $alone += ' characters=0x2f' }
    if ($Players -eq 6) { $alone += ' characters=0xaf' }
    if ($log -match "(?:^|\s)$($Players+1) survivors \(") { throw 'Unexpected extra survivor' }
    if ($evacuation) {
        if ($Map -eq 'c6m3_port') { $alone = $alone.Replace('0xaf','0x0f') }
        $checks = @('Network: IP 127\.0\.0\.1', $limits, $alone)
        if ($Map -ne 'c9m2_lots') {
            $checks += @('C6 defib target 1: OK','C6 defib 1: OK','C6 defib target 2: OK','C6 defib 2: OK')
        }
        $checks += @('C6 finale: started','C6 finale: six escaped','C6 passengers: six distinct rescue positions',
                     "C6 finale: won $Map",'Stock settings restored')
    } elseif ($idleTest) {
        $checks = @('Network: IP 127\.0\.0\.1',$limits,'2 humans, 6 survivors \(4 bots, 6 alive\) characters=0xaf',
                    'C6 idle 5: OK','C6 return 5: OK','C6 idle 7: OK','C6 return 7: OK','Stock settings restored')
    } elseif ($Handoff) {
        $checks = @('Network: IP 127\.0\.0\.1', $limits, $alone, 'C6 handoff 1: OK',
                    'C6 handoff 2: OK','C6 handoff 3: OK','C6 handoff 4: OK','Stock settings restored')
    } elseif ($Checkpoint) {
        $next = Select-String -LiteralPath $console -Pattern 'Level: c8m3_sewers' | Select-Object -First 1
        if (!$next) { throw 'The safe room did not advance to Sewer.' }
        $chapterLog = $log[$next.LineNumber..($log.Count-1)]
        if ($chapterLog -match '\[Campaign6\] Adding' -or
            @($chapterLog -match 'Survivor bot restored after map transition').Count -ne ($Players-1)) {
            throw 'Expected every bot to be restored, not a fresh replacement.'
        }
        $checks = @('Network: IP 127\.0\.0\.1', $limits, $alone, 'Preparing player entities for changelevel',
                    'Level: c8m3_sewers', $limits, $alone, 'Stock settings restored')
    } else {
        $checks = @('Network: IP 127\.0\.0\.1', $limits, $alone,
                    'Stock settings restored', 'Level: c8m2_subway',
                    $limits, $alone)
        if ($Players -gt 4) { $checks += "Scoreboard: $Players survivors" }
        $checks += 'Stock settings restored'
    }
    $step = 0
    foreach ($line in $log) {
        if ($line -match $checks[$step]) { $step++ }
        if ($step -eq $checks.Count) { break }
    }
    if ($step -ne $checks.Count) { throw "Missing test step: $($checks[$step])" }
    if ($idleTest -or $evacuation) { Write-Host "$Action passed."; return }
    if ($Handoff) {
        # The pre-swap layout can be complete even when a stale stock
        # binding leaves the final HUD short of two teammates.
        $finalHud = $log -match '\[Campaign6\] HUD ' | Select-Object -Last 1
        if (!(Test-Campaign6Hud $finalHud $Players)) { throw 'Incomplete HUD after bot takeovers.' }
        Write-Host 'Both takeovers preserved characters, models, health and the full HUD.'
        return
    }
    # Count distinct, live teammate bindings across stock and added panels.
    if ($Players -eq 3) { Write-Host "Trio roster and map change verified."; return }
    $verified = 0
    $chapter = 0
    foreach ($line in $log) {
        if ($line -match '\[Campaign6\] Level: ') { $chapter++; continue }
        if ($verified -eq ($chapter-1) -and (Test-Campaign6Hud $line $Players)) {
            $verified++
        }
    }
    if ($verified -lt 2) { throw "Incomplete teammate HUD in chapter $($verified+1)" }
    Write-Host 'Campaign6 in-game smoke test passed.'
} finally {
    if (Test-Path -LiteralPath $probe) { Remove-Item -LiteralPath $probe }
    if (Test-Path -LiteralPath $scoreFile) { Remove-Item -LiteralPath $scoreFile }
    if (!(Get-Process -Name left4dead2 -ErrorAction SilentlyContinue)) {
        if (Test-Path -LiteralPath $console) {
            Move-Item -LiteralPath $console -Destination (Join-Path $backup 'test.log')
        }
        foreach ($name in ($settings + 'console.log')) {
            $original = Join-Path $backup (Split-Path -Leaf $name)
            if (Test-Path -LiteralPath $original) {
                Copy-Item -LiteralPath $original -Destination (Join-Path $game $name) -Force
            }
        }
    }
    Write-Host "Local backup and test log: $backup"
}
