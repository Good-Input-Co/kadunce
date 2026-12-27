#!/usr/bin/env bash
# The display chosen for cards is unplugged itself. Its cards go together to
# the one that takes its place, also where KWin last had one of them on a
# third display with these two, and that third display goes on showing the
# card it showed.
#
# On the way there none of them stands on the third display, where a late answer
# of its application could leave it: the session log says which took each in.
#
# Needs the tablet fixture with three displays. Every check is reported, so a
# failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
source "$(dirname "${BASH_SOURCE[0]}")/carry-waits.bash"
log="$(dirname "$XDG_RUNTIME_DIR")/session.log"
taken_by_third() { grep -ac 'Board on "Virtual-1" takes' "$log"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board chosen gone: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, tier, behind, frame}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
open() {
    client titledCompanion "$1" 500 400; settled .5
    probe sendCaptionToOutput "$1" "$2" >/dev/null; settled .5
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1

kad setDisplaySizing Virtual-1 solo; sleep .3
open 'Third A' Virtual-1; open 'Third B' Virtual-1
kad setDisplaySizing Virtual-1 ''; kad setDisplaySizing Virtual-2 connected; sleep .3
open 'Set E' Virtual-2; open 'Set F' Virtual-2; open 'Set G' Virtual-2
e=$(idOf 'Set E') f=$(idOf 'Set F') g=$(idOf 'Set G')
probe activateWindowId "$g" >/dev/null; settled .5
probe keyHeld 31 1 125 42 >/dev/null; settled .8
shape() { board boardState | jq -c --arg e "$e" --arg f "$f" --arg g "$g" '
    [.[] | select(.id == $e or .id == $f or .id == $g)] | [([.[].output] | unique | join(" ")), ([.[] | select(.behind)] | length)]'; }
# The cards that stand in sight on the third display.
third() { probe windowFacts | jq -c '[.[] | select(.output == "Virtual-1" and (.hidden | not) and .x >= 1280 and .x < 2560 and .y >= 0 and .y < 800) | .caption]'; }
check "a Stack beside a card there" is "$(shape)" '["Virtual-2",1]'

# KWin remembers one of them on the third display while the first two are all
# there is.
kad setSpreadDisplay Virtual-0; settled .5
kscreen-doctor output.Virtual-2.disable >/dev/null 2>&1; settled 2
probe sendCaptionToOutput 'Set E' Virtual-1 >/dev/null; settled .8
kscreen-doctor output.Virtual-1.scale.1.25 >/dev/null 2>&1; settled 1
kscreen-doctor output.Virtual-1.scale.1 >/dev/null 2>&1; settled 1
echo "facts $(probe windowFacts | jq -c '[.[] | [.caption, .output, .x, .y, .width]]')"
kscreen-doctor output.Virtual-2.enable >/dev/null 2>&1; settled 2.5
for title in 'Set E' 'Set F'; do
    [[ $(board boardState | jq -r --arg id "$(idOf "$title")" 'first(.[] | select(.id == $id)) | .output') == Virtual-2 ]] \
        || { probe sendCaptionToOutput "$title" Virtual-2 >/dev/null; settled .8; }
done
probe activateWindowId "$g" >/dev/null; settled .8
was=$(third)
check "all three are there again, the Stack whole" is "$(shape)" '["Virtual-2",1]'
check "the third display shows a card of its own" grep -q Third <<<"$was"

kad setSpreadDisplay Virtual-2; settled .5
taken=$(taken_by_third)
kscreen-doctor output.Virtual-2.disable >/dev/null 2>&1; settled 2
check "the one chosen is unplugged: all three are on one display, the Stack whole" is "$(shape)" '["Virtual-0",1]'
check "none of them went by the third display" is "$(taken_by_third)" "$taken"
check "the third display still shows that card" is "$(third)" "$was"
kscreen-doctor output.Virtual-2.enable >/dev/null 2>&1; settled 2.5
check "plugged in: they are back there" is "$(shape)" '["Virtual-2",1]'
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board chosen gone: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the cards of a chosen display that is unplugged go together, and leave the third display as it was'
