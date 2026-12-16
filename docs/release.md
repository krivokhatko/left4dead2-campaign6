## Play Left 4 Dead 2 with 3, 5 or 6 survivors

[**Download Campaign6-Windows.zip**](https://github.com/krivokhatko/left4dead2-campaign6/releases/download/v1.0.0/Campaign6-Windows.zip) · [Player guide](https://github.com/krivokhatko/left4dead2-campaign6/blob/v1.0.0/README.md#play-on-windows) · [Dedicated servers](https://github.com/krivokhatko/left4dead2-campaign6/blob/v1.0.0/README.md#build-and-host)

This is the first public Campaign6 release for **Left 4 Dead 2**. It is a separate download from [Campaign6 for the original Left 4 Dead](https://github.com/krivokhatko/left4dead-campaign6).

1. Start Steam, then close Left 4 Dead 2. Extract the entire Windows ZIP.
2. Open **Campaign6.exe**. Keep the included `plugin` folder next to it.
3. Pick **Host on LAN** or **Host via Internet** and choose a campaign and team size. Friends paste the full invite into **Join a game** once the map loads.

### What's included

- All 14 stock campaigns. Play as a trio without a fourth bot, or add a fifth and sixth survivor. Bots cover open slots.
- Windows teammate panels and a Tab scoreboard for the whole team.
- Survivor identity across bot handoffs, defibrillator targeting for look-alike survivors and extra rescue positions for larger teams.
- Windows and Linux dedicated server plugins. The server itself takes no survivor slot.

**Private play only.** Use trusted invites. Campaign6 sessions run with `-insecure` (VAC off). Quit the game completely before switching servers or restarting from Steam for matchmaking. Requires Left 4 Dead 2 on Steam, Windows client **26770911** or dedicated server **26770943**.

### What was tested

Controlled bot tests verified idle and return, reviving the selected survivor, and six distinct passengers through the win event on **No Mercy**, **Crash Course** and **The Passing**. These were staged evacuations, not full campaigns with six human players. End credits still list four players per statistic. [Test details and limits](https://github.com/krivokhatko/left4dead2-campaign6/blob/v1.0.0/docs/testing.md)

### Choose your download

| File | Use |
| --- | --- |
| **Campaign6-Windows.zip** | Players and listen hosts. Includes the launcher, client plugin and instructions. |
| **Campaign6-v1.0.0-source.zip** | Source, tests, build scripts and server tools. |
| **campaign6.dll** | Windows client and listen-server plugin, already in the player ZIP. |
| **campaign6_server.dll** | Windows dedicated server plugin. |
| **campaign6_server.so** | Linux i386 dedicated server plugin. |
| **SHA256SUMS** | Checksums for both ZIPs and all three plugins. |

GitHub Actions builds and attests the five downloads. Windows files are not code-signed. No Valve game files are included. [Verify a release](https://github.com/krivokhatko/left4dead2-campaign6/blob/v1.0.0/SECURITY.md#verify-a-release) · [Code signing policy](https://github.com/krivokhatko/left4dead2-campaign6/blob/v1.0.0/docs/code-signing.md) · [Support development](https://donatello.to/hw-pass)
