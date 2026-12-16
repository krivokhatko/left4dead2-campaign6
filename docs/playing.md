# Play with friends

Everyone needs [Left 4 Dead 2 on Steam](https://store.steampowered.com/app/550/).
Use the [Windows player ZIP](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest/download/Campaign6-Windows.zip)
on each PC to see the full team. You don't need a dedicated server, mod loader
or changes to Steam launch options.

## Get ready

1. Run Left 4 Dead 2 from Steam once. Close the game and leave Steam signed in.
2. Select **Extract All** on the ZIP. Keep `Campaign6.exe` and the `plugin` folder together.
3. Open **Campaign6.exe**. If it can't find the game, select **Browse** and choose `left4dead2.exe` in your Steam library.

The launcher should say **Left 4 Dead 2**. The [first game's launcher](https://github.com/krivokhatko/left4dead-campaign6)
has the same filename but won't work here. Windows builds are [unsigned](code-signing.md).
You can [verify the download](../SECURITY.md#verify-a-release) before opening it.

## Join a friend

1. Wait for the host to load the map.
2. Select **Join a game**, paste the **whole invite** and select **Join campaign**.
3. If the game shows a warning naming Campaign6, confirm it for this private session.

Give the game a few seconds to hand you a survivor. The host sets the team
size. For a LAN server you can also enter the IPv4 address and port.
An empty invite opens the game console instead of joining.

## Host a game

Choose **3**, **5** or **6** survivors, including yourself. For four players,
use the regular Steam game. You don't have to
wait for everyone: bots fill empty slots. When you exit the game, the session
ends for everyone. For a host that can stay online without you, use a
[dedicated server](dedicated-server.md).

| Same home network | Different networks |
| --- | --- |
| <img src="host.png" alt="Host on LAN with Dead Center and six survivors selected"> | <img src="media/internet.png" alt="Host via Internet with an example address"> |
| Pick **Host on LAN**, choose your Wi-Fi or Ethernet address and click **Host campaign**. Use a trusted network: there is no password. | Pick **Host via Internet**, enter the public IPv4 address your friends can reach and click **Host with password**. |

The launcher copies the invite when the game starts. Send it privately.
To copy it again, open Campaign6 from the taskbar and select **Copy invite**.
This keeps the same code. If the invite leaks, exit the game and host a new one.

### Internet connections

Friends must be able to reach your PC on **UDP port 27015**. Your router
may need port forwarding. The launcher doesn't change router or firewall
settings. If your router already forwards a different external port to
27015 on your PC, include that port in the address, for example
`203.0.113.25:27100`. Changing the address changes only the invite.

If a friend can't join, check that the map is loaded, the address is
reachable from their network and the invite is from **this session**.
Copying just the address leaves out the Internet game's access code.

## During a campaign

- **Roster:** hold **Tab** to see everyone. A guest who joins from the normal game console without Campaign6 may not see the whole team.
- **Familiar faces:** Zoey and Louis can join the sequel cast. Original campaigns reuse some models. The Passing repeats Rochelle and Ellis so the other survivors can still appear in the story.
- **Credits:** each statistic lists up to four players, even when all six escaped. Chapter highlights also keep the game's usual layout.

## Return to regular play

Campaign6 is for **private games with trusted friends**. Valve Anti-Cheat
(VAC) is off in these sessions. Quit Left 4 Dead 2 completely before joining
another server: the game can send the previous invite code to that server.
Let the launcher finish cleanup, then start the game from Steam for matchmaking.

To remove the portable launcher, delete its extracted folder after a normal exit.
If the game or launcher was interrupted, launch the same version and exit normally
to clean up its temporary files. It leaves edited files alone.

## Troubleshooting

| Message or symptom | What to do |
| --- | --- |
| Plugin missing or changed | Extract the whole ZIP into a fresh folder. Don't mix files from different releases. |
| Unsupported Steam build | Check the [supported builds](testing.md#supported-builds) and [latest release](https://github.com/krivokhatko/left4dead2-campaign6/releases/latest). A game update may need a new Campaign6 build. |
| Another session is in progress | Close the running game and let the previous launcher finish before trying again. |
| A teammate is missing from the display | Confirm you're using the L4D2 launcher, not a regular Steam launch. Split-screen HUDs aren't supported. |

[Report a game or launcher issue](https://github.com/krivokhatko/left4dead2-campaign6/issues/new/choose).
Please leave out invite codes, addresses, Steam IDs and raw logs.
