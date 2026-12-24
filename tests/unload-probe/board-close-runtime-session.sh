#!/usr/bin/env bash
# A card thrown up in a Board's Spread closes on its way: it goes on up at the
# size Spread shows it and fades, never seen at its window's own size and
# place, while the card beside it slides over; from the mouse alike. Filmed, with KDE's animations
# slowed so that every stage of it is in a picture. The last card closes alike.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board close: $name: $*" >&2; failures=$((failures + 1))
    fi
}
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -r --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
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
client hideMain; sleep .6
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
board setBoard Virtual-0 true >/dev/null
client colouredCompanion Red c01010 500 400; sleep 3
client colouredCompanion Green 10a010 500 400; sleep 3
red=$(idOf Red) green=$(idOf Green)
film() { python3 "$(dirname "$0")/film-colours.py" 0 0 1280 800 "$1" c01010 10a010; }
# From the middle of a card, thrown up as a finger does it.
throw() {
    local x y step
    read -r x y < <(of "$1" '.drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"')
    probe down 3 "$x" "$y" >/dev/null; sleep .04
    for step in 1 2 3 4 5; do probe motion 3 "$x" $((y - 40 * step)) >/dev/null; sleep .015; done
    probe up 3 >/dev/null
}
# The film of card `$1`, its colour in column `$2`: how many pictures show it,
# the widest it is, and how far it ever comes back down, in pixels.
told() { awk -v c="$2" '$c != "-" { split($c, b, ","); if (b[3] - b[1] < 40) next; n++; w = b[3] - b[1]; if (w > most) most = w
    if (n > 1 && b[4] - low > down) down = b[4] - low; if (n == 1 || b[4] < low) low = b[4] } END { print n + 0, most + 0, down + 0 }' "$1"; }
probe key 31 125 >/dev/null; sleep 3
check "Spread is open" test "$(board rail Virtual-0 | jq .spread)" = true
for turn in Green Red; do
    id=$green column=3; [[ $turn == Red ]] && id=$red column=2
    if [[ $turn == Green ]]; then probe activateWindowId "$green" >/dev/null; sleep .1; fi
    size=$(of "$id" '.drawn[2] | floor')
    shots=$XDG_RUNTIME_DIR/../film-$turn.txt
    film 4 >"$shots" & filming=$!
    sleep .4
    throw "$id"
    wait "$filming"
    echo "film of $turn, $size wide in Spread"; uniq -f1 "$shots"
    read -r pictures widest back < <(told "$shots" "$column")
    check "$turn: its app closed" test -z "$(idOf $turn)"
    check "$turn: filmed on its way ($pictures pictures)" test "$pictures" -ge 5
    check "$turn: never wider than Spread shows it ($widest of $size)" test "$widest" -le $((size + 16))
    check "$turn: never back down ($back)" test "$back" -le 16
    if [[ $turn == Green ]]; then
        check "the card beside it slides over" test "$(cut -d' ' -f2 "$shots" | uniq | wc -l)" -ge 4
        check "Spread stays" test "$(board rail Virtual-0 | jq .spread)" = true
    fi
done

# The mouse: a quick throw up closes a card too. One dragged up slowly is
# picked up, and stays open put back or let go; one whose app asks first, too.
client colouredCompanion Red c01010 500 400; sleep 3
client askingCompanion Asks 10a010; sleep 3
red=$(idOf Red) asks=$(idOf Asks)
[[ $(board rail Virtual-0 | jq .spread) == true ]] || { probe key 31 125 >/dev/null; sleep 3; }
# Pressed in the middle of a card and drawn up so far, in so many steps.
mouse() {
    local x y step
    read -r x y < <(of "$1" '.drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"')
    probe pointer "$x" "$y" >/dev/null; sleep .1
    probe button true >/dev/null
    for ((step = 1; step <= $3; ++step)); do probe pointer "$x" $((y - $2 * step / $3)) >/dev/null; sleep "$4"; done
}
mouse "$red" 180 25 .03; sleep .2
probe key 1 0 >/dev/null; probe button false >/dev/null; sleep 2
check "mouse, up slowly and Escape: it stays open" test -n "$(idOf Red)"
mouse "$red" 300 25 .03; probe button false >/dev/null; sleep 3
check "mouse, up slowly and let go: it stays open" test -n "$(idOf Red)"
[[ $(board rail Virtual-0 | jq .spread) == true ]] || { probe key 31 125 >/dev/null; sleep 3; }

film 3 >"$XDG_RUNTIME_DIR/../film-mouse.txt" & filming=$!
sleep .4
mouse "$red" 280 4 0; probe button false >/dev/null
wait "$filming"
uniq -f1 "$XDG_RUNTIME_DIR/../film-mouse.txt"
read -r pictures widest back < <(told "$XDG_RUNTIME_DIR/../film-mouse.txt" 2)
check "mouse, thrown up: its app closes" test -z "$(idOf Red)"
check "mouse, thrown up: never back down ($back)" test "$back" -le 16
mouse "$asks" 280 4 0; probe button false >/dev/null; sleep 4
check "mouse, thrown up: an app that asks first keeps its card" test -n "$(idOf Asks)" -a "$(of "$asks" .id)" = "$asks"
# One key after the other closes one card after the other, each the neighbour
# of the last, not another as near the middle.
kill "$client_pid"; sleep 1
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
sleep 1; client hideMain; sleep .6
for name in One Two Three; do client colouredCompanion $name c01010 500 400; sleep 3; done
[[ $(board rail Virtual-0 | jq .spread) == true ]] || { probe key 31 125 >/dev/null; sleep 3; }
names=(- One Two)
for left in 2 1 0; do
    # Held down, however long, it closes one.
    probe keyState 111 true >/dev/null; sleep 4; probe keyState 111 false >/dev/null; sleep 1
    check "Delete again closes the next: $left left" test "$(board boardState | jq '[.[] | select(.output == "Virtual-0")] | length')" = $left
    ((left == 0)) || check "and leaves ${names[left]}" test -n "$(idOf "${names[left]}")"
done
# A sleeping card thrown up whose app closes only once it is out of sight:
# nothing keeps its window then, so nothing may name it later.
client colouredCompanion Stays 10a010 500 400; sleep 3
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --opened late.app Late &
late_pid=$!; sleep 3
late=$(idOf Late)
probe minimizeWindow "$late" true >/dev/null; sleep 3
[[ $(board rail Virtual-0 | jq .spread) == true ]] || { probe key 31 125 >/dev/null; sleep 4; }
check "asleep, it stands in Spread" test "$(of "$late" .asleep)" = true
kill -STOP "$late_pid"
throw "$late"; sleep 1
kill -CONT "$late_pid"; sleep 4
check "asleep, thrown up: its app closed late" test -z "$(idOf Late)"
check "and Spread goes on without it" test "$(board rail Virtual-0 | jq .spread)" = true
kill "$late_pid" 2>/dev/null
kill -0 "$client_pid"
((failures == 0)) || { echo "FAIL: board close: $failures checks failed" >&2; exit 1; }
echo 'PASS: a card thrown up in Spread goes on up at its size there and fades, and the card beside it slides over'
