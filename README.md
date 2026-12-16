<p align="center">
  <img src="docs/media/mark.svg" width="88" alt="Campaign6 rescue badge">
</p>

<h1 align="center">Campaign6 for Left 4 Dead 2</h1>

<p align="center">
  <b>Play all 14 campaigns with 3, 5 or 6 survivors.</b><br>
  Host a private game, share an invite and see the whole team on your HUD.
</p>

<p align="center">
  <a href="https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/Campaign6-Windows.zip"><img src="https://img.shields.io/badge/Download_for_Windows-Free-b8ea60?style=for-the-badge&amp;labelColor=142a31" alt="Download Campaign6 for Left 4 Dead 2 on Windows"></a>
</p>

<p align="center">
  <a href="https://github.com/krivokhatko/left4dead2-campaign6/releases/latest"><img src="https://img.shields.io/github/v/release/krivokhatko/left4dead2-campaign6?color=b8ea60" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-63bcb2" alt="MIT license"></a>
  <a href="https://donatello.to/hw-pass"><img src="https://img.shields.io/badge/Donate-Donatello%20%E2%99%A5-ffb000" alt="Support the author on Donatello"></a>
</p>

<p align="center">
  <img src="docs/media/safe-room.svg" width="100%" alt="Campaign6 illustration: survivors 4 crossed out and replaced by 6 on a safe room wall.">
</p>

<p align="center">
  <b><a href="#play-on-windows">Play on Windows</a></b> ·
  <a href="#what-changes">What changes</a> ·
  <a href="#build-and-host">Dedicated servers</a> ·
  <a href="SECURITY.md#verify-a-release">Verify a download</a> ·
  <a href="https://github.com/krivokhatko/left4dead2-campaign6/issues/new/choose">Report a game</a>
</p>

Bring two friends and play without a fourth bot, or make room for a fifth
and sixth player. Pick a campaign from **Dead Center** to **The Last Stand**.
The host counts as one survivor. Bots fill the open places until friends join.

