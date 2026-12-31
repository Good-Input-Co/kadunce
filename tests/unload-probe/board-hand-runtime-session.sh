#!/usr/bin/env bash
# A card lifted in a Board's Spread, on both displays, by finger and by
# pointer: the rest part under the hand where it would
# land, its own place staying open, slide while it is held near a side, and go
# out when it is pulled below them, to stay so until it is pushed up past them. Let go
# where it was picked up nothing changes. A wheel's notch turns one book, and a
# slow stroke on a Stack brings its next card forward.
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
        echo "FAIL: board hand: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "row $(row) drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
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
# The middle of that widest space, where the card in the hand was lifted from.
hole() { others "$1" | jq '[.[1:], .[:-1]] | transpose | max_by(.[0][0] - .[1][1]) | (.[0][0] + .[1][1]) / 2 | floor'; }
runs() { board rail "$on" | jq -c .runs; }
at() { board boardState | jq -r --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
middle() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn | .[0] + .[2] / 2'; }
frames_() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and .id != $but) | .drawn | map(. * 10 | round)]'; }
widthOf() { board boardState | jq --arg id "$1" 'first(.[] | select(.id == $id)) | .drawn[2]'; }
spread() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on)] | length > 0 and all(.spread)'; }
test_() { jq -en "$1"; }
# The hand: a finger on the first display, the pointer on the second.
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

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    cx=$((mx + mw / 2)) cy=$((my + mh / 2))
    check "it takes a Board" is "$(board setBoard "$on" true)" on; sleep .4
    probe pointer "$cx" "$cy" >/dev/null
    names=(A B C D); [[ $on == Virtual-1 ]] && names=(E F G H)
    for name in "${names[@]}"; do open "$name"; done
    one=$(idOf "${names[0]}") two=$(idOf "${names[1]}") three=$(idOf "${names[2]}") four=$(idOf "${names[3]}")
    all=$(IFS=; echo "${names[*]}")
    use "$two"
    probe key 31 125 >/dev/null; sleep 1
    check "Spread opens on the four" is "$(spread) $(row)" "true $all"
    was=$(others '') scale=$(widthOf "$three")

    # Lifted and carried over another, the row stands as it was seen.
    read -r x y < <(at "$two")
    press "$x" "$y"
    check "only picked up, the row stands" is "$(others '')" "$was"
    move "$x" $((y - 20)); sleep .1; move "$x" $((y - 50)); sleep .1
    lifted=$(others "$two")
    move $((cx + mw / 20)) $((y - 50)); sleep .1
    check "carried over the rest, the row stands" is "$(others "$two")" "$lifted"
    check "its own place open in it" holds "$two" "$x"
    probe key 1 0 >/dev/null; sleep .8; lift
    check "Escape puts the card and the row back" is "$(spread) $(others '')" "true $was"
    press "$x" "$y"; move "$x" $((y - 20)); sleep .1; move "$x" $((y - 50)); sleep .5
    # Back where it was picked up, let go, nothing changed.
    move "$x" "$y"; sleep .7
    lift
    check "let go there, nothing changed" is "$(others '')" "$was"
    # Passed over, no place is lit; rested on one, it is.
    lit() { board boardState | jq --arg id "$two" 'first(.[] | select(.id == $id)) | .lit'; }
    press "$x" "$y"; move "$x" $((y - 30)); seen=
    for step in 1 2 3 4 5 6; do move $((cx + (step % 2 * 2 - 1) * mw / 6)) $((y - 40)); [ $((step % 3)) = 0 ] && seen+=$(lit); done
    check "crossing the cards lights nothing" is "$seen" falsefalse
    # A hand that drifts about over the place rests there all the same. In the
    # middle, where the row does not lean.
    for step in 0 1 2 3 4 5 6 7 8 9 10 11; do move $((cx + step * 3)) $((y - 40 + step % 3 * 4)); sleep .05; done
    check "drifting over it, its place is lit" is "$(lit)" true
    move "$cx" $((y - 40)); sleep .4
    # Held there, with a hand that is never quite still, the row stands.
    stood=$(frames_ "$two"); moved=
    for step in 1 2 3 4 5 6 7 8 9 10 11 12; do
        move "$((cx + step % 2))" $((y - 40 + step % 3)); sleep .08
        [ "$(frames_ "$two")" = "$stood" ] || moved+="$(frames_ "$two") "
    done
    check "held over it, the row stands still" is "$moved" ""
    probe key 1 0 >/dev/null; sleep .8; lift

    # Well off the middle too, the place opens and is lit, and the row stays.
    press "$x" "$y"; move "$x" $((y - 30)); sleep .1; move $((cx + mw / 4)) $((y - 40)); seen=
    for step in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do sleep .03; seen+="$(lit) "; done
    echo "$on: lit while it leans: $seen"
    check "to a side too, the place rested over is lit" grep -q 'true true' <<<"$seen"
    # Wandering there first, it is lit all the same once the hand rests.
    probe key 1 0 >/dev/null; sleep .8; lift
    press "$x" "$y"; move "$x" $((y - 30)); sleep .1; seen=
    for step in 1 2 3 4 5 6 7 8; do move $((cx + mw / 4 + step % 2 * mw / 8)) $((y - 40)); sleep .08; done
    for step in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do sleep .03; seen+="$(lit) "; done
    check "and after wandering there" grep -q 'true true' <<<"$seen"
    probe key 1 0 >/dev/null; sleep .8; lift

    # Turned one way and back the other, its place is still there to go home to.
    whole=$(row) stood=$(others '')
    press "$x" "$y"; move "$x" $((y - 30)); sleep .1
    move $((mx + mw - 6)) "$cy"; sleep .8; away=$(others "$two" | jq '.[0][0]')
    move $((mx + 6)) "$cy"
    # Only until it comes by: further on it leaves the display again.
    for _ in {1..80}; do home=$(hole "$two"); ((home > mx + mw / 4)) && break; sleep .02; done
    move "$home" "$y"; sleep .1; home=$(hole "$two"); move "$home" "$y"; sleep .6
    check "there and back, its place is under the hand again" holds "$two" "$home"
    lift
    check "and let go there it is home, the row as it was" test_ "$away < $(jq '.[0][0]' <<<"$stood") - 100 and \"$(row)\" == \"$whole\" and ([$(others ''), $stood] | transpose | all((.[0][0] - .[1][0] | fabs) < 2))"

    # Near a side, as near as a fingertip comes, the row slides under the card,
    # soon and without a stop, and sooner further out.
    press "$x" "$y"; move "$x" $((y - 30)); sleep .1; move $((mx + mw - 60)) "$cy"; sleep .1
    check "only just near the side, the row stands" is "$(others "$two")" "$lifted"
    sleep .8; near=$(others "$two" | jq '.[0][0]')
    check "a fingertip from the edge, it slides" test_ "$near < $(jq '.[0][0]' <<<"$lifted") - 300"
    move "$cx" "$cy"; sleep .1; stood=$(others "$two" | jq '.[0][0]'); sleep .1
    check "back in the middle, it stands at once" test_ "($(others "$two" | jq '.[0][0]') - $stood) | fabs < 2"
    probe key 1 0 >/dev/null; sleep .8; lift
    check "Escape puts the row back from there" is "$(spread) $(others '')" "true $was"
    # At the very side as well, and nothing opens until its end shows.
    press "$x" "$y"; move "$x" $((y - 30)); sleep .1; move $((mx + mw - 6)) "$cy"; sleep .1
    check "only just there, the row stands" is "$(others "$two")" "$lifted"
    for _ in {1..60}; do others "$two" | jq '.[0][0] | round'; sleep .02; done > "$XDG_RUNTIME_DIR/turns"
    rests=$(jq -s '[foreach .[] as $x ({was: null, same: 0}; if $x == .was then .same += 1 else {was: $x, same: 0} end; select(.same == 5) | .was)] | length' "$XDG_RUNTIME_DIR/turns")
    echo "$on: turning, it rests $rests times: $(jq -sc 'unique | reverse' "$XDG_RUNTIME_DIR/turns")"
    check "it slides on without a stop on the way" test_ "$(jq -s 'unique | length' "$XDG_RUNTIME_DIR/turns") > 8 and $rests <= 2"
    hand=$(board boardState | jq -c --arg id "$two" 'first(.[] | select(.id == $id)) | .hand')
    # Another display goes on from the first one's right side.
    check "the card in the hand is smaller there, and stays on the screen" test_ "$hand | .[2] < $scale * .55 and (\"$on\" == \"Virtual-0\" or .[0] + .[2] <= $((mx + mw)))"
    sleep 2.5
    rest=$(others "$two"); sleep .3
    check "and stops at its end" is "$(others "$two")" "$rest"
    check "open past the last card, under the hand" test_ "$(others "$two" | jq '.[-1][1]') < $((mx + mw - 60))"
    check "and open where it left" test_ "$(widest "$two") > 60"
    lift
    check "let go past the last, it is the last" is "$(row)" "${names[0]}${names[2]}${names[3]}${names[1]}"
    check "in Spread still, at the size it was" is "$(spread) $(jq -n "($(widthOf "$three") - $scale) | fabs < 2")" "true true"

    # Anywhere over the row it stands as it is. Pulled down past its foot, the
    # row goes out, and stays so while the hand is over the small row.
    foot() { board boardState | jq --arg on "$on" '[.[] | select(.output == $on) | .drawn | .[1] + .[3]] | max | floor'; }
    top() { board boardState | jq --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and .id != $but) | .drawn[1]] | min | floor'; }
    read -r x y < <(at "$one"); use "$one" ; probe key 31 125 >/dev/null; sleep 1; read -r x y < <(at "$one"); low=$(foot)
    press "$x" "$y"; move "$x" $((y - 24)); sleep .4
    near=$(widthOf "$three")
    move "$x" $((low - 6)); sleep .5
    check "down to its foot, the row is no smaller" test_ "($(widthOf "$three") - $near) | fabs < 2"
    move "$x" $((low + 30)); sleep .7; far=$(widthOf "$three")
    move "$x" $((my + mh - 4)); sleep .4
    echo "$on: pulled down $near $far, $(others "$one")"
    check "pulled below it, the row goes out" test_ "$far < $near * .8"
    check "at once as far as it goes" test_ "($(widthOf "$three") - $far) | fabs < 2"
    # The place that opens under the hand may push the outer ones to the sides.
    check "every other one in sight" test_ "$(others "$one" | jq --argjson l "$mx" --argjson r $((mx + mw)) 'all(([.[1], $r] | min) - ([.[0], $l] | max) > (.[1] - .[0]) / 2)')"
    move "$cx" "$cy"; sleep .6
    check "over the small row, it stays out" test_ "($(widthOf "$three") - $far) | fabs < 2"
    move "$cx" $(($(top "$one") - 20)); sleep .7
    check "pushed up past it, it is as it was" test_ "($(widthOf "$three") - $near) | fabs < 2"
    probe key 1 0 >/dev/null; sleep .8
    lift
    check "Escape puts it back" is "$(row)" "${names[0]}${names[2]}${names[3]}${names[1]}"
    # Let go about the place it was lifted from, it is home.
    home() { board boardState | jq --arg on "$on" --argjson l "$mx" --argjson w "$(widthOf "$three")" '[.[] | select(.output == $on and .id != "'"$one"'") | .drawn[0]] | min - $w * .5 | floor'; }
    for by in "12 10" "-12 -10" "0 30"; do
        read -r x y < <(at "$one"); was=$(others '')
        press "$x" "$y"; move "$x" $((y - 24)); sleep .1
        move "$x" $((low + 30)); sleep .7; tx=$(home)
        move $((tx + ${by% *})) $((cy + ${by#* })); sleep .9
        lift
        check "pulled down and let go on its own place, $by off, it is home" is "$(others '')" "$was"
    done

    # Out, it goes between two others in one stroke.
    use "$one"; [ "$(spread)" = true ] || { probe key 31 125 >/dev/null; sleep 1; }
    read -r x y < <(at "$one")
    press "$x" "$y"; move "$x" $((y - 24)); sleep .1
    move "$x" $((low + 30)); sleep .7
    seam=$(others "$one" | jq '(.[0][1] + .[1][0]) / 2 | floor')
    for step in 0 1 2 3 4 5 6; do move $((x + (seam - x) * step / 6)) $((low + 30 - (low + 30 - cy) * step / 6)); sleep .03; done
    echo "$on: picked up at $x, let go at $seam: $(others "$one")"
    lift
    check "pulled down and let go between two others, it goes there" is "$(row)" "${names[2]}${names[0]}${names[3]}${names[1]}"
    check "and the row is back at its size" test_ "($(widthOf "$three") - $near) | fabs < 2"
    probe key 1 0 >/dev/null; sleep .6; use "$one"
    for _ in 1 2 3; do [ "$(row)" = "${names[0]}${names[2]}${names[3]}${names[1]}" ] && break; probe keyHeld 105 1 125 42 >/dev/null; sleep 1; done

    # A notch of the wheel is one book, whichever way, and stops on one.
    probe key 1 0 >/dev/null; sleep .8; use "$one"; probe key 31 125 >/dev/null; sleep 1
    probe pointer "$cx" "$cy" >/dev/null; sleep .1
    probe wheel -20 >/dev/null; sleep .8
    for name in 2 3; do
        probe wheel 1 >/dev/null; sleep .6
        echo "$on: notch $name: $(others '' | jq -c --argjson c "$cx" 'map((.[0] + .[1]) / 2 - $c | round)')"
    done
    # One book alone there, or two with the middle between them.
    check "two notches on, a whole view stands in the middle" test_ "$(others '' | jq --argjson c "$cx" '(map((.[0] + .[1]) / 2) + ([.[:-1], .[1:]] | transpose | map((.[0][1] + .[1][0]) / 2))) | any(. - $c | fabs < 2)')"
    lefts=$(others '' | jq -c 'map(.[0] | round)')
    probe wheel 1 >/dev/null; sleep .6; probe wheel -1 >/dev/null; sleep .6
    check "and one on and one back is where it was" is "$(others '' | jq -c 'map(.[0] | round)')" "$lefts"
    probe key 1 0 >/dev/null; sleep .8
done

# A Stack in the middle: a slow stroke sideways brings its cards forward.
on=Virtual-0
read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
one=$(idOf A) three=$(idOf C)
use "$one"; probe pointer "$cx" "$cy" >/dev/null
probe key 31 125 >/dev/null; sleep 1
read -r x y < <(at "$one"); read -r tx ty < <(at "$three")
press "$x" "$y"; move "$x" $((y - 24)); sleep .4
# Held at that side, the row turns and brings that card to the middle.
move $((mx + mw - 6)) "$cy"
for _ in {1..60}; do read -r tx ty < <(at "$three"); ((tx <= cx + 40)) && break; sleep .05; done
move "$cx" "$cy"; sleep .2
read -r tx ty < <(at "$three")
move "$tx" "$cy"; sleep 2; lift
fronts() { board boardState | jq -r --arg on "$on" '.[] | select(.output == $on and .stack > 1 and (.behind | not)) | .id'; }
check "rested on another's middle, a Stack" is "$(fronts)" "$one"
probe key 1 0 >/dev/null; sleep .8; use "$one"; probe key 31 125 >/dev/null; sleep 1
echo "the Stack: spread $(spread), $(others '')"
read -r x y < <(at "$one")
probe down 7 "$x" "$y" >/dev/null
for step in 4 8 12 16 22 30 40 55 70 85 100 110; do probe motion 7 $((x - step)) "$y" >/dev/null; sleep .05; done
probe up 7 >/dev/null; sleep .8
check "a slow stroke brings its next card forward" is "$(fronts) $(spread)" "$three true"
# Its front card picked up and let go over its own Stack, soon or rested, goes
# back where it was.
places() { board boardState | jq -c --arg on "$on" '[.[] | select(.output == $on) | {id, behind, stack, at: (.drawn | map(round))}] | sort_by(.id)'; }
for held in .1 2; do
    whole=$(places)
    read -r x y < <(at "$three")
    press "$x" "$y"; move "$x" $((y - 24)); sleep .3; move $((x + 60)) $((y + 20)); sleep .2; move $((x + 25)) $((y + 10)); sleep "$held"; lift; sleep .6
    check "over its own Stack after $held s, back where it was" is "$(places)" "$whole"
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board hand: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card in the hand in a Board'"'"'s Spread has the row part, slide and go out under it, its own place kept open'
