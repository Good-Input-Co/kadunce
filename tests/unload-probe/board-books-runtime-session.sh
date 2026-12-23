#!/usr/bin/env bash
# A Board whose views are always whole ([Board] WholeViews): its books stand in
# a row the view turns along by one, any two beside each other filling it. A
# window opens right after the view in use, a side edge sets it beside that
# view, the top edge gives it a view of its own, a line sizes the books all
# along the row, and one minimized comes back to its side and its width.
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
        echo "FAIL: board books: $name: $*" >&2; failures=$((failures + 1))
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
board setBoard Virtual-1 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"

# 1. The first fills the view, the second shares it, and the view turns by one
# to the third, which the second then shares it with.
open A; a=$(idOf A); app=$(app "$a" .appId)
check "alone, it fills the view" is "$(views) $(widths)" "A [100]"
open B; b=$(idOf B)
check "the second has the other half" is "$(views) $(widths)" "A,B [50,50]"
open C; c=$(idOf C)
check "the third stands beside the second" is "$(views) $(widths) $(shown)" "A,B,C [50,50,50] 1"
open D; d=$(idOf D)
check "the fourth beside the third" is "$(views) $(shown)" "A,B,C,D 2"
use "$a"
check "using one shows it" is "$(shown)" 0
open E; e=$(idOf E)
check "from the first view, one opens right after it" is "$(views) $(shown)" "A,B,E,C,D 1"
check "in use" is "$(app "$e" .focused)" true
check "the view is whole" whole

# 2. Paging goes a book at a time, and stops at one.
board page Virtual-1 1 >/dev/null; sleep .9
check "a page on is the next book" is "$(shown)" 2
board page Virtual-1 -1 >/dev/null; sleep .9; board page Virtual-1 -1 >/dev/null; sleep .9
check "two back is the first" is "$(shown)" 0
board slideTo Virtual-1 $((mw * 4 / 10)) false >/dev/null; sleep .1
board slideTo Virtual-1 $((mw * 4 / 10)) true >/dev/null; sleep .9
check "let go between two, it rests on whole books" is "$(shown)" 1

# 3. Drops: a side edge sets one beside the view, the top edge alone.
use "$a"
drop "$c" $((mx + mw - 4)) "$cy"
check "the right edge: after the view" is "$(views) $(shown)" "A,B,C,E,D 1"
drop "$d" $((mx + 4)) "$cy"
check "the left edge: before it" is "$(views) $(shown)" "A,D,B,C,E 1"
drop "$d" "$cx" $((my + 1))
check "the top edge gives it a view of its own" is "$(views) $(widths) $(shown)" "A,B|D|C,E [50,50,100,50,50] 1"
use "$a"
read -r x y < <(at "$a" .95 .5)
drop "$d" "$x" "$y"
check "a card's side: beside it, and the rest go on as one" is "$(views) $(widths) $(shown)" "A,D,B,C,E [50,50,50,50,50] 0"
read -r x y < <(at "$a" .5 .95)
drop "$e" "$x" "$y"
check "a card's foot: under it, in its book" is "$(views)" "A/E,D,B,C"
check "no room was left behind" whole

# 4. One sized gives those on both sides of it the width that is left.
# Minimized, the row closes up; back, it has its side and its width.
use "$c"; read -r x y < <(at "$b" 1 .5)
check "the last two are shown" is "$(shown)" 2
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x - mw / 10)) "$y" >/dev/null; sleep .2
probe contactMotion $((x - mw / 5)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths)
check "a line gives what one book loses to the other, all along" jq -en --argjson w "$sized" '$w[2] < 45 and $w[0] == $w[2] and $w[1] == $w[3] and ($w[2] + $w[3] - 100 | fabs) <= 1'
check "and the view stays on the two" is "$(shown)" 2
probe minimizeWindow "$b" true >/dev/null; sleep 1
check "minimized: those beside it share a view" is "$(views) $(widths)" "A/E,D,C $(jq -c '.[:3]' <<<"$sized")"
check "whole" whole
probe minimizeWindow "$b" false >/dev/null; sleep 1.2
check "back: its side and its width" is "$(views) $(widths)" "A/E,D,B,C $sized"
probe minimizeWindow "$c" true >/dev/null; sleep .8
probe minimizeWindow "$b" true >/dev/null; sleep 1
check "both minimized: the row closes up" is "$(views) $(shown)" "A/E,D 0"
probe minimizeWindow "$c" false >/dev/null; sleep 1.2
check "one back: at the end" is "$(views)" "A/E,D,C"
probe minimizeWindow "$b" false >/dev/null; sleep 1.2
check "both back: as they were" is "$(views) $(widths)" "A/E,D,B,C $sized"

# 5. Meta+B evens the row in use and moves nothing.
use "$c"
probe key 48 125 >/dev/null; sleep 1.2
check "Meta+B evens the row" is "$(views) $(widths)" "A/E,D,B,C [50,50,50,50]"

# 6. A window closed gives its room to those beside it.
client closeCompanion D >/dev/null; sleep 1
check "closed: the row closes up" is "$(views) $(widths)" "A/E,B,C [50,50,50]"
check "and the view is whole" whole
client closeCompanion C >/dev/null; sleep 1
check "the last closed: the two left are shown" is "$(views) $(shown)" "A/E,B 0"

# 7. Switched off and on, the row is dealt again as it stood.
open F; f=$(idOf F)
stood="$(views) $(widths)"
check "three in a row" is "$stood" "A/E,B,F [50,50,50]"
board setBoard Virtual-1 false >/dev/null; sleep 1.2
board setBoard Virtual-1 true >/dev/null; sleep 2
check "off and on: every one as it was" is "$(views) $(widths)" "$stood"

# 8. Spread shows it pulled back and gives it back whole.
probe key 31 125 >/dev/null; sleep 1
probe key 1 0 >/dev/null; sleep 1
check "out of Spread, a whole view" whole
check "and nothing moved" is "$(views) $(widths)" "$stood"

# 9. Its display taken away and given back, they stand as they did.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
check "unplugged: every window is on the display left" is "$(probe windowFacts | jq '[.[] | select(.class == "unload-client")] | all(.output == "Virtual-0" and .onDisplay)')" true
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3
check "plugged in again: every one as it was" is "$(views) $(widths)" "$stood"

# 10. Three open, the middle one sized, then closed: both left are whole on
# the screen, beside each other.
use "$a"; read -r x y < <(at "$b" 0 .5)
check "the first two are shown" is "$(shown)" 0
probe pointer $((x - 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x - mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x - mw / 10)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
check "the first and the third have what the second leaves" jq -en --argjson w "$(widths)" '$w[0] < 45 and ($w[0] + $w[1] - 100 | fabs) <= 1 and $w[2] == $w[0]'
onscreen() { of "$1" "(.tier == \"live\") and .frame[0] >= $mx and .frame[0] + .frame[2] <= $((mx + mw)) and .frame[2] > $((mw * 3 / 10))"; }
check "the first two are all on the screen" is "$(onscreen "$a") $(onscreen "$b")" "true true"
board page Virtual-1 1 >/dev/null; sleep .9
check "a turn on, the last two are" is "$(shown) $(onscreen "$b") $(onscreen "$f")" "1 true true"
client closeCompanion B >/dev/null; sleep 1.2
check "the middle one closed: the two share the view" is "$(views) $(shown) $(onscreen "$a") $(onscreen "$f")" "A/E,F 0 true true"

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the view of a Board is always whole'
