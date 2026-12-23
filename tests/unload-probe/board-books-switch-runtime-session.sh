#!/usr/bin/env bash
# Whole views switched on and off over a Board that already holds windows, of
# uneven widths and one above another, with no sign-in between.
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
        echo "FAIL: board books switch: $name: $*" >&2; failures=$((failures + 1))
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
        | [($rail.runs | if length > 0 then . else [$books | length] end) | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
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

# Whole views on or off, as someone would switch them: the Board is off for it.
wholeViews() {
    kwriteconfig6 --file kaduncerc --group Board --key WholeViews "$1"
    board setBoard Virtual-1 false >/dev/null; sleep 1.2
    board setBoard Virtual-1 true >/dev/null; sleep 2
}
# The windows from the left, whatever holds them.
order() { board boardState | jq -r --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
    '[.[] | select(.output == "Virtual-1" and (.behind | not)) | {name: $names[.id], x: .drawn[0], y: .drawn[1]}] | sort_by(.x, .y) | map(.name) | join(" ")'; }
sized() { board boardState | jq -e '[.[] | select(.output == "Virtual-1" and (.behind | not))] | length == 5 and all(.drawn[2] >= 240 and .drawn[3] >= 160)'; }

# 1. A Board as it is without them: uneven, and one above another.
open A; a=$(idOf A); app=$(app "$a" .appId)
open B; b=$(idOf B)
open C; c=$(idOf C)
use "$a"
open D
open E; e=$(idOf E)
use "$a"
read -r x y < <(at "$a" .5 .85)
drop "$e" "$x" "$y"
check "one stands under another" grep -q "/" <<<"$(views)"
before=$(order) shape="$(views) $(widths)"
echo "without whole views: $shape"
check "five windows stand there" sized

# 2. Switched on: whole views, the same windows in the same order.
wholeViews true
echo "with them: $(views) $(widths)"
check "every view is whole" whole
check "no window is lost or small" sized
check "in the order they stood" is "$(order)" "$before"
use "$c"
check "the view of the one in use is whole" whole
on="$(views) $(widths)"

# 3. Switched off again: the Board as it is without them, none lost.
wholeViews false
echo "without them again: $(views) $(widths)"
check "off: no window is lost or small" sized
check "off: in the order they stood" is "$(order)" "$before"
open F
check "off: a window still opens" test -n "$(idOf F)"
client closeCompanion F >/dev/null; sleep 1

# 4. And on once more.
wholeViews true
check "on again: every view is whole" whole
check "on again: as they were" is "$(views) $(widths)" "$on"

check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books switch: $failures checks failed" >&2; exit 1; fi
echo 'PASS: whole views switch on and off over a Board in use'
