#!/usr/bin/env bash
# A Stack in Spread shows its cards whole. One let go onto it, whose window has
# yet to draw its new size, leaves the card behind in sight around it and
# nothing dark; and the front card lifted off leaves the next one whole at once,
# not only the top of it, by the mouse or a finger. Filmed, as what is drawn is all that tells.
#
# Needs the tablet fixture and slowed animations.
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
        echo "FAIL: board whole: $name: $*" >&2; failures=$((failures + 1))
        board boardState | jq -c '.[] | [.drawn, .frame, .bar, .behind]'
    fi
}
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -r --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
middle() { of "$1" '.drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
film() { python3 "$(dirname "$0")/film-colours.py" 0 0 1280 800 "$1" c01010; }
# How many pictures of a film show the red card down to `$2`, and how many show
# less of it.
down() { awk -v foot="$2" '$2 != "-" { split($2, box, ","); if (box[4] >= foot - 16) ++whole; else ++cut } END { print whole + 0, cut + 0 }' "$1"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill -CONT ${slow_pid:-} 2>/dev/null; kill "$client_pid" ${slow_pid:-} 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .6
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
probe pointer 640 400 >/dev/null
check "it takes a Board" test "$(board setBoard Virtual-0 true)" = on; sleep .4

# The slow one under another, so half as high, and Red in the next view.
client titledCompanion Near 240 160; sleep 2
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened slow.app Slow &
slow_pid=$!; sleep 3
slow=$(idOf Slow) near=$(idOf Near)
probe activateWindowId "$near" >/dev/null; sleep 3
read -r x y < <(of "$near" '.drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] * .94 | floor)"')
app=$(kad workspaceContext | jq -r --arg id "$slow" 'first(.applications[] | select(.windowId == $id)) | .appId')
board carryApplication "$app" "$slow" >/dev/null; kad aimPlacement "$x" "$y" >/dev/null; sleep .3
kad placeApplication "$app" "$slow" "$x" "$y" "drop-$RANDOM" >/dev/null; sleep 4
check "the slow one is half as high" test "$(of "$slow" '.drawn[3] | floor')" -lt 450
client colouredCompanion Red c01010 500 400; sleep 4
red=$(idOf Red)
probe key 31 125 >/dev/null; sleep 4

# The slow one let go onto Red, stopped before it can draw.
read -r x y < <(middle "$slow"); read -r tx ty < <(middle "$red")
foot=$(of "$red" '.drawn | .[1] + .[3] | floor')
probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null
for i in {1..12}; do probe pointer $((x + (tx - x) * i / 12)) $((y - 60 + (ty - y) * i / 12)) >/dev/null; sleep .04; done
for _ in 1 2 3 4; do
    read -r tx ty < <(middle "$red"); probe pointer "$tx" "$ty" >/dev/null; sleep .5
done
kill -STOP "$slow_pid"
probe button false >/dev/null
film 1.2 >"$XDG_RUNTIME_DIR/../film-onto.txt"
kill -CONT "$slow_pid"
uniq -f1 "$XDG_RUNTIME_DIR/../film-onto.txt"
sleep 4
check "they are a Stack" test "$(of "$red" .behind)" = true
foot=$(of "$red" '.drawn | .[1] + .[3] | floor')
read -r whole cut < <(down "$XDG_RUNTIME_DIR/../film-onto.txt" "$foot")
check "until the slow one has drawn, the card behind is whole ($whole pictures, $cut cut)" test "$whole" -ge 2 -a "$cut" -le "$whole"
film .3 >"$XDG_RUNTIME_DIR/../film-stands.txt"
read -r whole cut < <(down "$XDG_RUNTIME_DIR/../film-stands.txt" "$foot")
check "then it shows its top alone ($whole whole, $cut cut)" test "$whole" = 0 -a "$cut" -ge 1

# The front card lifted off by its top.
read -r x y < <(of "$slow" '"\(.drawn[0] + .drawn[2] / 2 | floor) \(.drawn[1] + .bar.height / 2 | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .3
film 1.6 >"$XDG_RUNTIME_DIR/../film-off.txt" & filming=$!
sleep .2
for i in {1..10}; do probe pointer $((x + 30 * i)) $((y + 12 * i)) >/dev/null; sleep .03; done
wait "$filming"
uniq -f1 "$XDG_RUNTIME_DIR/../film-off.txt"
echo "in the hand: $(of "$slow" .hand | jq -c .), the other $(of "$red" '[.drawn, .bar, .behind]' | jq -c .)"
# From the first picture that shows more than its top, it is whole.
check "lifted off, the next is whole at once" awk -v foot="$foot" '$2 != "-" { split($2, box, ","); if (box[4] >= foot - 24) ++whole; else if (whole || box[4] - box[2] > 60) ++part } END { exit !(whole >= 3 && !part) }' "$XDG_RUNTIME_DIR/../film-off.txt"
probe key 1 0 >/dev/null; sleep 2; probe button false >/dev/null; sleep 3
check "Escape puts it back over the other" test "$(of "$red" .behind)" = true

# A finger takes the front card up: the next shows under it all the way down.
read -r x y < <(middle "$slow"); foot=$(of "$red" '.drawn | .[1] + .[3] | floor')
probe down 3 "$x" "$y" >/dev/null
for i in {1..5}; do probe motion 3 "$x" $((y - 40 * i)) >/dev/null; sleep .02; done
film .4 >"$XDG_RUNTIME_DIR/../film-up.txt"
uniq -f1 "$XDG_RUNTIME_DIR/../film-up.txt"
read -r whole cut < <(down "$XDG_RUNTIME_DIR/../film-up.txt" "$foot")
check "the front taken up, the next is whole under it ($whole whole, $cut cut)" test "$whole" -ge 1 -a "$cut" = 0
probe up 3 >/dev/null; sleep 2

((failures == 0)) || { echo "FAIL: board whole: $failures checks failed" >&2; exit 1; }
echo 'PASS: a Stack in Spread shows its cards whole, as one is let go onto it and as its front is lifted off'
