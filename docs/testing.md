# Campaign6 validation

## Public release 1.0.0

The first public release carries the 0.1.5 gameplay code. The Windows
launcher and both DLLs were rebuilt as 1.0.0.0. The launcher tests checked
the installed Steam client. The release Linux build (Ubuntu 24.04, GCC 13
multilib) passed the 3/5/6 loopback checks on two maps and the Crash
Course truck recovery test on SRCDS. Its [digest](../eng/linux-release.sha256)
is specific to that build. Earlier local builds used a separate toolchain.

The dated results below describe development builds. In particular, the
controlled six-person evacuations are not tests of six independent accounts.

## Idle, defibrillators and finale departures, 16 December 2026 (0.1.5)

Plan: test the real idle path rather than another forced swap; distinguish
the player from the model during a revival; then follow each passenger
through a map-driven departure and wait for the game's win event.

| Case | Reproduction and result |
| --- | --- |
| AFK, Dead Center | A lone client couldn't go idle. Reconnected with a second local player slot, then used `go_away_from_keyboard` and `spec_next` as Zoey, then Louis. Both times the idle bot belonged to the correct spectator for seven seconds and control returned with the same character, model and tagged HP. Two active players plus four bots became one active player, one spectator and five survivor bots. **No new AFK bug reproduced.** Split screen is used to supply a second slot, not to test split-screen HUD support. |
| [Wrong defibrillator target](https://forums.alliedmods.net/showthread.php?t=353173), The Passing | Two dead Rochelles left two bodies at one spot. Using a defibrillator on a dead Ellis with another Ellis alive spawned the living Ellis at 50 HP instead. After the fix, the higher-index bot could be revived first, then the other one. Both use events identified the intended user and all six retained their models and IDs. |
| Wrong target, No Mercy | Distinct IDs alone were insufficient. Extra Zoey and Louis left bodies at the living teammates' positions. Moving only the death model still revived the wrong Zoey. The fixed build revived 5 and 7 in order, leaving the original pair alone. A Dead Center control with distinct characters didn't need a correction. |
| No Mercy helicopter | Six `ESCAPED` lines and a win masked two shared seats. Both Zoeys occupied one position and both Louises another. Clearing the names only redirected them to unrelated positions. The fix leaves names intact and corrects the two passengers after the Director's assignments. |
| Crash Course truck | All six escaped but some were attached to points outside `truck_teleports`. The retest corrected two assignments and verified six different truck positions. |
| The Passing car | All six passengers got distinct positions without a correction. Francis, Louis and Zoey remained on team 4 at their own outro marks. |

All three Windows finale tests checked the six-person departure count,
six different occupied rescue positions, and `finale_win` on the expected
map. They suppress combat, advance finale stages or trigger the car-ready
relay and place the team inside the boarding trigger. They do **not**
fabricate escape or win events. This verifies the evacuation, not bot
navigation through combat, an entire campaign, six separate PCs or Steam
achievements. The stock client requests four entries per statistic in
`scripts/stats_crawl.txt` and has four row slots per category. Those
rankings can show different subsets of the six; they aren't a headcount.

Linux SRCDS under WSL passed 3/5/6, the truck recovery probe, and a
separate No Mercy evacuation with a Windows guest and five bots. For the
guest run the server plugin came from the AWS ZIP. An adapted probe
ran the item inputs on the remote client and the death and finale checks
on the server. Linux verified both targets, two corrected positions,
six distinct occupied helicopter seats and the win. No EC2 launch.

## Game changelog and third-party review, 16 December 2026 (0.1.4)

Plan: compare reports with the pinned game, reproduce on isolated copies,
fix the native host rather than install another mod, then retest both
platforms before updating the AWS release pin.

| Lead | Result |
| --- | --- |
| [Survivor Identity Fix](https://forums.alliedmods.net/showthread.php?t=280539) and [5+ player co-op](https://github.com/forgotten893/Left-4-Dead-2-5-Player-Coop) | **Reproduced on Windows.** On Dead Center, taking Zoey's bot transferred its 85 HP but left the human as Nick, alongside another Nick. Taking Louis next also lost his ID. The host now copies the outgoing identity on the game's replacement events, in both directions. The Handoff test marks each survivor with different HP and checks all six IDs, models and HP before, between and after taking Zoey and Louis, then again after the team settles. |
| [Inconsistent survivor display after joining](https://github.com/ValveSoftware/Source-1-Games/issues/3101) | **Related client issue, not an extra survivor.** The packaged Windows guest took Zoey on a private Linux host under WSL. The server had teammates 2, 3, 4, 6, 7; the stock HUD still included departed slot 5. The plugin dropped both missing rows. The retest showed stock 7, 3, 4 and added 2, 6. The game still owns the stock bindings. |
| [Rescue Vehicle Multi](https://github.com/fbef0102/L4D1_2-Plugins/blob/master/l4d2_rescue_vehicle_multi/readme.md) | **Related failure reproduced by fault injection.** Removing one added truck position on Linux left only five. The previous count also confused three original points plus one extra with four originals. The updated Crash Course test removes one extra, waits for recovery and verifies the original midpoint and two distinct truck parents. This tests recovery, not the frequency of lost seats or a completed escape. |
| [Valve's update history](https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&enddate=1767254400&feed=steam_updates&headlines=0) | Valve fixed missing avatars on rejoin and a Scavenge escape issue. Neither is the same as a wrong playable ID on a bot handoff or a missing fifth/sixth seat. Keep stock rejoin and finale logic. The No Mercy checkpoint restored five saved bots with the complete ID mask, without fresh additions. |
| [Valve's June Linux revision](https://store.steampowered.com/oldnews/?appgroupname=Left+4+Dead+2&appids=500%2C550&feed=steam_community_announcements&headlines=0) and [November 24 update](https://store.steampowered.com/news/app/550/view/678516281836568613) | Already on the [November client build](https://steamdb.info/patchnotes/26770911/) and matching dedicated release. No Valve pins changed. A first build of the new listener required a newer C++ runtime than Linux SRCDS ships. Rebuilt with unsized delete; the real Linux host loaded the plugin and passed 3/5/6 on both maps. |

Windows listen-server smoke tests passed at 3/5/6 on both casts. A
separate Windows guest joined Windows SRCDS on the No Mercy subway and
followed it to the rooftop with five teammate bindings and six rescue
points. For the Linux guest retest, the server plugin came from the AWS
ZIP. We compared all five HUD indices against the actual server roster.

These tests use one human and bots. They do not establish six-human
reconnect or idle behavior, defibrillator targeting, or finale credit.
The Passing still intentionally repeats IDs. The 0.1.4 checks are local,
not another paid deployment.

## Third-party issue review, 16 December 2026 (0.1.3)

These reports were leads, not instructions to install other mods. The
checks used clean app 550 and 222860 copies and the native plugin.

| Report | Finding and verification |
| --- | --- |
| [Five-player co-op: duplicate survivors and portraits](https://github.com/forgotten893/Left-4-Dead-2-5-Player-Coop) | Reproduced three Bills on Blood Harvest. The engine ignored bot preferences after filling its four slots. The host now sets both model and character on each **new** bot. A Dead Center run showed six different IDs and models. Tab originally showed Rochelle and Ellis for Zoey and Louis; screenshots after the fix showed matching portraits on Dead Center and No Mercy. |
| [MultiSlots setup: identity collisions, AFK, revival, transitions and The Passing](https://github.com/fbef0102/Game-Private_Plugin/blob/main/Tutorial_%E6%95%99%E5%AD%B8%E5%8D%80/English/Game/L4D2/8%2B_Survivors_In_Coop/README.md) | On No Mercy, six IDs (0, 1, 2, 3, 5, 7) and 77 HP each survived a real subway-to-sewers checkpoint. Original-cast models and names can still repeat. The Passing port test kept Rochelle and Ellis on the playable team instead of borrowing scripted NPC identities. Character-based collisions remain possible there. |
| [Rescue Vehicle Multi: extra survivors left behind](https://github.com/fbef0102/L4D1_2-Plugins/blob/master/l4d2_rescue_vehicle_multi/readme.md) | On Crash Course, the old code reported six while adding both positions at spawn. On Windows and Linux the new points followed two different `truck_teleports` anchors. Checked position groups on all 14 stock finales, including spawning Death Toll's boat template locally. This tests placement, **not** completed evacuations or credit rolls. |
| [Unexpected extra bot on join](https://github.com/ValveSoftware/Source-1-Games/issues/3101) | Defer fill on a takeover command or while a player has no character. Unit tests cover a changing roster and replacement of a missing identity. No overfill observed with one human. |
| [Empty co-op servers revert to chapter one](https://forums.alliedmods.net/showthread.php?p=2617210) | On Frankfurt EC2, rejecting an invite reset Crash Course from chapter 2 to chapter 1 **before anyone played**. With the fix, a bad invite was rejected and the packaged Windows client then joined `c9m2_lots` with five teammate panels. Linux reported one human, five bots, six alive and `characters=0xaf`. The public Steam query still timed out. |
| [SteamCMD Linux installation failure](https://github.com/ValveSoftware/steam-for-linux/issues/11522) | Fresh anonymous installation initially reported missing configuration, then succeeded on retry with all pinned files verified. The AWS installer already retries. No platform override or personal Steam login needed. |

The log field `characters` is a bit per occupied ID, not a player count.
With one human and bots, expect `0x2f` at five or `0xaf` at six on the
normal test maps. The Passing intentionally shows `0x0f`. This does not
prove every idle handoff, defibrillator target or multi-human reconnect;
those still need group testing. The tests don't patch unrelated Versus,
custom-map or SourceMod-specific behavior.

## Launcher cleanup and EC2 retest, 16 December 2026 (Kyiv)

The packaged Windows **0.1.2** launcher joined the unchanged, pinned Linux
**0.1.1** server in Frankfurt on The Last Stand (junkyard, Normal). The
server rejected the incorrect invite, then admitted the correct one and
reported one human, five bots and six alive. The guest HUD bound five
teammates. The temporary DLL and invite files were gone after exit.

The launcher tests also simulate an interrupted join, retry after an edited
config, two competing launches and a failed startup. Only an intact script
with a matching filename and cleanup marker is eligible for recovery.

## Private games and real EC2, 16 December 2026 (Kyiv)

The Windows 0.1.1 player ZIP and Linux 0.1.1 server were tested with Steam
client build 26770911 and dedicated build 26770943. The test used a separate
Windows client directory, not the regular Steam installation.

| Test | Observed |
| --- | --- |
| Private Windows listen server, bound to loopback | One human and five bots in the hotel, subway, atrium and rooftop. Both finale maps reported six rescue positions. |
| Linux private server under WSL | A rejected connection followed by a valid one filled all six slots. The invite check also activated on both sides of a hotel-to-rooftop map change. Linux 3/5/6 smoke tests passed again. |
| Frankfurt EC2, Dead Center hotel, Normal | A wrong 20-character invite returned an explicit rejection. The correct invite loaded the map. The server reported one human, five bots and six alive. All five teammate panels were visible on Windows after confirming the plug-in warning. |
| Cleanup | The launcher removed its temporary config and DLL. Both disposable EC2 sessions were terminated and checked for remaining disks, interfaces and schedules. The temporary L4D2 stack reached DELETE_COMPLETE. |

The original stock password dialog stalled even with a valid code. The fix
uses a server-side invite check and a temporary console script, because
this game rejected the two startup arguments of `+setinfo`. A2S_INFO timed
out even during a working session. The actual join, not the query, verified
Internet connectivity. The test did not use six independent human accounts,
play through a campaign or wait for automatic expiry.

An early Windows stress test forced a map change while the first map was
still loading and the game exited with code 100. Waiting for the full roster
before changing maps passed, including the same pair of finales.

## Local validation, 15 December 2026

| Test | Observed |
| --- | --- |
| Windows client and dedicated installation | All 57 catalog maps present in both installations. The installed Steam app 550 passed the launcher check. |
| Windows listen, 3 / 5 / 6 | Dead Center hotel to No Mercy subway. Exact survivor counts on both maps. HUD and Tab at 5 and 6. |
| Extracted Windows package | Launched Dead Center atrium, six survivors, Tab, six rescue positions and removal of the versioned DLL after exit. |
| Windows checkpoint, 6 | No Mercy subway to sewers via safe-room logic. Five saved bots restored without a fresh fill; five distinct teammate bindings after loading. |
| Windows dedicated plus separate client, 6 | Local connection, guest-only HUD, subway to rooftop, six rescue positions and clean exits. |
| Linux dedicated, 3 / 5 / 6 | SRCDS under WSL, hotel to rooftop, profile, slot limits and clean exit. |
| Windows guest joining Linux dedicated, 6 | WSL NAT connection. Both casts, six human slots, six-row Tab, five HUD bindings including two extra rows when only three stock rows were assigned. Six rooftop rescue positions. |
| Private Linux startup | The Last Stand junkyard with generated password, active plugin and game socket verified in isolation. A2S_INFO timed out locally, including on a server the client successfully joined. |

These runs used a single human client and bots, not six human accounts.
Position counts do not prove an evacuation. Test takeovers, wipes, reconnects,
late-spawning vehicles and complete finales with a play group.

## Reproduce

Use a clean, separate client copy with Steam running and other games closed.
Logs and settings under `build/` may contain personal information.

```powershell
.\eng\Package-Windows.ps1
.\build\windows-release\LauncherTests.exe .\build\campaign6.dll --steam-check --preview
python -m unittest discover
python tests/check_package.py build/Campaign6-Windows.zip --compare-build --plugins

$client = 'D:\Tests\Left 4 Dead 2'
.\eng\Campaign6.ps1 -Action Install -GameRoot $client
try {
    foreach ($n in 3,5,6) {
        .\eng\Campaign6.ps1 -Action Smoke -GameRoot $client -Players $n
    }
    .\eng\Campaign6.ps1 -Action Checkpoint -GameRoot $client -Players 6
    .\eng\Campaign6.ps1 -Action Handoff -GameRoot $client -Players 6
    .\eng\Campaign6.ps1 -Action Idle -GameRoot $client -Players 6
    foreach ($map in 'c8m5_rooftop','c6m3_port','c9m2_lots') {
        .\eng\Campaign6.ps1 -Action Evacuation -GameRoot $client -Players 6 -Map $map
    }
    # After Dedicated.ps1 -Action Setup:
    .\eng\Dedicated.ps1 -Action Smoke -ClientRoot $client -Players 6 -Port 27191
} finally {
    .\eng\Campaign6.ps1 -Action Uninstall -GameRoot $client
}
```

Checkpoint, Handoff, Idle and Evacuation use local test commands. Idle
reconnects to the same listen server with a second local slot. Evacuation
also tests two defibrillations on the rooftop and port. Normal hosts
use `sv_cheats 0`. If interrupted, wait for the test game
to exit before restoring backed-up settings.

```bash
bash eng/build-linux.sh
bash tests/integration/linux-smoke.sh /path/to/app-222860 /path/to/steamcmd
```

Use a clean installation with `linux32/steamclient.so`. This script uses a
temporary home, config and plugin and binds only to loopback. Its final
Crash Course test uses a temporary VScript and local test commands to
check the parent entities of the two added seats before and after repair.
