#!/usr/bin/env bash
# A window alone in its view on a monitor: an edge pulled in gives it half the
# view and a corner a quarter, in the middle; the room beside it still turns the
# view, clicked; another let go there stands beside it. Then the wheel turned
# with a card in the hand, which makes it narrower or wider.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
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
        echo "FAIL: board alone: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail Virtual-1 | jq -c '{offset, view, width, columns}')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
# Every run from the left, "A,B,C|D/E": books apart by commas, and the windows
# of one book, from the top, by strokes.
views() {
    board boardState | jq -r --argjson rail "$(board rail Virtual-1)" --argjson x "$mx" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == "Virtual-1" and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), top: .drawn[1]}] as $all
        | [$rail.columns[] | . as $c | [$all[] | select(.at >= $c[0] and .at < $c[0] + $c[1])] | sort_by(.top) | map(.name) | join("/")] as $books
        | [$rail.runs | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
}
# Where the view is, counted from 0: at every book of a run with others beside
# it to fill the screen; null between two of those.
shown() {
    board rail Virtual-1 | jq '. as $r | [.runs | foreach .[] as $n (0; . + $n; [. - $n, .])]
        | [.[] | $r.columns[.[0]:.[1]] as $run | if ($run | length) == 1 then $run[0][0] + $run[0][1] / 2 - $r.view / 2
               else $run[][0] | select(. == $run[0][0] or . + $r.view <= $run[-1][0] + $run[-1][1] + 3) end]
        | map((. - $r.offset | fabs) < 3) | index(true)'
}
# The widths of the books, as shares of the screen.
widths() { board rail Virtual-1 | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
whole() { test "$(shown)" != null; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
aim() { kad aimPlacement "$1" "$2"; }
drop() { carry "$1"; aim "$2" "$3" >/dev/null; sleep .1; kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; sleep 1.2; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
open T
board setBoard Virtual-1 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"

title_of() { probe titleBarOf "$1" | jq -r '"\(.x | floor) \(.y | floor)"'; }
# Carried by its title bar to a point, and let go after $4 s there.
carry_to() {
    local x y
    read -r x y < <(title_of "$1")
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
    probe contactMotion $(((x + $2) / 2)) $(((y + $3) / 2)) >/dev/null; sleep .1
    probe contactMotion "$2" "$3" >/dev/null; sleep "$4"
    [[ ${5:-} == held ]] && return
    probe contactButton false >/dev/null; sleep 1.2
}
size() { of "$1" .frame | jq -r --argjson w "$mw" --argjson h "$mh" '"\(.[2] / $w * 100 | round) \(.[3] / $h * 100 | round)"'; }
middle() { of "$1" .frame | jq --argjson x "$cx" '(.[0] + .[2] / 2 - $x | fabs) < 2'; }
corner() { of "$1" .frame | jq -r '"\(.[0] + .[2] + 3 | floor) \(.[1] + .[3] + 3 | floor)"'; }
right() { of "$1" .frame | jq -r '"\(.[0] + .[2] + 3 | floor) \(.[1] + .[3] / 2 | floor)"'; }
# The hand on a point, pulled to another and let go.
pull() {
    probe pointer "$1" "$2" >/dev/null; sleep .3
    probe contactButton true >/dev/null; sleep .1
    for i in 1 2 3 4 5; do probe contactMotion $(($1 + ($3 - $1) * i / 5)) $(($2 + ($4 - $2) * i / 5)) >/dev/null; sleep .04; done
    probe contactButton false >/dev/null; sleep 1
}
about() { test "$(jq -n "($1 - $2 | fabs) <= $3")" = true; }
kad setDisplaySizing Virtual-1 solo >/dev/null
for title in A B; do open "$title"; probe serverDecorate "$(idOf "$title")" >/dev/null; done
sleep .6
a=$(idOf A) b=$(idOf B)
app=$(kad workspaceContext | jq -r --arg id "$a" 'first(.applications[] | select(.windowId == $id)) | .appId')
check "each alone in its view" is "$(views)" "A|B"
read -r x y < <(right "$b")
pull "$x" "$y" $((cx + mw / 4)) "$y"
read -r w h < <(size "$b"); echo "pulled in: $w by $h"
check "its side pulled halfway in: half the view" about "$w" 50 1
check "as high as before" about "$h" 98 3
check "in the middle" is "$(middle "$b")" true
read -r x y < <(corner "$b")
pull "$x" "$y" $((cx + mw / 4)) $((cy + mh / 4))
read -r w h < <(size "$b"); echo "by its corner: $w by $h"
check "half as wide" about "$w" 50 1
check "and half as high" about "$h" 50 2
check "still in the middle" is "$(middle "$b")" true
use "$a"; use "$b"
check "away and back, the same size" is "$(size "$b")" "$w $h"
probe minimizeWindow "$b" true >/dev/null; sleep 1; probe minimizeWindow "$b" false >/dev/null; sleep 1.2
check "minimized and brought back too" is "$(size "$b")" "$w $h"
read -r x y < <(corner "$b")
pull "$x" "$y" $((mx + mw - 2)) $((my + mh - 2))
read -r w h < <(size "$b")
check "pulled out again: the whole view" about "$w" 99 1
probe pointer $((mx + 3)) "$cy" >/dev/null; sleep .2; probe button true >/dev/null; sleep .05; probe button false >/dev/null; sleep 1
check "a click beside one that fills its view turns the view" is "$(shown)" 0

# The wheel, with the card in the hand.
use "$b"; sleep .3
read -r x y < <(title_of "$b")
carry_to "$b" $((x + 60)) $((y + 60)) .2 held
was=$(of "$b" '.drawn[2]')
for i in 1 2 3 4 5 6 7 8 9; do probe wheel 1 >/dev/null; sleep .2; done
check "in the hand it keeps its size" about "$(jq -n "$(of "$b" '.drawn[2]') / $was * 100")" 100 1
check "and the width it would have is lit" is "$(of "$b" .lit)" true
probe contactButton false >/dev/null; sleep 1.2
read -r w h < <(size "$b"); echo "wheel: $w by $h"
check "the wheel toward the person: narrower" test "$w" -lt 80
check "a pause at half or two thirds" test "$w" -gt 40
check "in the middle" is "$(middle "$b")" true
narrow=$w
carry_to "$b" $((x + 60)) $((y + 60)) .2 held
for i in 1 2 3; do probe wheel -1 >/dev/null; sleep .2; done
probe contactButton false >/dev/null; sleep 1.2
read -r w h < <(size "$b")
check "and away: wider" test "$w" -gt "$narrow"
carry_to "$b" $((x + 60)) $((y + 60)) .2 held
for i in 1 2 3; do probe wheel 1 >/dev/null; sleep .05; done
probe key 1 0 >/dev/null; sleep .3; probe contactButton false >/dev/null; sleep 1
check "Escape: as it was" is "$(size "$b")" "$w $h"

# Beside one alone and narrow there is room to let another go.
use "$b"; read -r x y < <(at "$b" .5 .5)
drop "$a" $((mx + mw / 25)) "$y"
check "let go in the room beside it: they share the view" is "$(views)" "A,B"
check "and fill it" is "$(widths | jq add)" 100

# Two that share a view: the wheel gives one less, and the other the rest.
was=$(widths); read -r x y < <(title_of "$b")
carry_to "$b" $((x + 40)) $((y + 40)) .2 held
for i in 1 2 3; do probe wheel 1 >/dev/null; sleep .2; done
check "over its own place, that is lit too" is "$(of "$b" .lit)" true
sleep .9; check "and the other keeps its place while it is held" is "$(widths)" "$was"
probe contactButton false >/dev/null; sleep 1.2
echo "shared, by the wheel: $was then $(widths)"
check "one of two by the wheel: narrower" test "$(widths | jq '.[1]')" -lt "$(jq '.[1]' <<<"$was")"
check "the other has the rest" is "$(widths | jq add)" 100
check "one in view, both whole" is "$(views)" "A,B"
probe minimizeWindow "$a" true >/dev/null; sleep 1.2
read -r w h < <(size "$b")
check "alone again it fills the view" about "$w" 99 1

# Where it stands in its view, in hundredths: left, top, width, height.
part() { of "$1" .frame | jq -r --argjson x "$mx" --argjson y "$my" --argjson w "$mw" --argjson h "$mh" '"\((.[0] - $x) / $w * 100 | round) \((.[1] - $y) / $h * 100 | round) \(.[2] / $w * 100 | round) \(.[3] / $h * 100 | round)"'; }
stands() {
    local name=$1 x y w h; read -r x y w h < <(part "$2"); echo "$name: $x $y $w $h"
    check "$name" test "$(jq -n "(($x - $3) | fabs) <= 2 and (($y - $4) | fabs) <= 3 and (($w - $5) | fabs) <= 2 and (($h - $6) | fabs) <= 4")" = true
}
key() { probe keyHeld "$1" 1 125 42 >/dev/null; sleep 1.1; }
Up=103 Down=108 Left=105 Right=106
use "$b"
key $Left; stands "Meta+Shift+Left: the left half" "$b" 0 0 50 98
key $Up; stands "Up: its top quarter" "$b" 0 0 50 49
key $Right; stands "Right: the quarter across" "$b" 50 0 50 49
key $Down; key $Down; stands "Down twice: the bottom one" "$b" 50 50 50 49
key $Up; key $Left; stands "Up and Left: the middle, as wide as the half" "$b" 25 0 50 98
key $Left; stands "Left again: the left half" "$b" 0 0 50 98
key $Right; key $Up; stands "Right and Up: the whole view" "$b" 0 0 99 98
key $Up; stands "Up again: still a card, not the bare screen" "$b" 0 0 99 98
key $Left; key $Up; key $Up; stands "Up from the top quarter: the whole view" "$b" 0 0 99 98
carry_to "$b" $((mx + 6)) "$cy" .1
stands "let go at the left edge: that half" "$b" 0 0 50 98
carry_to "$b" $((mx + mw - 6)) $((my + mh / 14)) .1
stands "near the top of the right edge: that quarter" "$b" 50 0 50 49
carry_to "$b" $((mx + mw / 5)) $((my + mh * 3 / 5)) .1
stands "in the open beside it: the whole view" "$b" 0 0 99 98
carry_to "$b" $((mx + mw - 6)) "$cy" .1
stands "at the right edge: that half" "$b" 50 0 50 98
probe minimizeWindow "$a" false >/dev/null; sleep 1.2
use "$b"; echo "with the other back: $(views) $(widths)"
read -r x y < <(at "$b" .5 .9)
carry_to "$a" "$x" "$y" .1
echo "one under the other: $(views)"
check "the two share a book" test "$(views | tr -cd / | wc -c)" = 1
read -r x y w h < <(part "$b"); echo "it has $x $y $w $h"
check "which has all of the view" about "$w" 99 1
probe minimizeWindow "$a" true >/dev/null; sleep 1.2

# Carried over another display, the wheel sizes it for the place there, be it
# empty or beside another; back over its own it is as it was.
board setBoard Virtual-0 true >/dev/null; sleep .6
read -r ox oy ow oh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
there() { of "$1" '"\(.output) \(.frame[2] / '"$ow"' * 100 | round)"' | tr -d '"'; }
for id in $(board boardState | jq -r '.[] | select(.output == "Virtual-0") | .id'); do probe minimizeWindow "$id" true >/dev/null; sleep .5; done
open O; o=$(idOf O); probe serverDecorate "$o" >/dev/null; sleep .4
[[ $(app "$o" .output) == Virtual-1 ]] || { probe sendCaptionToOutput O Virtual-1 >/dev/null; sleep 1.2; }
use "$o"
carry_to "$o" $((ox + ow / 2)) $((oy + oh / 2)) .3 held
for i in 1 2 3 4 5 6 7 8 9; do probe wheel 1 >/dev/null; sleep .2; done
probe contactButton false >/dev/null; sleep 1.6
read -r on w < <(there "$o"); echo "across, onto an empty display: $on $w"
check "let go on the empty display" is "$on" Virtual-0
check "as narrow as the wheel made it" test "$w" -lt 80
check "and no less than a third" test "$w" -gt 30
use "$b"; was=$(size "$b")
carry_to "$b" $((ox + ow - 12)) $((oy + oh / 2)) .5 held
for i in 1 2 3; do probe wheel 1 >/dev/null; sleep .2; done
probe contactMotion "$cx" "$cy" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1.2
check "taken there, sized, and brought back: as it was" is "$(size "$b")" "$was"
use "$b"
carry_to "$b" $((ox + ow - 12)) $((oy + oh / 2)) .5 held
for i in 1 2 3; do probe wheel 1 >/dev/null; sleep .2; done
probe contactButton false >/dev/null; sleep 1.6
read -r on w < <(there "$b"); echo "across, beside another: $on $w; $(there "$o")"
check "let go beside the one there" is "$on" Virtual-0
check "narrower than half" test "$w" -lt 48
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board alone: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card alone on a monitor is sized by its edges, and any by the wheel in the hand'
