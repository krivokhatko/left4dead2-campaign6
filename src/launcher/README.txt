CAMPAIGN6  |  Left 4 Dead 2 for Windows
=======================================

Extract the entire ZIP. Keep Campaign6.exe and the plugin folder together.
You need Left 4 Dead 2 installed in Steam. No compiler, Python,
PowerShell script or dedicated server is needed to play.

JOIN
1. Sign in to Steam and close Left 4 Dead 2.
2. Open Campaign6.exe. If needed, browse to Steam's left4dead2.exe.
3. Paste the host's full invite and select Join campaign.
   Confirm the plug-in warning if shown. No password dialog is needed.

You can also leave the field blank to open the game console. Enter the
host's commands there. Only use trusted invites and disposable game codes.
The launcher removes its temporary c6join_*.cfg file on exit. Internet
invites use setinfo c6invite. The code stays in game memory and can be
sent to another server if you switch games without restarting L4D2.
Quit L4D2 completely before connecting to any other server.

HOST ON LAN
Select Host on LAN and pick the campaign and team size. Check that the
address is on the same network as your friends, then Host campaign.
The launcher copies your LAN invite when the game starts. Send it to
your friends. They can join when the map has loaded.
LAN games have no password. Use only on a trusted network.

HOST VIA INTERNET
1. Select Host via Internet and pick a campaign and team size. You count
   as one of the three, five or six survivors.
2. Type the public IPv4 address that your friends can reach. You can
   include an external port, for example 192.0.2.10:27100.
3. Select Host with password. The launcher copies the invite when the
   game starts. Send the whole line privately. It includes a new
   password for this game. Friends can join when the map has loaded.

To copy an invite again or to change the address, open the launcher
from the taskbar and select Copy invite. This keeps the same password.

Friends must be able to reach your PC on UDP 27015. The address changes
the invite only. The launcher does not change router or firewall
settings. Exiting the game ends the session for everyone.

EXIT
Quit the game normally. The launcher removes its temporary plugin from
left4dead2\addons when the game exits. Closing the launcher during play
minimizes it instead. If interrupted, close the game, then launch the
same version and exit normally to clean up. This also removes intact
temporary invites left by version 0.1.2 or later. Edited files are left
alone. Delete the extracted folder to remove the launcher.

L4D2 may warn that Campaign6 prevents joining VAC-secured servers.
That is expected in a private session (-insecure). Exit the game completely
and launch from Steam to return to regular matchmaking. No Steam launch
options or antivirus settings need to be changed.

Supported Steam game: Left 4 Dead 2 (app 550), Windows build 26770911.
