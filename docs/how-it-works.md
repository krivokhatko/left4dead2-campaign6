# How Campaign6 works

Campaign6 uses a native Source plugin. The host controls the team and
rescue positions. Windows clients draw their own teammate panels and
scoreboard. A guest runs only the display code. No Metamod, SourceMod,
L4DToolZ or replacement game binaries are required.

## Launcher and invites

The [launcher](../src/launcher/Game.cs) checks the Steam files and its
bundled DLL against the hashes embedded at build time. It loads a
versioned copy under `left4dead2/addons` and starts a private session with
`-insecure`. It doesn't change the user's Steam launch options.

The [catalog](../server/campaigns.txt) contains 14 campaigns and 57 chapters.
The portable launcher starts each campaign on its first map. The PowerShell
tools also accept individual chapters and check that the map is installed.
The [host profile](../server/campaign6.cfg) supplies the shared settings.

LAN invites use `connect IP:PORT`. Internet invites use
`setinfo c6invite CODE; connect IP:PORT`. The launcher validates the address
and code before writing a temporary join script. In private mode the host
[checks the code](../src/plugin/invite.hpp) at connection time instead of
using the [stock password dialog](https://github.com/ValveSoftware/Source-1-Games/issues/3416).
The code can persist in game memory, so players should quit before changing servers.

A rejected invite can wake an empty dedicated server. On later chapters
the plugin temporarily defers hibernation to prevent a reset to chapter
one before anyone joins. It restores the setting when a human joins or
the plugin deactivates. This does not preserve an abandoned session.

On exit the launcher removes its own matching plugin and temporary invite.
After an interruption the same build can clean up intact files on the next
normal run. It leaves changed or unrecognized files alone. A [source
install](building.md#run-a-specific-chapter-on-windows) is separate.

## Team size and transitions

The [host](../src/plugin/plugin.cpp) applies the selected human limit and
survivor count for Campaign mode (`coop`). [Roster logic](../src/plugin/campaign.hpp)
counts dead survivors as occupied slots. It adds one bot at a time to a
settled team, not during a takeover, transition or team wipe. An idle
player who has already played isn't treated as a new arrival.

The [checkpoint override](../src/plugin/checkpoint.hpp) adjusts the count
only for the game's four-player check when restoring saved bots. This lets
a trio stop at three and larger teams restore a fifth and sixth survivor.
The Director still controls health, inventory and bot selection.

## Characters and revivals

[Survivor assignment](../src/plugin/survivors.hpp) uses playable character
IDs, not portraits. On larger teams, the host preloads models and checks
that a model is available before assigning it. During a bot takeover or
return, the host resolves both user IDs immediately and preserves the
outgoing survivor's character and model.

| Campaign cast | Extra survivors | Why appearances can repeat |
| --- | --- | --- |
| Sequel cast | Zoey and Louis (IDs 5 and 7) | Six distinct playable characters are available. |
| Original cast | Zoey and Louis | The game uses the same models for different IDs. |
| The Passing | Rochelle and Ellis | The other three survivors are reserved for the map's scripted roles. |

On original-cast maps the game maps death-model IDs 5 and 7 to 1 and 2.
The Passing already has duplicate IDs. In these cases the [defibrillator
logic](../src/plugin/defib.hpp) records the body's entity handle and victim's
user ID at `player_death`, corrects a misplaced body and transfers ownership
on a handoff. For a known target, the item's start, continuation and finish
calls temporarily match only that owner, then restore the fields. The game
still handles cancellation and revival. Ambiguous claims don't trigger a
correction.

Related community reports: [identity during bot swaps](https://forums.alliedmods.net/showthread.php?t=280539)
and [wrong defibrillator targets](https://forums.alliedmods.net/showthread.php?t=353173).

## Team display

The Windows [HUD](../src/plugin/hud.hpp) adds native panels for missing
teammates without enlarging the game's fixed arrays. Stale or duplicate
rows stay hidden until the game rebinds them. The [Tab scoreboard](../src/plugin/scoreboard.hpp)
matches players by index, not name or character. Chapter highlights and
the four-row statistics in the closing credits are unchanged.

This distinction matters when a [teammate disappears from the display](https://github.com/ValveSoftware/Source-1-Games/issues/3101):
compare the server roster with the panel bindings before assuming a slot is empty.

## Rescue vehicles

[Finale rules](../src/plugin/finale.hpp) identify the rescue group by map
and entity name. With exactly four original anchors, the host adds the
needed positions between them. Each follows its anchor, including on
moving vehicles. The host tracks extra positions 5 and 6 separately so
it can replace a missing one. Unknown or duplicate orders prevent additions.

The game decides who escapes. On the frame after `finale_vehicle_leaving`,
the host compares positioned living survivors with the game's escape
count. If the counts agree, it moves passengers sharing a position or
assigned outside the rescue group to unused places. It doesn't change the
boarding trigger, scripted actors, win condition or credit.

The [evacuation checks](testing.md#six-survivor-evacuations) distinguish
[missing rescue positions](https://github.com/fbef0102/L4D1_2-Plugins/blob/master/l4d2_rescue_vehicle_multi/readme.md)
from two passengers sharing a position.

## Updating a build

The plugin depends on the [supported game builds](testing.md#supported-builds).
A new checksum alone doesn't establish compatibility.

1. Revalidate module identities, interface layouts, virtual method order and callback lifetimes on Windows and Linux. Check the checkpoint comparison, replacement events, model and character setters, death-model handles, item callbacks and rescue position setter. Check the Windows HUD and scoreboard bindings.
2. Update the [Windows pins](../src/plugin/build.hpp), [Linux pins](../src/plugin/linux_build.hpp) and [SRCDS manifest](../server/valve.sha256) for the verified builds. Rebuild the launcher with the matching DLL.
3. [Run the tests](testing.md#reproduce), verify the Linux plugin on SRCDS and follow the [release checks](../CONTRIBUTING.md#publishing-a-release).