Playing the first game? Use [Campaign6 for the original Left 4 Dead](https://github.com/krivokhatko/left4dead-campaign6).
The two downloads have the same filename but are **not interchangeable**.

## Play on Windows

1. Install [Left 4 Dead 2 on Steam](https://store.steampowered.com/app/550/). Start it once, then close the game. Leave Steam running.
2. Download [**Campaign6-Windows.zip**](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/Campaign6-Windows.zip) and select **Extract All**. Keep the `plugin` folder next to `Campaign6.exe`.
3. Open **Campaign6.exe** and choose one of the options below. Everyone can use the same player ZIP. No installer or source code required.

| Goal | In the launcher |
| --- | --- |
| Join | Paste the full invite and click **Join campaign**. Confirm the plug-in warning if shown. |
| Host on a trusted LAN | Pick **Host on LAN**, campaign, team size and adapter. Start the game. LAN mode has no password. |
| Host over the Internet | Choose **Host via Internet** and enter your reachable public IPv4 address. UDP must reach port 27015 on your PC. The launcher does not change firewall or router settings. |
| Join a dedicated server | Paste the invite or LAN address into **Join a game**. The server does not take up a player slot. |

<p align="center">
  <img src="docs/host.png" width="580" alt="The L4D2 LAN launcher with Dead Center and six players selected">
</p>

The launcher copies the host's invite when the game starts. **Copy invite** reuses the
same password. Share it privately; codes can appear in process arguments, the
clipboard, console history or logs. Wait for the map to load before joining.
Internet invites use `setinfo c6invite CODE; connect IP:PORT`. The
server checks the code before admitting a player, avoiding the
[stalled L4D2 password dialog](https://github.com/ValveSoftware/Source-1-Games/issues/3416).
Quit L4D2 before switching servers: userinfo can carry the code to another server.
See [the player handout](src/launcher/README.txt). Windows builds are
[unsigned](docs/code-signing.md). You can [verify the ZIP](SECURITY.md#verify-a-release)
against its checksum and GitHub build attestation.

### Why does L4D2 warn about VAC?

Campaign6 is a native plugin for **private play only**. It explicitly launches
with `-insecure`. A warning naming Campaign6 is expected during that session.
For VAC-secured matchmaking, quit the game completely, let the launcher remove
its temporary DLL and start normally from Steam. If interrupted, launch the
same build and exit normally. The launcher recognizes and removes its intact
temporary invite scripts after an interrupted session.
It leaves edited or renamed files alone. A persistent developer install has a
separate uninstall command below.

No Metamod, SourceMod, L4DToolZ, Steam launch-option changes or replacement
game binaries are needed. The launcher removes only its own matching files.

## What changes

- Direct-connect co-op, survivor limits, bot filling and chapter restoration.
  New five- and six-player teams normally get distinct character IDs. Zoey
  and Louis join the sequel cast; original-cast maps repeat their models.
  **The Passing** reuses Rochelle and Ellis so the scripted survivors
  keep their own identities. On five- and six-player hosts, taking over
  a bot or handing control back keeps the outgoing survivor's character.
  Defibrillators target the owner of the selected body, even when
  two teammates look alike.
- The Windows plugin lays out teammate panels and adds missing Tab rows by
  player index. The game's chapter highlight cards remain stock.
- The server recognizes stock finales. It adds rescue points only when it
  finds a supported four-position group. If one extra position disappears,
  the server can replace it without duplicating the remaining one. After
  the game chooses who escaped, the server corrects overlapping or misplaced
  passengers. The end credits still rank four players per statistic;
  those lists are not the evacuation roster.
- This targets Campaign, not public matchmaking, other modes, split-screen
  HUDs or custom maps. See [the issue review and test results](docs/testing.md).

**What we've tested:** six survivors reached the rescue vehicle and the game
reported a win on No Mercy, Crash Course and The Passing in controlled tests
with bots. A full campaign with six independent human players is still
unverified. [Tell us how your game went](https://github.com/krivokhatko/left4dead2-campaign6/issues/new/choose).

## Build and host

Use the [latest release](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest)
for the standalone Windows and Linux server plugins and the source ZIP.
This version targets Steam client **26770911** and dedicated server
**26770943** (app 222860), game **2.2.4.3**. Commands below run from
the source root. Hosts can select individual chapters as well as campaigns.

### Windows

Windows: Visual Studio 2022 C++ x86 tools, Windows SDK, .NET Framework build
tools and PowerShell. Python 3 is used for independent package tests.

```powershell
.\eng\Package-Windows.ps1
python tests/check_package.py build/Campaign6-Windows.zip --compare-build --plugins
python -m unittest discover
```

For Windows SRCDS, run the following on a fresh checkout. This installs
SteamCMD and Valve app 222860 under `build\`, separate from the Steam client.

```powershell
.\eng\Dedicated.ps1 -Action Setup
.\eng\Dedicated.ps1 -Action Check
.\eng\Dedicated.ps1 -Action Menu
```

After setup, [Start Dedicated Server.cmd](eng/Start%20Dedicated%20Server.cmd)
opens the menu. **Local** binds to `127.0.0.2`; join via `connect 127.0.0.2:27015`.
For a trusted LAN use the LAN choice. `.\eng\Dedicated.ps1 -Action Uninstall`
removes this project's server plugin and matching welcome files, not Valve's
installation.

### Linux dedicated server

Use the [Linux i386 plugin](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/campaign6_server.so)
or build it with `bash eng/build-linux.sh` on x86-64 Ubuntu 24.04 with
`g++-multilib`. The build writes `build/campaign6_server.so`.

1. Stop SRCDS. From the server root, check `sha256sum -c /path/to/Campaign6/server/valve.sha256` using the [manifest](server/valve.sha256) from the matching release. Stop if a file differs.
2. Put `campaign6_server.so` in `left4dead2/addons/` and [campaign6.cfg](server/campaign6.cfg) in `left4dead2/cfg/`.
3. On a **trusted LAN**, add these arguments to your SRCDS launch command. This example has no password. Load the plugin before the map.

```text
-game left4dead2 -console -insecure -nomaster -campaign6 -c6players 6 +sv_lan 1 +exec campaign6.cfg +plugin_load left4dead2/addons/campaign6_server +map c1m1_hotel coop
```

Choose `-c6players 3`, `5` or `6`. Check `plugin_print` and `status` in the
server console, then join the server's LAN address from the Windows launcher.

### Source-only client workflow

The portable launcher **does not need these steps**. With Steam running
and the game closed, developers can install a persistent test plugin, preview
a chapter or run a host, then remove that build. Supply
`-GameRoot 'D:\path\to\Left 4 Dead 2'` on each command to target a test copy.

```powershell
.\eng\build.cmd
.\eng\Campaign6.ps1 -Action Install
.\eng\Campaign6.ps1 -Action Play -Map c14m2_lighthouse -Players 5 -Preview
.\eng\Campaign6.ps1 -Action Menu
.\eng\Campaign6.ps1 -Action Uninstall
```

See [the port plan](docs/port.md) for supported builds and the revalidation
process. The releases contain no Valve game data.

[Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [MIT license](LICENSE) · [Support development](https://donatello.to/hw-pass)
