#!/usr/bin/env bash
# A display with a Board is unplugged: its views are dealt out in order on the
# other display's Board. Plugged in again, they come back as they were.
#
# Needs the tablet fixture, and lets its own display hold a Board. Every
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
        echo "FAIL: board unplug: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail $at | jq -c '{offset, view, width, columns}')"
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, frame, active}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
use() { probe activateWindowId "$1" >/dev/null; sleep .8; }
# Every view from the left, "A,B|C/D": books apart by commas, and the windows
# of one book, from the top, by strokes; those of the workspace shown.
at=Virtual-1
left() { kad workspaceContext | jq --arg at "$at" '.displayContext.displays[] | select(.name == $at) | .geometry.x'; }
views() {
    board boardState | jq -r --argjson rail "$(board rail $at)" --argjson x "$(left)" --arg at "$at" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == $at and (.behind | not))
            | {name: $names[.id], at: (.drawn[0] + .drawn[2] / 2 - $x + $rail.offset), top: .drawn[1]}] as $all
        | [$rail.columns[] | . as $c | [$all[] | select(.at >= $c[0] and .at < $c[0] + $c[1])] | sort_by(.top) | map(.name) | join("/")] as $books
        | [$rail.runs | foreach .[] as $n (0; . + $n; $books[. - $n:.] | join(","))] | join("|")'
}
# Where the view is, counted from 0: at every book of a run with others beside
# it to fill the screen; null between two of those.
shown() {
    board rail $at | jq '. as $r | [.runs | foreach .[] as $n (0; . + $n; [. - $n, .])]
        | [.[] | $r.columns[.[0]:.[1]] as $run | if ($run | length) == 1 then $run[0][0] + $run[0][1] / 2 - $r.view / 2
               else $run[][0] | select(. == $run[0][0] or . + $r.view <= $run[-1][0] + $run[-1][1] + 3) end]
        | map((. - $r.offset | fabs) < 3) | index(true)'
}
# The widths of the books, as shares of the screen.
widths() { board rail $at | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
whole() { test "$(shown)" != null; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
drop() { carry "$1"; kad aimPlacement "$2" "$3" >/dev/null; sleep .1; kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; sleep 1.4; }
spot() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
send() { probe sendCaptionToOutput "$1" "$2" >/dev/null; sleep 1.6; }
there() { at=Virtual-0; views; at=Virtual-1; }
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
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
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
for output in Virtual-0 Virtual-1; do check "$output takes a Board" is "$(board setBoard "$output" true)" on; done
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
for title in A B C; do open "$title"; done
a=$(idOf A) b=$(idOf B) c=$(idOf C); app=$(app "$a" .appId)
for title in A B C; do [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || send "$title" Virtual-1; done
# This size opens one to a view, so the pair is made by hand.
use "$a"; drop "$b" $((mx + mw - 4)) "$cy"
check "a pair, and one alone" is "$(views)" "A,B|C"
use "$a"; read -r x y < <(spot "$a" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2
probe contactMotion $((x + mw / 8)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
sized=$(widths)
check "the pair is uneven" jq -en --argjson w "$sized" '$w[0] > 55 and $w[0] + $w[1] > 98'

# C has one behind it.
open D; d=$(idOf D); send D Virtual-1
use "$d"; use "$c"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
check "a Stack alone in the second view" is "$(views) $(of "$c" .stack)" "A,B|C 2"
# 1. Unplugged, its views are dealt out in order after what the other shows.
open T; send T Virtual-0
echo "before: here $(views) $(widths), there $(there)"
check "one on the other display" is "$(views) / $(there)" "A,B|C / T"
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
echo "unplugged: $(there)"
check "unplugged: a pair stays a pair, in order" is "$(there)" "T|A,B|C"
check "unplugged: the Stack is whole" is "$(of "$c" .stack) $(of "$d" .behind)" "2 true"
# 2. Plugged in again, the views nobody touched come back as they were.
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3.5
echo "back: here $(views) $(widths), there $(there)"
check "plugged in: every view as it was" is "$(views) $(widths)" "A,B|C $sized"
check "plugged in: the Stack is whole" is "$(of "$c" .stack) $(of "$d" .behind)" "2 true"
check "plugged in: the other keeps its own" is "$(there)" "T"
# 3. What joined its Stack meanwhile stays where it was unplugged to.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
t=$(idOf T); use "$c"; use "$t"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
echo "joined: $(there), a Stack of $(of "$t" .stack)"
check "one of the other display's fronts the Stack" is "$(of "$t" .stack)" 3
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3.5
echo "back again: here $(views), there $(there)"
check "plugged in: the Stack went home without it" is "$(views) $(of "$c" .stack) / $(there)" "A,B|C 2 / T"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board unplug: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the views of a display unplugged come back with it'
