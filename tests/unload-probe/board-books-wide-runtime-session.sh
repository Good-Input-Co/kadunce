#!/usr/bin/env bash
# A Board whose views are always whole ([Board] WholeViews) on an ultrawide
# display: it is measured to hold three books, a window alone stands in the
# middle, and each that opens shares the view until it is full.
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
        echo "FAIL: board books wide: $name: $*" >&2; failures=$((failures + 1))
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
# On the other display, for later.
open W
board setBoard Virtual-1 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"


open A; a=$(idOf A); app=$(app "$a" .appId)
check "alone, it stands in the middle, two books wide" jq -en --argjson w "$(of "$a" .drawn)" --argjson x "$mx" --argjson all "$mw" \
    '($w[2] / $all - 2 / 3 | fabs) < .02 and ($w[0] - $x + $w[2] / 2 - $all / 2 | fabs) < 3'
check "and its window is there" is "$(of "$a" '.frame == .drawn')" true
open B; b=$(idOf B)
check "two share the view" is "$(views) $(widths)" "A,B [50,50]"
open C; c=$(idOf C)
check "three share it" is "$(views) $(widths)" "A,B,C [33,33,33]"
open D; d=$(idOf D)
check "the view turns by one to the fourth" is "$(views) $(widths) $(shown)" "A,B,C,D [33,33,33,33] 1"
drop "$c" $((mx + mw - 4)) "$cy"
check "a side edge sets it after the view" is "$(views) $(shown)" "A,B,D,C 1"
use "$a"; read -r x y < <(at "$a" .95 .5)
drop "$d" "$x" "$y"
check "between two others" is "$(views) $(shown)" "A,D,B,C 0"
probe minimizeWindow "$d" true >/dev/null; sleep 1
check "minimized: the others are all shown" is "$(views) $(widths)" "A,B,C [33,33,33]"
probe minimizeWindow "$d" false >/dev/null; sleep 1.2
check "back between them" is "$(views) $(widths)" "A,D,B,C [33,33,33,33]"
use "$b"; probe keyHeld 106 1 125 42 >/dev/null; sleep 1
check "a key trades places with the next one along" is "$(views)" "A,D,C,B"
check "every view is whole" whole

# One from the other display let go onto a card makes a Stack there, and one
# minimized out of a Stack goes back into it: the widths beside it stay.
for name in C D; do client closeCompanion "$name" >/dev/null; sleep 1; done
use "$a"; drop "$b" $((mx + mw - 4)) "$cy"
probe key 48 125 >/dev/null; sleep 1
check "two are left, even" is "$(views) $(widths)" "A,B [50,50]"
use "$a"; read -r x y < <(at "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x + mw / 10)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
uneven=$(widths)
check "the line moved" test "$(jq '.[0]' <<<"$uneven")" -gt 55
w=$(idOf W)
use "$a"; read -r x y < <(at "$b" .5 .5)
carry "$w"; aim "$x" "$y" >/dev/null; sleep 1.2; aim "$x" "$y" >/dev/null
kad placeApplication "$app" "$w" "$x" "$y" "drop-$RANDOM"; sleep 1.5
check "onto a card from the other display: a Stack, the widths kept" is "$(widths) $(of "$w" .stack)" "$uneven 2"
probe minimizeWindow "$w" true >/dev/null; sleep 1.2
check "minimized out of it: the widths kept" is "$(widths)" "$uneven"
probe minimizeWindow "$w" false >/dev/null; sleep 1.5
check "back in its Stack: the widths kept" is "$(widths) $(of "$w" .stack)" "$uneven 2"

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books wide: $failures checks failed" >&2; exit 1; fi
echo 'PASS: an ultrawide display holds as many books as it is measured for'
