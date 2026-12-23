#!/usr/bin/env bash
# Single or side by side is only how a window opens on a display: in a view of
# its own, or beside what is in view. What is already in place stays.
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
        echo "FAIL: board single: $name: $*" >&2; failures=$((failures + 1))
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
sizing() { kad setDisplaySizing "$1" "$2" >/dev/null; sleep 1; }
for at in Virtual-1 Virtual-0; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg at "$at" '.displayContext.displays[] | select(.name == $at) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    probe pointer $((mx + mw / 2)) $((my + mh / 2)); n=${at#Virtual-}
    sizing "$at" ""
    for title in A B; do open "$title$n"; [[ $(app "$(idOf "$title$n")" .output) == "$at" ]] || send "$title$n" "$at"; done
    check "$at, by its size: each opens in a view of its own" is "$(views)" "A$n|B$n"
    sizing "$at" connected
    check "$at, side by side chosen: nothing moves" is "$(views)" "A$n|B$n"
    use "$(idOf "B$n")"; open "C$n"
    echo "$at: $(views) $(widths)"
    check "$at, side by side: the next opens beside" is "$(views) $(widths)" "A$n|B$n,C$n [100,50,50]"
    sizing "$at" solo
    check "$at, single chosen: the pair stays, on its Board" is "$(views) $(board board "$at")" "A$n|B$n,C$n true"
    use "$(idOf "A$n")"; open "D$n"
    check "$at, single: the next has a view of its own, right after" is "$(views)" "A$n|D$n|B$n,C$n"
    # Asked for beside the card in front: in Spread, the middle one.
    use "$(idOf "A$n")"; probe key 31 125 >/dev/null; sleep 1.2
    check "$at, single: it can be asked for beside" is "$(kad openBeside "$(app "$(idOf "A$n")" .appId)")" true
    open "E$n"
    check "$at, and is" is "$(views)" "A$n,E$n|D$n|B$n,C$n"
    use "$(idOf "D$n")"; open "F$n"
    check "$at, once: the next is alone again" is "$(views)" "A$n,E$n|D$n|F$n|B$n,C$n"
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board single: $failures checks failed" >&2; exit 1; fi
echo 'PASS: single or side by side is only how a window opens'
