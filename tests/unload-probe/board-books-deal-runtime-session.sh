#!/usr/bin/env bash
# Whole views switched on over a Board of uneven columns and a Stack: two that
# shared a screen share a view, the Stack among them.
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
        echo "FAIL: board books deal: $name: $*" >&2; failures=$((failures + 1))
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

for title in K W G O N; do open "$title"; done
k=$(idOf K) g=$(idOf G) o=$(idOf O); app=$(app "$k" .appId)
# O and another application's window share one place, a Stack, O behind.
client terminalTextCompanion org.kde.konsole; sleep 1.2; d=$(idOf 'Keyboard terminal probe')
use "$o"; use "$d"; probe keyHeld 31 1 125 42 >/dev/null; sleep 1.2
check "a Stack of two" is "$(of "$d" .stack)" 2
use "$k"; read -r x y < <(at "$k" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3
probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x - mw / 10)) "$y" >/dev/null; sleep .2
probe contactMotion $((x - mw / 7)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
echo "without: $(views) $(widths)"
before=$(order)
wholeViews true
echo "with: $(views) $(widths) stack $(of "$d" .stack)"
check "one row, as they stood" is "$(views)" "K,W,G,Keyboard terminal probe,N"
check "the Stack is whole" is "$(of "$d" .stack)" 2
check "in the order they stood" is "$(order)" "$before"
wholeViews false
echo "off: $(views) $(widths) stack $(of "$d" .stack)"
check "off: the Stack is whole" is "$(of "$d" .stack)" 2
check "off: in the order they stood" is "$(order)" "$before"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board books deal: $failures checks failed" >&2; exit 1; fi
echo 'PASS: pairs and a Stack stay together as whole views switch on'
