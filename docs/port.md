# L4D2 port plan

Preserve the Campaign6 host/join workflow while isolating the second game's
files, binaries, settings and paid infrastructure.

| Stage | Implementation | Verification |
| --- | --- | --- |
| Isolate | Independent Git roots, release archives and local build trees. | No first-game settings or binary fallback. |
| Pin | App 550 Win32 build **26770911** and app 222860 Win32/Linux i386 build **26770943**, version **2.2.4.3**. | Hash game files before launch; check module identity in the plugin. |
| Port gameplay | Rebind the native interfaces for L4D2, set Campaign limits, handle both casts and preserve saved bots. | Tests with one human, open slots filled by bots, a safe room and clean map shutdown. |
| Port presentation | WinForms host/join, guest-only mode, native teammate rows and Tab; map-specific rescue groups. | Actual client HUD bindings and separate guest runs. |
| Package | Windows player archive, dedicated server builds and separate AWS launcher. | Offline package checks and local game runs. |
| Field validation | Takeovers, complete finales and a paid cloud session. | [Real EC2 join and local six-survivor evacuations verified](testing.md); simultaneous independent human players still need a group. |

[The catalog](../server/campaigns.txt) supplies titles and 57 chapters. Each
first map goes into the C# launcher. PowerShell checks individual chapters
against both the catalog and the mounted game directories. The
[host profile](../server/campaign6.cfg) is shared by local and cloud hosts.

The native host installs per-object, map-lifetime overrides for the human
limit and checkpoint team count. Only the saved-bot comparison sees an
adjusted count. The Director still owns transition state, health, items and
bot selection. A dead, empty or transitioning team does not trigger a fill.
For more than four players the host enables the game's survivor preload
before map load, checks the selected model is actually cached and restores
the old setting on unload. `survivors.hpp` checks the pinned bot methods,
reads each playable survivor's character (including dead players), and
assigns an unused ID to a newly added bot. The two extra IDs are 5 and 7.
The Passing is the exception: reserve the alternate actors for map scripts.
Do not infer the campaign cast from a loaded model once both are cached.

On larger teams, subscribe to the two server-side replacement events for
the active map. Resolve the outgoing and incoming user IDs immediately:
the old bot can already be spectating, and its slot can be reused before
the next poll. Restore only a mismatched playable ID and its precached
model on the receiving survivor. Leave health, equipment and ownership to
the Director. Remove the listener on deactivation. The virtual destructor
in this interface requires unsized delete with SRCDS's Linux libstdc++.

Defibrillator targeting needs more than distinct playable IDs. In the
original cast, the server translates the death model's 5/7 back to 1/2.
The Passing already has duplicate IDs. For those cases, associate the
new death model's serial-bearing handle with the victim user ID at
`player_death`, correct a misplaced body and transfer the claim on
replacement. Use a private copy of the defibrillator method table for
start, continuation and completion. Each call temporarily makes just
that owner match the game's lookup key and restores the fields on return.
The game still performs the use, cancellation and revival. Don't guess a
target for a missing or ambiguous claim. Other casts, items and trios
do not use the override.

Rejecting an invite briefly wakes an empty private dedicated server. On
later chapters, the plugin defers hibernation after rejection so the
engine cannot reset the campaign before the first player joins. It restores
the setting once a human is present or the plugin deactivates. Normal
post-game hibernation and the AWS expiry timers are unchanged.

Guests only load the display. The HUD adds native panels without extending
fixed arrays. A stale or duplicate stock slot is moved out of view until
the game rebinds it; three valid rows suffice to populate the remaining
one or two. HUD logs show effective bindings, with zero for unused panels.
Cleanup uses VGUI handles. Tab reconciles player indices, not
names or character slots. The L4D1 chapter-results layout is not compatible
with L4D2; those highlight cards remain stock.

Rescue positions are selected by map and entity group. Four-seat matches are
extended at pair midpoints. Extra points follow their anchor. Track their
Order values (5 and 6) separately from the four originals to retry a
partial addition. An unknown or repeated order, or anything other than
four original anchors, prevents further additions.

Position count alone does not prove boarding. After `finale_vehicle_leaving`,
check the actual player position handles on the next simulation frame.
Only if the number of positioned living team-2 players agrees with the
game's escape count, move duplicates or out-of-group assignments into
unused rescue positions with the game's own position setter. Don't
change the map's spawn points, NPCs, trigger, win condition or credit.

## Updating a build

Do not refresh pins alone. Revalidate the interfaces in `src/plugin/`,
including slot order, layouts, module identifiers, callback lifetimes and
the checkpoint comparison, event listener ABI, player character offset
and model/character setters on both sides of a handoff. Recheck the
death-model type, entity handles, teleport, defibrillator table sizes
and callbacks, survivor position handle and setter. Update
`build.hpp`, `linux_build.hpp` and the Linux server manifest. Rerun
[the tests](testing.md), then hash the tested Linux release plugin and
update `eng/linux-release.sha256`. Follow the [release checks](../CONTRIBUTING.md#publishing-a-release).
The separate AWS bundle has its own cache key and checksum. Only sync
the pin when that bundle uses the identical verified artifact.
