#!/usr/bin/env bash
# The tops of a Stack's cards in a Board's Spread, on both displays, by finger
# and by pointer: four stand over its front card inside its place, and an edge
# each for those behind; one tapped, slowly too, brings its card forward; one
# held passes through the others as it is pulled or the wheel turns, and goes in
# where it is let go; drawn aside its card comes out into the hand; and a card
# let go over them goes in at that place. The Context Bar is told what is held.
# The wheel anywhere over the Stack steps it.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $on: $name"; else
        echo "FAIL: board bars: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "order $(order) bars $(bars) row $(row) drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
# The cards from the left, by name.
row() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == $on and (.behind | not) and $names[.id]) | {name: $names[.id], x: .drawn[0]}] | sort_by(.x) | map(.name) | join("")'; }
# Left and right of every card but one, from the left.
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and (.behind | not) and .id != $but) | [.drawn[0], .drawn[0] + .drawn[2]]] | sort_by(.[0])'; }
# The widest space between two of them, and whether `x` is in it.
widest() { others "$1" | jq '[.[1:], .[:-1]] | transpose | map(.[0][0] - .[1][1]) | max'; }
holds() { others "$1" | jq -e --argjson x "$2" '[.[1:], .[:-1]] | transpose | any((.[0][0] - .[1][1]) > 100 and .[1][1] < $x and .[0][0] > $x)'; }
runs() { board rail "$on" | jq -c .runs; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
middle() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | .[0] + .[2] / 2'; }
frames_() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and .id != $but) | .drawn | map(. * 10 | round)]'; }
widthOf() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn[2]'; }
spread() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length > 0 and all(.spread)'; }
test_() { jq -en "$1"; }
# The hand: a finger on the first display, the pointer on the second.
press_() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; else probe pointer "$1" "$2"; sleep .1; probe button true; fi >/dev/null; }
press() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; sleep .5; else probe pointer "$1" "$2"; sleep .1; probe button true; sleep .1; fi >/dev/null; }
move() { if [[ $on == Virtual-0 ]]; then probe motion 7 "$1" "$2"; else probe pointer "$1" "$2"; fi >/dev/null; }
lift() { if [[ $on == Virtual-0 ]]; then probe up 7; else probe button false; fi >/dev/null; sleep .8; }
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

