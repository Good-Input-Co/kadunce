#!/usr/bin/env bash
# A card sent to a workspace not shown stands there at its place, as the
# windows left behind do here, and keeps the size it had before Kadunce: KWin
# lets no unseen window draw, so a size given back to one is forgotten unless
# Kadunce waits for its application's answer. One of a pair, a Stack and one
# alone, by the keys, by KWin's own menu and by hand in Table; then Kadunce
# switched off gives every window its own size, on the workspace shown and off.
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
        echo "FAIL: unseen size: $name: $*" >&2; failures=$((failures + 1))
        echo "views $(views) rail $(board rail Virtual-0 | jq -c '{offset, view, width, columns}')"
        echo "asked $(probe windowFacts | jq -c '[.[] | select(.class == "unload-client") | [.caption, .width, .height, .asked]]')"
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
# The widths of the books, as shares of the screen.
widths() { board rail Virtual-0 | jq -c '.view as $v | [.columns[] | .[1] / $v * 100 | round]'; }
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
# Takes the card of that title out of the workspace shown, to the second tab.
# The finger goes on it and past it at once: rested on, a Stack's cards hang
# below it, and a pull from there takes one of those, not the Stack.
take() {
    local at tray lift from
    pull $((mx + mw / 4))
    slide "$(point '.layout.tabs[0][0]')" "$(row)"
    tray=$(kad tableState | jq -r '.layout.trayTop + 30 | floor') lift=$(kad tableState | jq -r '.layout.lift + 30 | floor')
    at=$(kad tableState | jq --arg t "$1" '.workspaces[0].titles | index($t)')
    from=$(point ".layout.cards[0][$at][0]")
    probe motion 90 "$from" "$tray" >/dev/null
    slide "$from" "$lift"
    slide "$(point '.layout.tabs[1][0]')" 140
    slide "$(point '.layout.tabs[1][0]')" "$(row)"
    probe up 90 >/dev/null; sleep 1
    probe key 1 0 >/dev/null; sleep .6
    # Table lands on the workspace the card went to.
    go "$one"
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

# Every card shown stands where it is drawn, at the size it was asked.
settled() {
    board boardState | jq -e '[.[] | select(.output == "Virtual-0" and (.behind | not) and .tier == "live")]
        | length > 0 and all(.[]; [.drawn, .frame] | transpose | all(.[]; (.[0] - .[1]) | fabs < 2))'
}
go() { vdm org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep 1.5; }
# The windows' own frames, for the log.
facts() { echo "$1: $(probe windowFacts | jq -c '[.[] | select(.class == "unload-client" and (.minimized | not)) | [.caption, .x, .y, .width, .height, .asked[2], .asked[3], .onCurrentDesktop]]')"; }
stack_key() { probe keyHeld 31 1 125 42 >/dev/null; sleep .9; }
send_keys() { use "$(idOf "$1")"; probe keyWithAll 106 >/dev/null; sleep 1.2; }
send_menu() { probe sendToDesktop "$1" "$two" >/dev/null; sleep 1.2; }
sent=()
goes() { # how title left-behind-views
    sent+=("$2")
    "$1" "$2"; facts "$1 $2"
    check "$1 $2: it goes" is "$(desktop_of "$2")" "$two"
    check "$1 $2: what stays" is "$(views)" "$3"
    [[ -z $3 ]] || check "$1 $2: what stays is in its place" settled
}
pair() { open "$1"; app=$(app "$(idOf "$1")" .appId); open "$2"; drop "$(idOf "$1")" $((mx + 4)) "$cy"; }

stacked() { pair "$1" "$2"; stack_key; }
open Keeper
pair A B; check "a pair" is "$(views)" "Keeper|A,B"
goes send_keys A "Keeper|B"
check "the one left of a pair fills its view" is "$(widths)" "[100,100]"
goes send_menu B "Keeper"
pair C D
goes take D "Keeper"
check "carried in Table, its pair goes with it" is "$(desktop_of C)" "$two"
stacked E F; check "a Stack" is "$(views) $(of "$(idOf E)" .stack)" "Keeper|E 2"
goes send_keys E "Keeper"
check "sent by the keys, its Stack goes with it" is "$(desktop_of F)" "$two"
stacked G H
goes send_menu G "Keeper|H"
goes send_menu H "Keeper"
stacked M N
goes take M "Keeper"
check "carried in Table, its Stack goes with it" is "$(desktop_of N)" "$two"
goes send_keys Keeper ""

go "$two"; facts there
echo "there: $(views)"
check "there, each stands in its place" settled
check "there, none is left at a size not asked of it" \
    jq -e 'all(.[]; .width == .asked[2] and .height == .asked[3])' <<<"$(probe windowFacts | jq '[.[] | select(.class == "unload-client" and (.minimized | not) and .onCurrentDesktop)]')"
check "there, a Stack is a Stack" is "$(of "$(idOf E)" .stack) $(of "$(idOf M)" .stack)" "2 2"
check "there, a pair is a pair" grep -q "C,D" <<<"$(views)"
check "none has two owners" test -z "$(kad ownershipViolations)"

# Switched off, every window has its own size back, seen or not. Those that
# would hide one another stand in steps, none smaller than 320 by 240. A step
# can be part of a point, which leaves a size a hair off a whole one.
own() {
    probe windowFacts | jq -e '[.[] | select(.class == "unload-client" and (.minimized | not))]
        | length == 11 and all(.[]; .width > 239.9 and .width < 320.1 and .height > 159.9 and .height < 240.1)'
}
go "$one"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce; sleep 2.5
facts off
check "switched off, each has its own size while its workspace is not shown" own
go "$two"; facts "off, shown"
check "and once it is" own
if ((failures)); then echo "FAIL: unseen size: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card sent to a workspace not shown takes its size there and keeps its own'
