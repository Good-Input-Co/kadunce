#!/usr/bin/env bash
# A window carried by its title bar, or by the top bar its application draws
# itself, to a display whose Board has held nothing yet goes there. One that
# needs more than that display has goes back where it was. The same for a
# finger, either way between the displays, on a workspace not used yet, and for
# a display whose size changed while it held nothing, or that was plugged in
# since. Another finger down while one carries puts the window back.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board empty: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, output, drawn, frame}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
# It stands where it was shown to land.
landed() { jq -e --argjson at "$place" '. as $w | $at != null and ([$w.x, $w.y, $w.width, $w.height] | [., $at] | transpose | all((.[0] - .[1]) | fabs < 24))' <<<"$(probe windowGeometry "$(idOf "$1")")"; }
on() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" 'first(.applications[] | select(.windowId == $id)) | .output'; }
# Takes the window named to the middle of a display, by its title bar or,
# where it has none, by a press its application answers by moving.
carry() {
    local title=$1 to=$2 by=${3:-title} hand=${4:-pointer} x y ex ey
    read -r ex ey < <(kad workspaceContext | jq -r --arg to "$to" '.displayContext.displays[] | select(.name == $to) | .geometry | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
    probe activateWindowId "$(idOf "$title")" >/dev/null; sleep .6
    if [[ $by == own ]]; then
        read -r x y < <(probe windowGeometry "$(idOf "$title")" | jq -r '"\(.x + .width / 2 | floor) \(.y + 20 | floor)"')
        client armMoveOf "$title" >/dev/null
    else
        read -r x y < <(probe titleBarOf "$(idOf "$title")" | jq -r '"\(.x | floor) \(.y | floor)"')
    fi
    if [[ $hand == pointer ]]; then probe pointer "$x" "$y"; sleep .2; probe contactButton true; else probe down 61 "$x" "$y"; fi >/dev/null
    sleep .2
    go "$hand" $((x + 40)) $((y + 20)); sleep .2
    go "$hand" $(((x + ex) / 2)) $(((y + ey) / 2)); sleep .1
    go "$hand" "$ex" "$ey"; sleep .5
    # Where it is shown to land, while it is still held.
    place=$(board boardState | jq -c --arg id "$(idOf "$title")" 'first(.[] | select(.id == $id)) | .place')
    if [[ -n ${KADUNCE_EMPTY_PICTURES:-} ]]; then python3 /root/ppm.py 0 0 2560 1600 "$KADUNCE_EMPTY_PICTURES-$title-$to.ppm"; fi
    if [[ ${5:-} == another ]]; then probe down 62 "$ex" $((ey + 200)); sleep .1; probe motion 62 "$ex" $((ey + 210)); probe up 62; sleep .1; fi >/dev/null
    if [[ $hand == pointer ]]; then probe contactButton false; else probe up 61; fi >/dev/null
    sleep .3
    said=$(kad workspaceContext | jq -r '.notice.kind // ""')
    sleep 1.3
}
go() { if [[ $1 == pointer ]]; then probe contactMotion "$2" "$3"; else probe motion 61 "$2" "$3"; fi >/dev/null; }
# A workspace nothing has been opened on, and a window on one display there.
fresh() {
    qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.createDesktop "$1" "Work $1" >/dev/null; sleep .3
    qdbus6 org.kde.KWin /KWin org.kde.KWin.setCurrentDesktop $(($1 + 1)) >/dev/null; sleep 1
    probe pointer "$3" 400 >/dev/null
    client titledCompanion "$2" 400 480; sleep 1
    probe serverDecorate "$(idOf "$2")" >/dev/null; sleep .4
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay --type bool true
kwriteconfig6 --file kaduncerc --group Board --key WholeViews --type bool true
probe pointer 1900 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
for display in Virtual-0 Virtual-1; do board setBoard "$display" true >/dev/null; done; sleep .4
for title in Stays Wide Own; do client titledCompanion "$title" 400 480; sleep 1; done
for title in Stays Wide; do probe serverDecorate "$(idOf "$title")" >/dev/null; done; sleep .6
check "all on the monitor" is "$(on Stays) $(on Wide) $(on Own)" "Virtual-1 Virtual-1 Virtual-1"
client companionMinimumSize Wide 1500 480 >/dev/null; sleep .8
carry Wide Virtual-0
check "too wide for the other display, it goes back" is "$(on Wide)" Virtual-1
check "and no place is shown for it there" is "$place" null
check "and a note says why" is "$said" refused
carry Own Virtual-0 own
check "one with its own top bar goes to a display with no cards yet" is "$(on Own)" Virtual-0
check "where it was shown to land" landed Own
carry Own Virtual-1 own
check "and back" is "$(on Own)" Virtual-1
carry Stays Virtual-0
check "one by its title bar goes there too" is "$(on Stays)" Virtual-0
carry Own Virtual-0 own
check "and to a display with a card" is "$(on Own)" Virtual-0

fresh 1 Finger 1900
at=$(probe windowGeometry "$(idOf Finger)" | jq -c '[.x, .y, .width, .height]')
carry Finger Virtual-0 title finger another
check "another finger puts it back" is "$(on Finger) $(probe windowGeometry "$(idOf Finger)" | jq -c '[.x, .y, .width, .height]')" "Virtual-1 $at"
carry Finger Virtual-0 title finger
check "a finger takes one to a display not used on this workspace" is "$(on Finger)" Virtual-0
check "which showed where it lands" landed Finger
fresh 2 Back 600
carry Back Virtual-1
check "and the other way, to a monitor not used on it" is "$(on Back)" Virtual-1
check "which showed it too" landed Back
fresh 3 Broad 1900
client companionMinimumSize Broad 1500 480 >/dev/null; sleep .8
carry Broad Virtual-0
check "too wide for one not used yet, it goes back" is "$(on Broad) $place" "Virtual-1 null"

# Scaled while it holds nothing, the display has half the room it had.
fresh 4 Room 1900
client companionMinimumSize Room 900 480 >/dev/null; sleep .6
kscreen-doctor output.Virtual-0.scale.2 >/dev/null 2>&1; sleep 2
carry Room Virtual-0
check "made smaller while empty, it is too small now" is "$(on Room)" Virtual-1
kscreen-doctor output.Virtual-0.scale.1 >/dev/null 2>&1; sleep 2
carry Room Virtual-0
check "and as large as before, it takes it" is "$(on Room)" Virtual-0

kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
fresh 5 Plugged 600
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3
carry Plugged Virtual-1
check "one plugged in since takes it" is "$(on Plugged)" Virtual-1
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board empty: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a window carried to a display with no cards goes there, unless it is too small for it'
