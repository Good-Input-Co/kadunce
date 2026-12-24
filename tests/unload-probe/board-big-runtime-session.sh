#!/usr/bin/env bash
# An app too big for a display is offered no place there when it is carried
# over. Left there by a display unplugged, it stands at its own size from the
# top left.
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
        echo "FAIL: board big: $name: $*" >&2; failures=$((failures + 1))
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
open T; send T Virtual-0
open A
client titledCompanion Big 1500 900; sleep 1.2
a=$(idOf A) t=$(idOf T) big=$(idOf Big); app=$(app "$a" .appId)
for title in A Big; do [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || send "$title" Virtual-1; done
size() { probe windowGeometry "$1" | jq -r '"\(.width | round)x\(.height | round)"'; }
# How far its corner is from its display's, across and down.
corner() { probe windowGeometry "$1" | jq -r --argjson x "$2" --argjson y "$3" '"\(.x - $x | round) \(.y - $y | round)"'; }
title_carry() {
    local x y
    read -r x y <<<"$(probe titleBarOf "$1" | jq -r '[.x, .y] | map(floor) | @tsv')"
    probe pointer "$x" "$y" >/dev/null; sleep .1
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .1
    probe contactMotion $(((x + $2) / 2)) $(((y + $3) / 2)) >/dev/null; sleep .1
    probe contactMotion "$2" "$3" >/dev/null; sleep .3
    kad nativeCarryState | jq -c '{carrying, destination}' 
    probe contactButton false >/dev/null; sleep 1.6
}
read -r ox oy ow oh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
echo "start: here $(views), there $(there); big $(size "$big") at $(corner "$big" "$mx" "$my")"
check "one that fits and one too big" is "$(views) / $(there)" "A|Big / T"
# 1. Carried to the other display, no place is named and it goes back.
use "$big"
for spot in "$((ox + ow / 2)) $((oy + oh / 2))" "$((ox + ow - 6)) $((oy + oh / 2))"; do
    read -r x y <<<"$spot"
    title_carry "$big" "$x" "$y"
    check "too big, let go at $x,$y: back where it was" is "$(views) / $(there)" "A|Big / T"
done
use "$a"; title_carry "$a" $((ox + ow - 6)) $((oy + oh / 2))
echo "A over: here $(views), there $(there)"
check "one that fits pairs at the side edge there" is "$(views) / $(there)" "Big / T,A"
use "$a"; title_carry "$a" $((mx + 6)) $((my + mh / 2))
check "and home again, at that side" is "$(views) / $(there)" "A|Big / T"
use "$t"; use "$a"; title_carry "$a" $((ox + ow / 4 * 3)) $((oy + oh / 2))
echo "A beside T: here $(views), there $(there)"
check "let go on the side of one there, beside it" is "$(views) / $(there)" "Big / T,A"
use "$a"; title_carry "$a" $((mx + 6)) $((my + mh / 2))
# 2. Its display unplugged, it is there at its own size, from the corner.
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2.5
use "$big"
echo "unplugged: $(there); big $(size "$big") at $(corner "$big" "$ox" "$oy"), T $(corner "$t" "$ox" "$oy") state $(of "$big" '{tier, drawn, frame}')"
check "unplugged: at its own size" jq -en --argjson g "$(probe windowGeometry "$big")" '$g.width >= 1500 and $g.height >= 900'
check "unplugged: from the top left" jq -en --argjson g "$(probe windowGeometry "$big")" --argjson x "$ox" --argjson y "$oy" \
    '$g.x - $x >= 0 and $g.x - $x <= 20 and $g.y - $y >= 0 and $g.y - $y <= 60'
check "unplugged: live, not a picture" is "$(of "$big" .tier)" '"live"'
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 3.5
echo "back: here $(views), there $(there)"
check "plugged in: home again" is "$(app "$big" .output)" Virtual-1
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board big: $failures checks failed" >&2; exit 1; fi
echo 'PASS: an app too big for a display is offered no place there'
