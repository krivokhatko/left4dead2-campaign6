#!/bin/bash
# Opt-in: test a clean Linux installation of Steam app 222860 on loopback.
set -euo pipefail
if (( $# != 2 )); then
    echo "Usage: bash tests/integration/linux-smoke.sh SERVER_DIR STEAMCMD_DIR" >&2
    exit 2
fi
server=$(realpath "$1")
steamcmd=$(realpath "$2")
test -f "$steamcmd/linux32/steamclient.so"
cd "$(dirname "$0")/../.."
root=$PWD
bash eng/build-linux.sh
cd "$server"
sha256sum -c "$root/server/valve.sha256"
mkdir -p left4dead2/addons
mod=$(mktemp --suffix=.so left4dead2/addons/c6probeXXXXXXXX)
trap 'rm -f "$mod"' EXIT
cp "$root/build/campaign6_server.so" "$mod"
chmod 700 "$mod"
profile="$root/server/campaign6.cfg"
cfg=$(mktemp --suffix=.cfg left4dead2/cfg/c6probeXXXXXXXX)
trap 'rm -f "$mod" "$cfg"' EXIT
cat "$profile" >"$cfg"
# Query effective settings on both maps without modifying server.cfg.
awk 'NF && $1 != "//" {keys=keys $1 ";"} END {print "alias c6_check \"" keys "\""}' "$profile" >>"$cfg"
# Keep Steam's per-run cache on the native Linux filesystem, not a WSL mount.
home=$(mktemp -d /tmp/campaign6-test.XXXXXXXX)
trap 'rm -f "$mod" "$cfg"; rm -rf -- "$home"' EXIT
export HOME=$home
mkdir -p "$HOME/.steam/sdk32"
ln -sfn "$steamcmd/linux32/steamclient.so" "$HOME/.steam/sdk32/steamclient.so"
ulimit -c 0
for seats in 3 5 6; do
    log="$root/build/linux/smoke-$seats.log"
    echo "Testing $seats players: $log"
    LD_LIBRARY_PATH="$PWD/bin:$PWD" timeout 45 ./srcds_linux -game left4dead2 -console \
        -insecure -nomaster -campaign6 -ip 127.0.0.1 -port 27182 -c6players "$seats" \
        +sv_lan 1 +exec "${cfg##*/}" +plugin_load "${mod%.so}" \
        +map c1m1_hotel coop +wait 36 +status +c6_check \
        +changelevel c8m5_rooftop +wait 36 +status +c6_check +quit </dev/null >"$log" 2>&1
    while read -r key value; do
        [[ -z "$key" || "$key" == // ]] && continue
        if [[ $(grep -Fc "\"$key\" = \"$value\"" "$log") -lt 2 ]]; then
            echo "Missing profile setting: $key $value" >&2
            exit 1
        fi
    done <"$profile"
    grep -q '^map *: c1m1_hotel' "$log"
    grep -q '^map *: c8m5_rooftop' "$log"
    test "$(grep -c '^os *: Linux Dedicated' "$log")" = 2
    test "$(grep -c "^players .*($seats max).*unreserved" "$log")" = 2
    test "$(grep -c "^\[Campaign6\] coop: humans=$seats gameSlots=$seats .*survivor_limit=$seats visible=$seats lobbyOnly=0" "$log")" = 2
    echo "Passed: $seats slots on both maps and clean exit."
done

# A simple seat count also passed when Crash Course put both additions in
# the starting room. Check the actual move parents, not just the log count.
mkdir -p left4dead2/scripts/vscripts
probe=$(mktemp --suffix=.nut left4dead2/scripts/vscripts/c6probeXXXXXXXX)
trap 'rm -f "$mod" "$cfg" "$probe"; rm -rf -- "$home"' EXIT
cat >"$probe" <<'NUT'
local seat = null, count = 0, anchors = {}, first = null;
local checkingRepair = "c6Removed" in getroottable();
while ((seat = Entities.FindByName(seat, "campaign6_rescue")) != null) {
    if (!first) first = seat;
    if (checkingRepair && (seat.GetOrigin() - ::c6Removed).Length() < 0.1)
        printl("C6 truck check: recovered original midpoint");
    local parent = seat.GetMoveParent();
    if (parent && parent.GetName() == "truck_teleports")
        anchors[parent.GetEntityIndex()] <- true;
    ++count;
}
printl("C6 truck check: " + count + " seats on " + anchors.len() + " truck anchors");
if (!checkingRepair && first) {
    ::c6Removed <- first.GetOrigin();
    first.Kill();
    printl("C6 truck check: removed one extra seat");
}
NUT
log="$root/build/linux/smoke-truck.log"
LD_LIBRARY_PATH="$PWD/bin:$PWD" timeout 60 ./srcds_linux -game left4dead2 -console \
    -insecure -nomaster -campaign6 -ip 127.0.0.1 -port 27182 -c6players 6 \
    +sv_lan 1 +sv_cheats 1 +sb_all_bot_game 1 +plugin_load "${mod%.so}" \
    +map c9m2_lots coop +wait 190 +sb_add +wait 190 +script_execute "${probe##*/}" \
    +wait 190 +script_execute "${probe##*/}" \
    +quit </dev/null >"$log" 2>&1
test "$(grep -c '^C6 truck check: 2 seats on 2 truck anchors' "$log")" = 2
test "$(grep -c '^C6 truck check: removed one extra seat' "$log")" = 1
test "$(grep -c '^C6 truck check: recovered original midpoint' "$log")" = 1
echo "Passed: both extra seats follow the escape truck, including after losing one."
