# Compatibility and tests

Campaign6 supports private **Campaign** games with **3, 5 or 6 survivors**.
It doesn't target public matchmaking, Versus, Survival, custom maps or
split-screen displays.

## Supported builds

| Component | Platform | Steam app | Build |
| --- | --- | --- | --- |
| Player and in-game host | Windows x86 | 550 | 26770911 |
| Dedicated server | Windows x86 or Linux i386 | 222860 | 26770943 |

The supported game version is **2.2.4.3**. A Steam update can change
the interfaces used by the plugin. Check for a [compatible release](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest)
rather than replacing the version checks.

## Coverage and limits

**These checks use one Steam account and bots.** A full campaign with
five or six independent human players, simultaneous reconnects and
individual Steam achievement credit remain unverified.

| Area | Verified behavior |
| --- | --- |
| Campaigns | The [catalog](../server/campaigns.txt) covers all 14 campaigns and 57 chapters. Rescue position groups were checked on all 14 finales. Completing a finale is a separate test. |
| Teams | Windows hosts and Linux dedicated servers keep the selected 3, 5 or 6 slots across map changes. Windows guests see the full roster on Windows and Linux hosts. |
| Invites | A private Linux host rejects an invalid code and accepts a valid one. A rejected invite doesn't reset a later chapter before the first player joins. |
| Safe rooms | On No Mercy, the subway-to-sewers transition restores all five saved bots, their identities and tagged health without adding replacement bots. |
| Bot handoffs and AFK | Taking control of Zoey and Louis preserves character, model and health. The idle test uses two local player slots and four bots to verify the correct bot takes over and returns control. This doesn't test a split-screen HUD. |
| Defibrillators | On No Mercy and The Passing, the begin and use events identify the intended survivor for two consecutive revivals, including look-alike teammates. |
| Launcher | The Windows checks cover invite validation, matching the client DLL, interrupted cleanup, competing launches and preserving edited files. |

### Six-survivor evacuations

The tests advance the finale, suppress combat and place the team in the
boarding area. The game must report **six escaping survivors**, assign
**six distinct rescue positions** and fire **`finale_win`** for that map.
The tests don't simulate a full campaign or prove bots can reach the
vehicle unaided during combat.

| Finale | Host tested | Additional check |
| --- | --- | --- |
| No Mercy | Windows and Linux | Each passenger has a separate helicopter position, even with duplicate models. |
| Crash Course | Windows | All six positions belong to the truck. A separate Linux test removes an extra position and checks its replacement. |
| The Passing | Windows | All six passengers have distinct places. The three scripted survivors keep their own outro positions. |

The other eleven finales have **position checks**, not verified six-person
evacuations. Closing credits list up to four players per statistic and
cannot confirm who escaped.

## Reproduce

[Build the project](building.md) first. The [CI workflow](../.github/workflows/build.yml)
runs offline builds, unit tests, package verification and link checks.
The game tests below are optional and require installed Steam game files.

### Windows

Use a separate client copy. Leave Steam running and close the game.
Run from the source root. The last command inside `try` also requires
[Windows dedicated server setup](dedicated-server.md#windows). Skip it
if testing only the in-game host.

```powershell
.\build\windows-release\LauncherTests.exe .\build\campaign6.dll --steam-check
$client = 'D:\Tests\Left 4 Dead 2'
.\eng\Campaign6.ps1 -Action Install -GameRoot $client
try {
    foreach ($n in 3,5,6) {
        .\eng\Campaign6.ps1 -Action Smoke -GameRoot $client -Players $n
    }
    foreach ($test in 'Checkpoint','Handoff','Idle') {
        .\eng\Campaign6.ps1 -Action $test -GameRoot $client -Players 6
    }
    foreach ($map in 'c8m5_rooftop','c6m3_port','c9m2_lots') {
        .\eng\Campaign6.ps1 -Action Evacuation -GameRoot $client -Players 6 -Map $map
    }
    .\eng\Dedicated.ps1 -Action Smoke -ClientRoot $client -Players 6 -Port 27191
} finally {
    .\eng\Campaign6.ps1 -Action Uninstall -GameRoot $client
}
```

The tests run on loopback. The [idle](../tests/integration/idle.nut) and
[evacuation](../tests/integration/evacuation.nut) scripts use local test
commands, not normal host settings. If interrupted, close the test game
before restoring settings. Don't post raw logs from `build/`.

### Linux

Use a clean SRCDS installation and a SteamCMD directory containing
`linux32/steamclient.so`. Run from the source root:

```bash
bash tests/integration/linux-smoke.sh /path/to/app-222860 /path/to/steamcmd
```

This script builds the plugin, checks the server files and runs the
3/5/6 map-change checks and Crash Course position recovery on loopback.
The Linux No Mercy evacuation requires a Windows guest and is not part
of this script.

[Report a playtest](../CONTRIBUTING.md#playtests-and-bug-reports) · [How it works](how-it-works.md)
