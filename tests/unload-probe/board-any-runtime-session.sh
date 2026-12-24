#!/usr/bin/env bash
# A Board whose views are always whole ([Board] WholeViews): a window opens
# right after the view in use, a side edge pairs it with that view, the top
# edge gives it a view of its own, the lines size a view inside itself, and
# one minimized comes back to its side and its width.
#
# Needs the tablet fixture, whose first display stands for the built-in one:
# there a card alone in its view pairs at a side edge, as on a monitor it
# takes a half (board-alone). Every check is reported, so a failure does not hide the ones after it.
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
        echo "FAIL: board any: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail Virtual-0 | jq -c '{offset, view, width, columns}')"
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
    board boardState | jq -r --argjson rail "$(board rail Virtual-0)" --argjson x "$mx" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == "Virtual-0" and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), top: .drawn[1]}] as $all
        | [$rail.columns[] | . as $c | [$all[] | select(.at >= $c[0] and .at < $c[0] + $c[1])] | sort_by(.top) | map(.name) | join("/")] as $books
        | [$rail.runs | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
}
# Where the view is, counted from 0: at every book of a run with others beside
# it to fill the screen; null between two of those.
shown() {
    board rail Virtual-0 | jq '. as $r | [.runs | foreach .[] as $n (0; . + $n; [. - $n, .])]
        | [.[] | $r.columns[.[0]:.[1]] as $run | if ($run | length) == 1 then $run[0][0] + $run[0][1] / 2 - $r.view / 2
               else $run[][0] | select(. == $run[0][0] or . + $r.view <= $run[-1][0] + $run[-1][1] + 3) end]
        | map((. - $r.offset | fabs) < 3) | index(true)'
}
# The widths of the books, as shares of the screen.
widths() { board rail Virtual-0 | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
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
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
# The test's own window stays out of it.
client hideMain; sleep .6
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
check "a flag written since it loaded is read" is "$(board setBoard Virtual-0 true)" on
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"

# 1. Each opens in a view of its own, right after the one in use.
open A; a=$(idOf A); app=$(app "$a" .appId)
check "alone, it fills the view" is "$(views) $(widths)" "A [100]"
open B; b=$(idOf B)
check "half is tight to start in: a view each" is "$(views) $(shown)" "A|B 1"
use "$a"
open C; c=$(idOf C)
check "from the first view, right after it" is "$(views) $(shown)" "A|C|B 1"

# 2. By hand: a side edge pairs, the top parts, paging goes a view at a time.
drop "$b" $((mx + mw - 4)) "$cy"
check "a side edge pairs it" is "$(views) $(widths)" "A|C,B [100,50,50]"
board page Virtual-0 -1 >/dev/null; sleep .9
check "a page back" is "$(shown)" 0
probe key 106 125 >/dev/null; sleep 1
check "Meta and an arrow turns the view" is "$(shown)" 1
probe minimizeWindow "$b" true >/dev/null; sleep 1
check "minimized: the other is single" is "$(views) $(widths)" "A|C [100,100]"
probe minimizeWindow "$b" false >/dev/null; sleep 1.2
check "back: its side" is "$(views) $(widths)" "A|C,B [100,50,50]"

# 3. Spread by its key, and what a finger does there.
middle() { of "$1" .drawn | jq -r '"\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
# From the middle of a card, by so much, in so many steps of 15 ms.
stroke() {
    local x y step
    read -r x y < <(middle "$1")
    probe down 3 "$x" "$y" >/dev/null; sleep .04
    for ((step = 1; step <= $4; ++step)); do probe motion 3 $((x + $2 * step / $4)) $((y + $3 * step / $4)) >/dev/null; sleep .015; done
    ((${5:-0})) && sleep .3
    probe up 3 >/dev/null
}
spread() { board rail Virtual-0 | jq .spread; }
probe key 31 125 >/dev/null; sleep 1.2
check "the key opens Spread" is "$(spread) $(board boardState | jq length)" "true 3"
stroke "$b" 0 -60 6 1; sleep .8
check "lifted a little: it springs back" is "$(spread) $(views | tr -dc 'ABC' | wc -c) $(of "$b" '.drawn[1] == .seen[1]')" "true 3 true"
stroke "$b" 0 200 8 1; sleep 1
check "pulled down: out of its pair, and Spread stays" is "$(spread) $(board rail Virtual-0 | jq '.columns | length')" "true 3"
stroke "$c" 0 -220 5; sleep 1.2
check "thrown up: its app closes, and Spread stays" is "$(spread) $(board boardState | jq length) $(idOf C)" "true 2 "
probe key 1 0 >/dev/null; sleep 1
check "Escape closes it whole" whole
check "each in its own view" is "$(views)" "A|B"
use "$a"; open C; c=$(idOf C); use "$b"
probe key 31 125 >/dev/null; sleep 1.2
was=$(board rail Virtual-0 | jq .offset)
stroke "$b" 160 6 4; sleep .9; rested=$(board rail Virtual-0 | jq .offset)
echo "slid from $was, rested at $rested"
# The stroke alone is less than 300 of the Board, drawn as small as it is.
check "let go while sliding: it coasts on" test "$rested" -lt $((was - 300))
probe key 1 0 >/dev/null; sleep 1

# A finger from the bottom edge opens it, and one on a card there.
probe down 4 $cx $((my + mh - 1)) >/dev/null; for d in 40 90 150 220 300; do probe motion 4 $cx $((my + mh - d)) >/dev/null; sleep .02; done; probe up 4 >/dev/null; sleep 1.2
check "a swipe up from the bottom opens Spread" is "$(spread)" true
read -r x y < <(middle "$b"); probe down 5 "$x" "$y" >/dev/null; sleep .05; probe up 5 >/dev/null; sleep 1
check "a tap opens the card" is "$(spread) $(app "$b" .focused)" "false true"
check "whole" whole
# A flick, let go before Spread is halfway.
flick() { probe down 4 $cx $((my + mh - 1)) >/dev/null; for d in 60 120 180; do probe motion 4 $cx $((my + mh - d)) >/dev/null; done; probe up 4 >/dev/null; sleep 1.2; }
flick
check "a quick swipe up opens Spread" is "$(spread)" true
probe key 1 0 >/dev/null; sleep 1
check "and Escape closes it" is "$(spread)" false
# A finger drawn in from the outer gutter turns the view, or goes back.
swipe() {
    local x=$1 dx=$2 step
    probe down 6 "$x" "$cy" >/dev/null; sleep .04
    for step in 1 2 3 4 5 6 7 8; do probe motion 6 $((x + dx * step / 8)) $((cy + step)) >/dev/null; sleep .02; done
    sleep "${3:-0}"
    probe up 6 >/dev/null; sleep 1
}
use "$a"
swipe $((mx + mw - 3)) -500 .2
check "drawn in from the right: the next view" is "$(shown)" 1
swipe $((mx + mw - 3)) -90 .4
check "a little: it goes back" is "$(shown)" 1
# A flick: too short to turn the view but for its speed.
probe down 6 $((mx + 3)) "$cy" >/dev/null
for x in 90 180 270 360; do probe motion 6 $((mx + 3 + x)) "$cy" >/dev/null; done
probe up 6 >/dev/null; sleep 1
check "drawn in from the left, quickly: the one before" is "$(shown)" 0
swipe $((mx + 3)) 500 .2
check "before the first there is none" is "$(shown)" 0
check "whole after it" whole

# The only one in view, let go at a side edge: beside its neighbour.
order=$(views)
use "$c"
drop "$c" $((mx + mw - 4)) "$cy"
check "alone in view, the right edge pairs it with the one before" is "$order $(views)" "A|C|B A,C|B"
use "$b"
drop "$b" $((mx + mw - 4)) "$cy"
check "and beside a full view, with the last of it" is "$(views) $(shown)" "A,C,B 1"
use "$c"
drop "$c" "$cx" $((my + 1))
check "the top edge parts them" is "$(views) $(shown)" "A,B|C 1"
use "$b"
drop "$b" $((mx + 3)) "$cy"
check "the left edge, before the first of them" is "$(views) $(shown)" "B,A|C 0"
check "whole after both" whole
flick
check "a quick swipe up on the line between two opens Spread" is "$(spread)" true
probe key 1 0 >/dev/null; sleep 1

# 4. Closed one by one, the desktop is left.
for name in A B C; do client closeCompanion "$name" >/dev/null; sleep .9; done
check "nothing is left" is "$(board boardState | jq length)" 0
open D
check "and one opens again" is "$(views)" D

# 5. What is typed in Spread never reaches the window behind it, with no
# Search running to take it.
client pairTextCompanion >/dev/null; sleep 1.2
probe key 30 0 >/dev/null; sleep .4
check "typed into its field" is "$(client fieldText 'Keyboard pair')" a
probe key 31 125 >/dev/null; sleep 1.2
probe key 48 0 >/dev/null; probe key 57 0 >/dev/null; sleep .4
check "behind Spread, nothing" is "$(spread) $(client fieldText 'Keyboard pair')" "true a"
probe key 1 0 >/dev/null; sleep 1
probe key 46 0 >/dev/null; sleep .4
check "and typed again after it" is "$(client fieldText 'Keyboard pair')" ac

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board any: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the primary display can have a Board'
