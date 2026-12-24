#!/usr/bin/env bash
# The icon a dock carries over a Board: a small window of the dock's own, known
# by its title. It is given no place and moves nothing, Kadunce says which box
# the application would land in, and Escape sends the icon home.
#
# Needs the tablet fixture. Every check is reported.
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
        echo "FAIL: carried icon: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], output, frame, drawn, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
stands() { board boardState | jq -c '[.[] | {id, output, drawn}]'; }
# The box Kadunce answers with, one number to a line, as "x y w h".
aimed() { qdbus6 --literal org.kde.KWin /Kadunce placementAim | tr -d '[]{}' | sed 's/^Argument: ad *//' | awk -F', *' '{ if (NF >= 4) printf "%d %d %d %d", $1, $2, $3, $4 }'; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
said=$(mktemp)
dbus-monitor --session "type='signal',interface='co.goodinput.Kadunce',member='carryCancelled'" > "$said" 2>/dev/null &
monitor_pid=$!
trap 'kill "$client_pid" "$monitor_pid" 2>/dev/null || true; rm -f "$said"' EXIT
sleep 1
told() { command grep -c 'member=carryCancelled' "$said"; }
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
board setBoard Virtual-1 true >/dev/null
kad setDisplaySizing Virtual-1 solo >/dev/null
for title in A B; do client titledCompanion "$title" 240 160; sleep 1.2; done
a=$(idOf A) b=$(idOf B); appId=$(app "$a" .appId)
stood=$(stands)
check "nothing aimed: no box" is "$(aimed)" ""

# 1. The icon opens under the hand.
client carriedIcon $((cx - 24)) $((cy - 24)) 48; sleep .8
check "the icon is shown" test -n "$(idOf 'Shuffle carried icon')"
check "it moves nothing" is "$(stands)" "$stood"
check "it is no application" is "$(app "$(idOf 'Shuffle carried icon')" .windowId)" ""
check "and takes no focus" is "$(app "$b" .focused)" true

# 2. Over a card's side, at rest: the half it would take.
board carryApplication "$appId" '' >/dev/null
read -r ax ay aw ah < <(of "$b" .drawn | jq -r '"\(.[0] | floor) \(.[1] | floor) \(.[2] | floor) \(.[3] | floor)"')
hx=$((ax + aw * 5 / 100)) hy=$((ay + ah / 2))
answer=$(kad aimPlacement "$hx" "$hy"); echo "aimed: $answer"
check "a place is offered" test -n "$answer" -a "$answer" != display
soon=$(aimed); echo "at once: $soon"
check "the box is told at once" test -n "$soon"
sleep .8
read -r px py pw ph <<<"$(aimed)"; echo "at rest: $px $py $pw $ph"
check "it holds the hand" test "$px" -le $((hx + 2)) -a $((px + pw)) -ge "$hx" -a "$py" -le "$hy" -a $((py + ph)) -ge "$hy"
check "and stays on the display" test "$px" -ge "$mx" -a $((px + pw)) -le $((mx + mw))
check "no wider than the card" test "$pw" -lt "$mw"

# 3. Escape: the dock is told once, the place is given up, the cards return.
probe key 1 0 >/dev/null; sleep 1
check "Escape: the dock is told" is "$(told)" 1
check "and no box is left" is "$(aimed)" ""
check "every card where it stood" is "$(stands)" "$stood"
client closeCarriedIcon; sleep .6
probe key 1 0 >/dev/null; sleep .4
check "with no icon, Escape tells no one" is "$(told)" 1

# 4. Let go: the window lands in the box that was told, the icon still shown.
client carriedIcon $((hx - 24)) $((hy - 24)) 48; sleep .4
board carryApplication "$appId" '' >/dev/null
kad aimPlacement "$hx" "$hy" >/dev/null; sleep .8
read -r px py pw ph <<<"$(aimed)"
kad placeApplication "$appId" '' "$hx" "$hy" drop-1 >/dev/null
kad clearPlacementAim >/dev/null
client titledCompanion N 240 160; sleep .3; client closeCarriedIcon; sleep 1.6
n=$(idOf N); landed=$(of "$n" .drawn); echo "told $px $py $pw $ph, landed $landed"
check "it lands in the box" jq -en --argjson at "$landed" "(\$at[0] - $px | fabs) < 12 and (\$at[2] - $pw | fabs) < 12"
check "the three have a place each" is "$(board boardState | jq length)" 3
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
((failures == 0)) && echo "PASS: carried icon"
exit $((failures > 0))
