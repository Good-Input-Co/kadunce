#!/usr/bin/env bash
# A Board whose views are always whole ([Board] WholeViews): a window opens
# right after the view in use, a side edge pairs it with that view, the top
# edge gives it a view of its own, the lines size a view inside itself, and
# one minimized comes back to its side and its width.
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
# Every view from the left, "A,B|C/D": books apart by commas, and the windows
# of one book, from the top, by strokes.
views() {
    board boardState | jq -r --argjson rail "$(board rail Virtual-1)" --argjson x "$mx" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == "Virtual-1" and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), left: (.drawn[0] | round), top: .drawn[1]}]
        | group_by(.at / $rail.view | floor)
        | map(group_by(.left) | map(sort_by(.top) | map(.name) | join("/")) | join(",")) | join("|")'
}
# Which view is on the screen, counted from 0, and only ever a whole one.
shown() { board rail Virtual-1 | jq '.offset / .view'; }
# The widths of the books, as shares of the screen.
widths() { board rail Virtual-1 | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
whole() { board rail Virtual-1 | jq -e '.view as $v | (.width / $v | . - round | fabs < .002) and (.offset / $v | . - round | fabs < .002)'; }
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

# 1. The first fills the view, the second shares it, the third starts one.
open A; a=$(idOf A); app=$(app "$a" .appId)
check "alone, it fills the view" is "$(views) $(widths)" "A [100]"
open B; b=$(idOf B)
check "the second has the other half" is "$(views) $(widths)" "A,B [50,50]"
open C; c=$(idOf C)
check "the third opens a view" is "$(views) $(widths) $(shown)" "A,B|C [50,50,100] 1"
open D; d=$(idOf D)
check "the fourth fills that one up" is "$(views)" "A,B|C,D"
use "$a"
check "using one shows its view" is "$(shown)" 0
open E; e=$(idOf E)
check "from the first view, one opens right after it" is "$(views) $(shown)" "A,B|E|C,D 1"
check "in use" is "$(app "$e" .focused)" true
check "every view is whole" whole

# 2. Paging goes a view at a time, and stops at one.
board page Virtual-1 1 >/dev/null; sleep .9
check "a page on is the next view" is "$(shown)" 2
board page Virtual-1 -1 >/dev/null; sleep .9; board page Virtual-1 -1 >/dev/null; sleep .9
check "two back is the first" is "$(shown)" 0
board slideTo Virtual-1 $((mw * 7 / 10)) false >/dev/null; sleep .1
board slideTo Virtual-1 $((mw * 7 / 10)) true >/dev/null; sleep .9
check "let go between two, it rests on a whole one" is "$(shown)" 1

# 3. Drops: a side edge pairs with the view, the top edge gives a view.
use "$a"
drop "$e" $((mx + mw - 4)) "$cy"
check "a side edge of a full view gives a view beside it" is "$(views)" "A,B|E|C,D"
use "$e"
drop "$b" $((mx + 4)) "$cy"
check "a side edge pairs it with the view" is "$(views)" "A|B,E|C,D"
use "$b"
drop "$b" "$cx" $((my + 1))
check "the top edge gives it a view of its own" is "$(views) $(shown)" "A|E|B|C,D 2"
use "$a"
read -r x y < <(at "$a" .95 .5)
drop "$b" "$x" "$y"
check "a card's side: beside it" is "$(views) $(widths)" "A,B|E|C,D [50,50,100,50,50]"
read -r x y < <(at "$a" .5 .95)
drop "$e" "$x" "$y"
check "a card's foot: under it, in its book" is "$(views)" "A/E,B|C,D"
check "no room was left behind" whole

# 4. Minimized, the view closes up; back, it has its side and its width.
use "$c"; read -r x y < <(at "$c" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x - mw / 10)) "$y" >/dev/null; sleep .2
probe contactMotion $((x - mw / 5)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths)
check "a line gives what one book loses to the other" jq -en --argjson w "$sized" '$w[2] < 45 and ($w[2] + $w[3] - 100 | fabs) <= 1'
probe minimizeWindow "$c" true >/dev/null; sleep 1
check "minimized: the other fills the view" is "$(views) $(widths)" "A/E,B|D [50,50,100]"
probe minimizeWindow "$c" false >/dev/null; sleep 1.2
check "back: its side and its width" is "$(views) $(widths)" "A/E,B|C,D $sized"
probe minimizeWindow "$c" true >/dev/null; sleep .8
probe minimizeWindow "$d" true >/dev/null; sleep 1
check "both minimized: their view is gone" is "$(views)" "A/E,B"
probe minimizeWindow "$d" false >/dev/null; sleep 1.2
check "one back: a view of its own" is "$(views)" "A/E,B|D"
probe minimizeWindow "$c" false >/dev/null; sleep 1.2
check "both back: as they were" is "$(views) $(widths)" "A/E,B|C,D $sized"

# 5. Meta+B evens the view in use and moves nothing.
use "$c"
probe key 48 125 >/dev/null; sleep 1.2
check "Meta+B evens the view" is "$(views) $(widths)" "A/E,B|C,D [50,50,50,50]"

# 6. A window closed gives its room to the rest of its view.
client closeCompanion D >/dev/null; sleep 1
check "closed: the one left fills the view" is "$(views) $(widths)" "A/E,B|C [50,50,100]"
client closeCompanion C >/dev/null; sleep 1
check "the last of a view closed: the view goes" is "$(views) $(shown)" "A/E,B 0"

# 7. Switched off and on, the views are dealt again as they stood.
open F; f=$(idOf F)
stood="$(views) $(widths)"
board setBoard Virtual-1 false >/dev/null; sleep 1.2
board setBoard Virtual-1 true >/dev/null; sleep 2
check "off and on: every view as it was" is "$(views) $(widths)" "$stood"

# 8. Spread shows it pulled back and gives it back whole.
probe key 31 125 >/dev/null; sleep 1
probe key 1 0 >/dev/null; sleep 1
check "out of Spread, a whole view" whole
check "and nothing moved" is "$(views) $(widths)" "$stood"

# 9. Its display taken away and given back, the views are as they were.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
check "unplugged: every window is on the display left" is "$(probe windowFacts | jq '[.[] | select(.class == "unload-client")] | all(.output == "Virtual-0" and .onDisplay)')" true
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3
check "plugged in again: every view as it was" is "$(views) $(widths)" "$stood"

# 10. Three open, their pair's line moved, then one of the pair closed: the
# other view never changes, and both left are whole on the screen.
check "a pair, and one with a view to itself" is "$(views) $(widths)" "A/E,B|F [50,50,100]"
use "$b"; read -r x y < <(at "$b" 0 .5)
probe pointer $((x - 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x - mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x - mw / 10)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
check "the pair is uneven, the third as it was" jq -en --argjson w "$(widths)" '$w[0] < 45 and ($w[0] + $w[1] - 100 | fabs) <= 1 and $w[2] == 100'
client closeCompanion B >/dev/null; sleep 1.2
check "one closed: a whole view each" is "$(views) $(widths)" "A/E|F [100,100]"
onscreen() { of "$1" "(.tier == \"live\") and .frame[0] >= $mx and .frame[0] + .frame[2] <= $((mx + mw)) and .frame[2] > $((mw * 9 / 10))"; }
use "$a"; check "the one left of the pair is all on the screen" is "$(onscreen "$a")" true
use "$f"; check "and so is the third" is "$(onscreen "$f")" true

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the views of a Board are always whole'
