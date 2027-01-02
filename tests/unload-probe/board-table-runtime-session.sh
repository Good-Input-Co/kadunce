#!/usr/bin/env bash
# TABLE.md: on a Board a card or a Stack carried to another workspace in Table
# goes alone: the window that shared its view stays. A Stack is the same Stack
# there, and again when it comes back. Table pulled down over
# a Board's Spread leaves it in view.
#
# Needs the tablet fixture, whose touchscreen gives Kadunce the direct edges.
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
        echo "FAIL: board table: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail Virtual-0 | jq -c '{offset, view, width, columns}')"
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
views() {
    board boardState | jq -r --argjson rail "$(board rail Virtual-0)" --argjson x "$mx" \
        --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" '
        [.[] | select(.output == "Virtual-0" and (.behind | not) and $names[.id])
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
whole() { test "$(shown)" != null; }
open() { client titledCompanion "$1" 240 160; sleep 1.2; }
carry() { board carryApplication "$app" "$1" >/dev/null; }
aim() { kad aimPlacement "$1" "$2"; }
drop() { carry "$1"; aim "$2" "$3" >/dev/null; sleep .1; kad placeApplication "$app" "$1" "$2" "$3" "drop-$RANDOM"; sleep 1.2; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager "$@"; }
current() { vdm org.kde.KWin.VirtualDesktopManager.current; }
point() { kad tableState | jq -r "$1 | floor"; }
desktop_of() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .desktops | join(",")'; }
slide() { probe motion 90 "$1" "$2" >/dev/null; sleep .12; }
row() { point '.layout.tabs[0][1]'; }
pull() {
    local y
    probe down 90 "$1" 4 >/dev/null
    for y in 14 28 44 56; do probe motion 90 "$1" "$y" >/dev/null; sleep .02; done
}
# A view's windows, each Stack as its front, then those behind it: "D+C".
stacks() {
    board boardState | jq -r --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
        --argjson behind "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: (.paneStack // [])}] | from_entries')" \
        '[.[] | select((.behind | not) and $names[.id]) | [$names[.id]] + [$behind[.id][]? | $names[.]] | join("+")] | sort | join(" ")'
}
# Takes the card of that title out of the workspace shown, the second given, to
# the third.
take() {
    local at tray lift x from=${2:-0} to=${3:-1}
    # Away from the line between two that share the view, which a finger takes.
    pull $((mx + mw / 4))
    slide "$(point ".layout.tabs[$from][0]")" "$(row)"
    tray=$(kad tableState | jq -r '.layout.trayTop + 30 | floor') lift=$(kad tableState | jq -r '.layout.lift + 30 | floor')
    at=$(kad tableState | jq --arg t "$1" --argjson w "$from" '.workspaces[$w].titles | index($t)')
    x=$(point ".layout.cards[$from][$at][0]")
    # A short stop on it, as a hand makes: longer, and a Stack's cards hang,
    # and the pull takes one of those.
    slide "$(point ".layout.tabs[$from][0]")" "$tray"
    slide "$x" "$tray"; sleep .2
    slide "$x" "$lift"
    slide "$(point ".layout.tabs[$to][0]")" 140
    slide "$(point ".layout.tabs[$to][0]")" "$(row)"
    probe up 90 >/dev/null; sleep 1
    probe key 1 0 >/dev/null; sleep .6
}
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
probe minimizeWindow "$(probe windowFacts | jq -r 'first(.[] | select(.class == "unload-client")) | .id')" true >/dev/null; sleep .6
board setBoard Virtual-0 true >/dev/null
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
one=$(current)
vdm createDesktop 1 Two >/dev/null; sleep .4
two=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one" | head -1)
open A; a=$(idOf A); app=$(app "$a" .appId)
open B; b=$(idOf B)
use "$a"
open C; c=$(idOf C)
drop "$b" $((mx + mw - 4)) "$cy"
check "a pair, and one alone" is "$(views)" "A|C,B"
goTo() { vdm org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep 2; }
# D goes on C, so a Stack and B share a view.
open D; d=$(idOf D)
use "$c"; use "$d"
probe keyHeld 31 1 125 42 >/dev/null; sleep 1.4
check "a Stack beside one of its view" is "$(stacks)" "A B D+C"
check "in one view" test "$(views | tr '|' '\n' | grep -c B)" = 1
take D
check "carried to the second workspace, the Stack goes, and only it" is "$(desktop_of D) $(desktop_of C) $(desktop_of B) $(desktop_of A)" "$two $two $one $one"
check "what it left stays" is "$(stacks)" "A B"
goTo "$two"
check "there it is the same Stack" is "$(stacks)" "D+C"
take D 1 0
check "carried back, both are back" is "$(desktop_of D) $(desktop_of C) $(desktop_of B) $(desktop_of A)" "$one $one $one $one"
goTo "$one"
check "and it is the same Stack still" is "$(stacks)" "A B D+C"
check "none has two owners" test -z "$(kad ownershipViolations)"
take B
check "one card goes alone" is "$(desktop_of B) $(desktop_of D) $(desktop_of C) $(desktop_of A)" "$two $one $one $one"
check "and the Stack stays one" is "$(stacks)" "A D+C"
check "none has two owners" test -z "$(kad ownershipViolations)"
# Pulled down over Spread, its tabs leave Spread in view.
kad showCardLine >/dev/null; sleep 1
probe down 90 $((mx + mw / 2)) $((my + 4)) >/dev/null
for pulled in 14 28 44 56; do probe motion 90 $((mx + mw / 2)) $((my + pulled)) >/dev/null; sleep .03; done; sleep .4
check "over Spread, Table opens on its tabs" is "$(kad tableState | jq -r '"\(.open) \(.level)"')" "true tabs"
check "and Spread stays in view" is "$(kad tableState | jq -r .preview)" ""
probe up 90 >/dev/null; sleep .4
if ((failures)); then echo "FAIL: board table: $failures checks failed" >&2; exit 1; fi
echo 'PASS: what is carried in Table goes alone, and a Stack stays one'
