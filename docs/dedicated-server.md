# Dedicated servers

Use a dedicated server to host a private campaign without running the game
on the host PC. It takes **no player slot**. To play and host on the same PC
without a separate server, use the [Windows launcher](playing.md#host-a-game).

Use the [supported build](testing.md#supported-builds) of Left 4 Dead 2
Dedicated Server (SRCDS, Steam app **222860**). The [release](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest)
includes the Windows and Linux plugins. Get the matching **source ZIP** for
the scripts, [host profile](../server/campaign6.cfg) and Linux checksums.
The player ZIP is for clients, not dedicated servers.

Both examples below run with VAC off and **no password**. Use them only on
the same PC or a trusted LAN. For a private Internet game with a code, see
[Host a game](playing.md#host-a-game).

## Windows

The setup script builds the plugin locally. Install the [Windows build tools](building.md#windows)
and run these commands in PowerShell from the extracted source root:

```powershell
.\eng\Dedicated.ps1 -Action Setup
.\eng\Dedicated.ps1 -Action Check
.\eng\Dedicated.ps1 -Action Menu
```

**Setup** downloads SteamCMD and installs the server under `build\dedicated`,
separate from your Steam client. **Check** verifies the server, plugin and
welcome files. For later launches, open [Start Dedicated Server.cmd](../eng/Start%20Dedicated%20Server.cmd).

Choose a campaign, chapter and team size in the menu:

- **This PC only:** open Campaign6 on the same PC and paste `connect 127.0.0.2:27015`.
- **Trusted LAN:** send friends the line the server prints for your shared network.

To select a chapter directly, use its [map name](../server/campaigns.txt):

```powershell
.\eng\Dedicated.ps1 -Action Run -Network LAN -Players 6 -Map c8m2_subway
```

If you maintain your own SRCDS installation, use the [Windows server DLL](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/campaign6_server.dll)
in `left4dead2\addons\` and the profile and launch arguments below instead
of the setup script.

## Linux

Use the [Linux i386 plugin](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/campaign6_server.so)
or [build it locally](building.md#linux). With the server stopped, run
`sha256sum -c /path/to/Campaign6/server/valve.sha256` from the server root.
Use the [manifest](../server/valve.sha256) for your release. If any check
fails, stop and check the server version.

## Existing server setup

1. Stop SRCDS. Put `campaign6_server.so` (Linux) or `campaign6_server.dll` (Windows) in `left4dead2/addons/`.
2. Copy [campaign6.cfg](../server/campaign6.cfg) to `left4dead2/cfg/`. This sets up direct Campaign joins, voice and network defaults. The plugin alone doesn't load it.
3. Add these arguments to your server launch command. Choose `-c6players 3`, `5` or `6` and load the plugin **before** the map.

```text
-game left4dead2 -console -insecure -nomaster -campaign6 -c6players 6 +sv_lan 1 +exec campaign6.cfg +plugin_load left4dead2/addons/campaign6_server +map c1m1_hotel coop
```

## Check the game and shut down

Run `plugin_print` and `status` in the server console. Look for Campaign6,
the expected map and the selected player limit. After the map loads,
join with the server's LAN IPv4 address and port in **Join a game**.
Use the `[Campaign6]` roster lines to count survivors, including bots.

Use `sv_shutdown` during play to stop after everyone leaves. An empty
server can reset to chapter one. Stop the server before updating files.

To remove a scripted Windows install, run
`.\eng\Dedicated.ps1 -Action Uninstall`. This removes the matching plugin
and welcome files, not Valve's installation. For a manual install, remove
the Campaign6 launch arguments and the files you added.
