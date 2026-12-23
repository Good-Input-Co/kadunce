#!/usr/bin/env bash
# A Board's Spread opens the same from any view: whether a window has it alone
# or shares it, in the middle of the row or at an end, it stands in the middle
# at one size, and the same edge of its neighbours shows at each side. Slid by
# a finger or the pointer, or walked by the keys, the row rests there again.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-1
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board edges: $name: $*" >&2; failures=$((failures + 1))
        echo "rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
key() { probe key "$1" "${2:-0}" >/dev/null; sleep "${3:-.8}"; }
open() { client titledCompanion "$1" 240 160; sleep 1.1; }
# The cards that show, from the left, as shares of the screen: where each
# begins and ends, cut off at the screen's own edges.
shows() { board boardState | jq -c --arg on "$on" --argjson x "$mx" --argjson w "$mw" '[.[] | select(.output == $on and (.behind | not))
    | [.drawn[0] - $x, .drawn[0] + .drawn[2] - $x] | select(.[1] > 1 and .[0] < $w - 1) | map([0, ([., $w] | min)] | max | round)] | sort_by(.[0])'; }
# The edges of the whole view in the middle and of the neighbours beside it.
edges() { shows | jq -c --argjson w "$mw" '{left: [.[] | select(.[1] < $w * .3)] | last, from: ([.[] | select(.[0] > $w * .1)] | first | .[0]),
    to: ([.[] | select(.[1] < $w * .9)] | last | .[1]), right: [.[] | select(.[0] > $w * .7)] | first}'; }
# Whether the row rests with a whole view in the middle.
rests() { edges | jq -e --argjson w "$mw" '((.from + .to - $w) | fabs) <= 4 and .to - .from > $w * .5'; }
about() { jq -en --argjson a "$1" --argjson b "$2" '($a - $b) | fabs <= 3'; }
part() { jq -r "$2" <<<"$1"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
board setBoard "$on" true >/dev/null
probe pointer "$cx" "$cy" >/dev/null
kad setDisplaySizing "$on" connected >/dev/null; sleep .6
for name in A B C D E; do open "$name"; done
kad setDisplaySizing "$on" solo >/dev/null; sleep .6
open F
check "five side by side and one alone" is "$(board rail "$on" | jq -c .runs)" "[5,1]"

open_from() { use "$(idOf "$1")"; probe pointer "$cx" $((my + 2)) >/dev/null; key 31 125 1.2; edges; }
first=$(open_from A); key 1
middle=$(open_from D); key 1
last=$(open_from F); key 1
echo "first $first middle $middle last $last"
check "from a pair in the row's middle, both neighbours show by the same edge" \
    about "$(part "$middle" '.left[1]')" "$(part "$middle" "$mw - .right[0]")"
for one in "$first" "$last"; do
    check "it stands where that did" about "$(part "$one" .from)" "$(part "$middle" .from)"
    check "at that size" about "$(part "$one" .to)" "$(part "$middle" .to)"
done
check "the first has nothing at its left" is "$(part "$first" .left)" null
check "and the same edge at its right" about "$(part "$first" '.right[0]')" "$(part "$middle" '.right[0]')"
check "the last has nothing at its right" is "$(part "$last" .right)" null
check "and the same edge at its left" about "$(part "$last" '.left[1]')" "$(part "$middle" '.left[1]')"

# Slid, it comes to rest on a whole view.
open_from D >/dev/null
for by in 30 -140 260; do
    probe down 7 "$cx" "$cy" >/dev/null
    for step in 1 2 3 4 5 6; do probe motion 7 $((cx + by * step / 6)) "$cy" >/dev/null; sleep .02; done
    slid=$(shows)
    probe up 7 >/dev/null; sleep 1.6
    echo "finger $by: $slid, then $(edges)"
    check "a finger's slide of $by rests on a view" rests
done
# Caught on its way to rest, the row goes on from there under the finger.
probe down 7 "$cx" "$cy" >/dev/null
for step in 1 2 3 4 5 6; do probe motion 7 $((cx - step * 50)) "$cy" >/dev/null; sleep .05; done; sleep .15
probe up 7 >/dev/null; probe down 7 "$cx" "$cy" >/dev/null; probe motion 7 $((cx - 20)) "$cy" >/dev/null
probe up 7 >/dev/null; sleep 1.6
check "caught on its way and let go, it rests" rests
before=$(shows)
probe pointer "$cx" $((my + mh - 14)) >/dev/null; sleep .1; probe button true >/dev/null; sleep .05
for step in 1 2 3 4; do probe pointer $((cx - 60 * step)) $((my + mh - 14)) >/dev/null; sleep .05; done
probe button false >/dev/null; sleep .9
echo "pointer: $before, then $(edges)"
check "so does the pointer's" rests
for arrow in 105 105 105 105 105 105 106 106 106; do key "$arrow" 0 .6; check "and the keys'" rests; done
probe wheel 1 >/dev/null; sleep .8
check "and a notch of the wheel" rests
key 1
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board edges: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Board'"'"'s Spread stands on a whole view, with the same edge of its neighbours at each side'
