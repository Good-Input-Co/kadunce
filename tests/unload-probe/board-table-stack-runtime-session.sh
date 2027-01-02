#!/usr/bin/env bash
# TABLE.md, INPUT.md § Table: a Stack on a Board is one card in Table. A card
# held on another stacks in front of it, a card of a Stack goes alone onto
# another or comes out by the keys, here and on a workspace not shown, and a
# Stack carried to another workspace goes whole and is a Stack there. One held
# on a card of another display goes there.
#
# Needs the tablet fixture, whose touchscreen gives Kadunce the direct edges.
# Every check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager "$@"; }
Escape=1 Table=17 S=31 Shift=42 Left=105 Right=106 Down=108 Meta=125
failures=0
# The Stacks on the Boards of the workspace shown, "A+B C": the card in
# front, then those behind it in order.
stacks() {
    board boardState | jq -r --argjson names "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: .title}] | from_entries')" \
        --argjson behind "$(kad workspaceContext | jq -c '[.applications[] | {key: .windowId, value: (.paneStack // [])}] | from_entries')" \
        '[.[] | select((.behind | not) and $names[.id]) | [$names[.id]] + [$behind[.id][]? | $names[.]] | join("+")] | sort | join(" ")'
}
# The cards Table lists on a workspace, "A+1 C": a Stack with how many behind.
listed() { kad tableState | jq -r --argjson w "$1" '.workspaces[$w] | [.titles, .stacked] | transpose | map(select(.[0] != "") | .[0] + (if .[1] > 0 then "+\(.[1])" else "" end)) | sort | join(" ")'; }
is() { test "$1" = "$2"; }
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board table stack: $name: $*" >&2; failures=$((failures + 1))
        echo "stacks $(stacks) table $(kad tableState | jq -c '{open, level, carrying, hovered, card, member, workspaces: [.workspaces[] | {titles, stacked}]}')"
    fi
}
idOf() { probe windowIdByCaption "$1"; }
desktop_of() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .desktops | join(",")'; }
show() { vdm org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "$1" >/dev/null; sleep 2; }
press() { probe key "$1" "${2:-0}" >/dev/null; sleep .3; }
point() { kad tableState | jq -r "$1 | floor"; }
at() { kad tableState | jq --arg t "$2" --argjson w "$1" '.workspaces[$w].titles | index($t)'; }
slide() { probe motion 90 "$1" "$2" >/dev/null; sleep .12; }
# Down from the edge to the cards of the workspace shown, and to one of them.
pullTo() {
    local y tab row
    probe down 90 640 4 >/dev/null
    for y in 14 28 44 56; do probe motion 90 640 "$y" >/dev/null; sleep .02; done
    tab=$(point '.layout.tabs[0][0]') row=$(point '.layout.tabs[0][1]')
    slide "$tab" "$row"
    tray=$(kad tableState | jq -r '.layout.trayTop + 30 | floor') lift=$(kad tableState | jq -r '.layout.lift + 30 | floor')
    from=$(point ".layout.cards[0][$(at 0 "$1")][0]")
    # On it and off at once: rested on, a Stack's cards hang, and the pull
    # takes one of those.
    probe motion 90 "$from" "$tray" >/dev/null
}
# That card held on another until it will stack.
onto() {
    local to
    pullTo "$1"
    slide "$from" "$lift"
    to=$(point ".layout.cards[0][$(at 0 "$2")][0]")
    slide "$to" "$lift"; slide "$to" "$tray"; sleep .9
    probe up 90 >/dev/null; sleep 1
    press $Escape; sleep .5
}
# The keys to one card of a Stack, on a workspace shown or not.
member() {
    local n
    press $Table $Meta; sleep .3
    for ((n = 0; n < $1; n++)); do press $Right; done
    press $Down
    for ((n = $(at "$1" "$2"); n > 0; n--)); do press $Right; done
    press $Down
    for ((n = $3; n > 0; n--)); do press $Right; done
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
probe pointer 640 400 >/dev/null
one=$(vdm org.kde.KWin.VirtualDesktopManager.current)
vdm createDesktop 1 Two >/dev/null; sleep .4
two=$(qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one" | head -1)
for name in A B C D; do client titledCompanion $name 240 160; sleep 1; done
probe activateWindowId "$(idOf B)" >/dev/null; sleep .8
probe activateWindowId "$(idOf A)" >/dev/null; sleep .8
probe keyHeld $S 1 $Meta $Shift >/dev/null; sleep 1.4
check "A stands in front of B" is "$(stacks)" "A+B C D"

press $Table $Meta; sleep .4
check "in Table the Stack is one card" is "$(listed 0)" "A+1 C D"
press $Escape; sleep .5
onto C A
check "a card held on a Stack goes in front of it" is "$(stacks)" "C+A+B D"
member 0 C 1
check "the keys go into it, to the card behind the front" is "$(kad tableState | jq -r '"\(.level) \(.member)"')" "members 1"
# Shift lifts it over the workspaces and back, and down aims at a card there.
probe keyState $Shift true >/dev/null; press $Right; press $Left; press $Down
aim=$(at 0 D); while ((aim-- > 0)); do press $Right; done
probe keyState $Shift false >/dev/null; sleep 1
press $Escape; sleep .5
check "a card of it goes alone onto another" is "$(stacks)" "A+D C+B"
member 0 C 1; probe keyHeld $S 1 $Meta $Shift >/dev/null; sleep .8
press $Escape; sleep .5
check "the keys take one out to a place of its own" is "$(stacks)" "A+D B C"

# From another display it comes to the one it is held on.
display() { kad workspaceContext | jq -r --arg t "$1" 'first(.applications[] | select(.title == $t)) | .output'; }
probe activateWindowId "$(idOf C)" >/dev/null; sleep .8
for n in {1..5}; do [[ $(display C) == Virtual-1 ]] && break; probe keyHeld $Right 1 $Meta $Shift >/dev/null; sleep 1; done
check "one goes to the other display" is "$(display C)" Virtual-1
probe pointer 640 400 >/dev/null; sleep .2
onto C B; sleep 1
check "held on a card of this one, it comes here and they stack" is "$(display C) $(stacks)" "Virtual-0 A+D C+B"

pullTo A
slide "$from" "$lift"
slide "$(point '.layout.tabs[1][0]')" 140
slide "$(point '.layout.tabs[1][0]')" "$(point '.layout.tabs[1][1]')"
probe up 90 >/dev/null; sleep 1
check "carried to another workspace, a Stack is one card there" is "$(listed 1)" "A+1"
press $Escape; sleep .5
check "both its windows are there" is "$(desktop_of A) $(desktop_of D)" "$two $two"
check "and none of it is left" is "$(stacks)" "C+B"
show "$two"
check "shown, it is a Stack there, the same card in front" is "$(stacks)" "A+D"
show "$one"
member 1 A 1; probe keyHeld $S 1 $Meta $Shift >/dev/null; sleep .8
check "one comes out on a workspace not shown" is "$(listed 1)" "A D"
press $Escape; sleep .5
check "and the one shown stays shown" is "$(vdm org.kde.KWin.VirtualDesktopManager.current)" "$one"
show "$two"
check "where they stand each on its own" is "$(stacks)" "A D"

# On a workspace not shown, the front card of a Stack goes alone onto another.
client titledCompanion E 240 160; sleep 1
probe activateWindowId "$(idOf D)" >/dev/null; sleep .8; probe activateWindowId "$(idOf A)" >/dev/null; sleep .8
probe keyHeld $S 1 $Meta $Shift >/dev/null; sleep 1.4
check "a Stack there again, and one beside it" is "$(stacks)" "A+D E"
show "$one"
member 1 A 0
probe keyState $Shift true >/dev/null; press $Left; press $Right; press $Down
aim=$(at 1 E); while ((aim-- > 0)); do press $Right; done
probe keyState $Shift false >/dev/null; sleep 1
check "its front card goes onto another there" is "$(listed 1)" "A+1 D"
press $Escape; sleep .5
check "and nothing of it is shown" is "$(vdm org.kde.KWin.VirtualDesktopManager.current) $(stacks)" "$one C+B"
show "$two"
check "where it stands in front of that one" is "$(stacks)" "A+E D"

# A card of a Stack on the other display comes alone.
show "$one"
probe activateWindowId "$(idOf C)" >/dev/null; sleep .8
for n in {1..5}; do [[ $(display C) == Virtual-1 ]] && break; probe keyHeld $Right 1 $Meta $Shift >/dev/null; sleep 1; done
probe pointer 640 400 >/dev/null; client titledCompanion F 240 160; sleep 1.2
echo "displays C $(display C) B $(display B) F $(display F): $(stacks)"
check "the Stack is on the other display" is "$(display F) $(display C) $(stacks)" "Virtual-0 Virtual-1 C+B F"
member 0 C 1
probe keyState $Shift true >/dev/null; press $Right; press $Left; press $Down
aim=$(at 0 F); while ((aim-- > 0)); do press $Right; done
probe keyState $Shift false >/dev/null; sleep 1.5
press $Escape; sleep .8
check "one of it comes alone onto a card of this one" is "$(display B) $(display C) $(stacks)" "Virtual-0 Virtual-1 B+F C"
check "none has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board table stack: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Stack on a Board is one card in Table'