# The Stack's cards from the front, by name, and those whose title bar shows.
listed() { board boardState | jq -r --arg on "$on" --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    "[.[] | select(.output == \$on and .bar) | {name: \$names[.id], place: .bar.place, rung: .bar.rung, held: .bar.held}] | sort_by(.place) | $1"; }
order() { listed 'map(.name) | join("")'; }
bars() { listed 'map(select(.rung >= 0) | .name) | join("")'; }
held() { listed 'map(select(.held) | "\(.name)\(.place)") | join("")'; }
# The middle of a card's title bar, or another part along it.
bar() { board boardState | jq -r --arg id "$(idOf "$1")" --argjson x "${2:-0.5}" 'first(.[] | select(.id == $id)) | "\(.drawn[0] + .drawn[2] * $x | floor) \(.drawn[1] + .bar.height / 2 | floor)"'; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
stack_key() { probe keyHeld 31 1 125 42 >/dev/null; sleep .9; }
tap() { if [[ $on == Virtual-0 ]]; then probe down 7 "$1" "$2"; sleep .06; probe up 7; else probe pointer "$1" "$2"; sleep .05; probe button true; sleep .05; probe button false; fi >/dev/null; sleep 1; }
said() { kad workspaceContext | jq -r '.notice // {} | select(.kind == "held") | "\(.text) on \(.output)"'; }
pointed() { board boardState | jq -r --arg id "$(idOf "$1")" 'first(.[] | select(.id == $id)) | .bar.pointed'; }
# Held where it is, then moved by $3 and $4 a little at a time.
pull() { local i; for i in 1 2 3 4; do move $(($1 + $3 * i / 4)) $(($2 + $4 * i / 4)); sleep .06; done; sleep .3; }

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    probe pointer "$cx" "$cy" >/dev/null
    names=(A B C D E F); [[ $on == Virtual-1 ]] && names=(G H I M K L)
    open "${names[0]}"
    for name in "${names[@]:1:4}"; do open "$name"; stack_key; done
    open "${names[5]}"
    a=${names[0]} b=${names[1]} c=${names[2]} d=${names[3]} e=${names[4]} f=${names[5]}
    lone=$(idOf "$f"); use "$(idOf "$e")"
    probe key 31 125 >/dev/null; sleep 1
    check "Spread opens on the Stack and one more" is "$(spread) $(row)" "true $e$f"
    check "its cards in order, four with a top" is "$(order) $(bars)" "$e$d$c$b$a $e$d$c$b"
    check "the last in sight has one more behind" is "$(of "$(idOf "$b")" .bar.more)" 1
    check "which shows its edge, and no more" is "$(board boardState | jq --arg a "$(idOf "$a")" --arg b "$(idOf "$b")" '
        (map({key: .id, value: .}) | from_entries) as $w | $w[$a].bar.edge and ($w[$b].bar.edge | not) and ($w[$b].drawn[1] - $w[$a].drawn[1] | . > 0.5 and . <= 4.1)')" true
    check "each a bar higher, to the place's end" is "$(board boardState | jq --arg on "$on" --arg lone "$lone" '
        [.[] | select(.output == $on and .bar and .bar.rung >= 0)] | sort_by(.bar.rung) as $s | (first($s[]).bar.height) as $h
        | ([$s[] | .drawn[1] + .bar.rung * $h] | max - min < 1) and ([$s[] | .drawn[1] + .drawn[3]] | max - min < 1) and $h > 12 and $h <= 30')" true
    was=$(others '')

    # Tapped, a card comes forward, and Spread stays open.
    read -r x y < <(bar "$c"); tap "$x" "$y"
    check "tapped, it is in front" is "$(spread) $(order)" "true $c$b$a$e$d"
    check "and no other card moved" is "$(others "$(idOf "$c")" | jq -c 'last')" "$(jq -c 'last' <<<"$was")"
    read -r x y < <(bar "$e"); tap "$x" "$y"
    check "tapped again, as it was" is "$(order)" "$e$d$c$b$a"

    # Pressed a little too long to be a tap, and let go where it was, it is one
    # all the same; longer, it was only held.
    read -r x y < <(bar "$c"); press_ "$x" "$y"; sleep .4; lift
    check "tapped slowly, it is in front too" is "$(spread) $(order)" "true $c$b$a$e$d"
    read -r x y < <(bar "$e"); tap "$x" "$y"
    read -r x y < <(bar "$c"); press_ "$x" "$y"; sleep 1.2; lift
    check "held long and let go, nothing moved" is "$(spread) $(order)" "true $e$d$c$b$a"

    # Held, then pulled up, it goes one deeper for each 56.
    read -r x y < <(bar "$c")
    press "$x" "$y"; sleep .2
    check "held, it says its place" is "$(held)" "${c}3"
    check "in the Context Bar too, by name" is "$(said | sed 's/.*\(, 3 of 5 on\)/\1/')" ", 3 of 5 on $on"
    pull "$x" "$y" 0 -60
    check "pulled up, one deeper" is "$(held) $(order)" "${c}4 $e$d$b$c$a"
    move "$x" $((y + 62)); sleep .3
    check "drawn down, nearer the front" is "$(held) $(order)" "${c}2 $e$c$d$b$a"
    lift
    check "let go, there it stays" is "$(held) $(order) $(spread)" " $e$c$d$b$a true"
    check "and the row stands" is "$(others "$(idOf "$e")" | jq -c 'last')" "$(jq -c 'last' <<<"$was")"
    check "and the Context Bar is told no more" is "$(said)" ""

    # Escape puts one held back.
    read -r x y < <(bar "$e")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 0 -120
    check "the front one, two deeper" is "$(held)" "${e}3"
    probe key 1 0 >/dev/null; sleep .8
    check "Escape puts it back, and Spread stays" is "$(held) $(order) $(spread)" " $e$c$d$b$a true"
    move "$x" $((y - 200)); lift
    check "its lift does nothing" is "$(order) $(spread) $(row)" "$e$c$d$b$a true $e$f"

    # Drawn aside, its card comes out; let go over nothing or with Escape it is back.
    read -r x y < <(bar "$d")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 60 6
    check "aside, it is out of its Stack" is "$(order) $(of "$(idOf "$d")" .behind)" "$e$c$b$a false"
    check "and the row stands as it did" is "$(row | tr -d "$d")" "$e$f"
    probe key 1 0 >/dev/null; sleep .8
    [[ $on == Virtual-0 ]] && probe up 7 >/dev/null || probe button false >/dev/null; sleep .4
    check "Escape puts it back at its place" is "$(order) $(row) $(spread)" "$e$c$d$b$a $e$f true"

    # Spread closed with it in the hand, it is back too, and the front on top.
    read -r x y < <(bar "$d")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 60 6
    probe key 31 125 >/dev/null; sleep .8
    [[ $on == Virtual-0 ]] && probe up 7 >/dev/null || probe button false >/dev/null; sleep .6
    [[ $(spread) == true ]] || { use "$(idOf "$e")"; probe key 31 125 >/dev/null; sleep 1; }
    check "Spread closed on it, it is back at its place" is "$(order) $(row) $(spread)" "$e$c$d$b$a $e$f true"

    # Let go over the title bars of the Stack, it goes in at that place.
    read -r x y < <(bar "$e")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 70 0
    check "the front one comes out too" is "$(order)" "$c$d$b$a"
    # Its own place still stands open in front, so that is the third.
    read -r tx ty < <(bar "$d")
    move "$tx" "$ty"; sleep .1; move "$tx" $((ty + 1)); sleep .5
    check "they make way under the hand" is "$(order) $(listed 'map(.place) | tojson')" "$c$d$b$a [1,2,4,5]"
    lift
    check "and it goes in there" is "$(order) $(row) $(spread)" "$c$d$e$b$a $c$f true"

    # Over a card's middle it is in front of that one.
    read -r x y < <(bar "$e")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 60 0
    read -r tx ty < <(at "$lone")
    move "$tx" "$ty"; sleep .1; move $((tx + 1)) "$ty"; sleep .6; lift
    check "in front of the other card, a Stack" is "$(row) $(of "$(idOf "$e")" .stack) $(of "$(idOf "$c")" .stack)" "$c$e 2 4"

    # Beside a card it has a place of its own.
    read -r x y < <(bar "$e")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 0 70
    check "down from the front it comes out as well" is "$(of "$(idOf "$e")" .bar) $(of "$lone" .behind)" "null false"
    read -r tx ty < <(board boardState | jq -r --arg id "$lone" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] * .9 | floor) \(.[1] + .[3] * .6 | floor)"')
    move "$tx" "$ty"; sleep .1; move $((tx + 1)) "$ty"; sleep .6; lift
    check "beside it, a place of its own" is "$(row) $(of "$(idOf "$e")" .stack)" "$c$f$e 1"

    # A card that stood alone goes in among them the same way.
    probe pointer "$cx" $((my + mh - 60)) >/dev/null
    use "$(idOf "$c")"; [[ $(spread) == true ]] || { probe key 31 125 >/dev/null; sleep 1; }
    read -r x y < <(at "$lone")
    ((x < mx + mw - 40)) || x=$((mx + mw - 40))
    press "$x" "$y"; sleep .3; pull "$x" "$y" -60 0
    read -r tx ty < <(bar "$c")
    move "$tx" "$ty"; sleep .1; move "$tx" $((ty + 1)); sleep .6
    # Room is made at the front title bar's height, now one from the front.
    lift
    check "a lone card let go there goes in too" is "$(order | tr -d "$f") $(of "$lone" .stack) $(row | wc -m)" "$c$d$b$a 5 3"

    if [[ $on == Virtual-1 ]]; then
        # The wheel anywhere over the Stack steps it; held, it passes one.
        now=$(order); read -r x y < <(bar "${now:1:1}")
        probe pointer "$x" "$y" >/dev/null; sleep .1
        check "pointed at, a top is marked" is "$(pointed "${now:1:1}") $(pointed "${now:0:1}")" "true false"
        probe wheel -1 >/dev/null; sleep .8
        check "a notch over them steps the Stack" is "$(order)" "${now:1}${now:0:1}"
        probe wheel 1 >/dev/null; sleep .8
        check "and back" is "$(order)" "$now"
        probe pointer "$x" $((y + 240)) >/dev/null; sleep .1; probe wheel -1 >/dev/null; sleep .8
        check "so does one below them, over its front card" is "$(order)" "${now:1}${now:0:1}"
        probe wheel 1 >/dev/null; sleep .8
        check "and back from there" is "$(order)" "$now"
        # Begun over another card, the wheel is the row's, whatever slides under it.
        read -r ox oy < <(at "$(idOf "$e")"); stood=$(others '')
        ((ox < mx + mw - 40)) || ox=$((mx + mw - 40)); ((ox > mx + 40)) || ox=$((mx + 40))
        probe pointer "$ox" "$oy" >/dev/null; sleep .1; probe wheel 1 >/dev/null; sleep .5; one=$(others '')
        probe wheel -1 >/dev/null; sleep .5; two=$(others '')
        # A display wide enough for both books at once has nowhere to move it.
        if jq -e --argjson l "$mx" --argjson r $((mx + mw)) 'any(.[0] < $l or .[1] > $r)' <<<"$stood" >/dev/null; then
            check "over another card it moves the row" test "$stood" != "$one" -o "$one" != "$two"
        fi
        check "and steps no Stack" is "$(order)" "$now"
        sleep 1; read -r x y < <(bar "${now:1:1}"); probe pointer "$x" "$y" >/dev/null; sleep .1
        press "$x" "$y"; sleep .3; probe wheel -1 >/dev/null; sleep .4
        check "held, a notch passes one card" is "$(order)" "${now:0:1}${now:2:1}${now:1:1}${now:3}"
        lift
        check "let go, it stays there" is "$(order)" "${now:0:1}${now:2:1}${now:1:1}${now:3}"
        # A quick drag needs no hold.
        now=$(order); read -r x y < <(bar "${now:2:1}")
        probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .03; probe pointer $((x + 12)) "$y" >/dev/null; sleep .3
        check "drawn away at once, it comes out" is "$(order)" "${now:0:2}${now:3}"
        probe key 1 0 >/dev/null; sleep .6; probe button false >/dev/null; sleep .4
        check "and Escape puts it back" is "$(order)" "$now"
    else
        # A finger's quick stroke on them moves the row, and closes nothing.
        read -r x y < <(bar "$b")
        probe down 7 "$x" "$y" >/dev/null; for i in 1 2 3; do probe motion 7 "$x" $((y - 40 * i)) >/dev/null; sleep .02; done; probe up 7 >/dev/null; sleep 1
        check "a quick stroke up closes nothing" is "$(order | wc -m) $(spread)" "6 true"
    fi
    # Its Stack's front closing itself meanwhile, a card in the hand goes back
    # to the one that leads the Stack then.
    now=$(order); read -r x y < <(bar "${now:1:1}")
    press "$x" "$y"; sleep .2; pull "$x" "$y" 60 6
    client closeTitled "${now:0:1}"; sleep 1
    probe key 1 0 >/dev/null; sleep .8
    [[ $on == Virtual-0 ]] && probe up 7 >/dev/null || probe button false >/dev/null; sleep .4
    check "its front gone meanwhile, Escape still puts it back" is "$(order) $(spread)" "${now:1} true"
    probe key 1 0 >/dev/null; sleep 1
    check "Spread closes" is "$(spread) $(listed length)" "false 0"
done
if ((failures)); then echo "FAIL: board bars: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Stack in a Board'"'"'s Spread is ordered, parted and joined by the tops of its cards'
