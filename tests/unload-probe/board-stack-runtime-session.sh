#!/usr/bin/env bash
# A Stack in one place of a Board (CARD-LIFECYCLE.md § 6, In a pane): made by
# the key and by a window rested on another, stepped, called, closed, pulled
# out, and carried whole to the other display and back.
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
        echo "FAIL: board stack: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(board boardState | jq -c '[.[] | {window, id: .id[0:4], tier, behind, stack, drawn, active}]')"
        echo "apps $(kad workspaceContext | jq -c '[.applications[] | {title, id: .windowId[0:4], output, hasCard, pane, focused, minimized, stackSize, paneStack}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
# Its place, the size of its Stack, and how many places the Board shows.
place() { of "$1" '.drawn | map(floor)'; }
stack() { of "$1" .stack; }
waits() { of "$1" .behind; }
places() { board boardState | jq '[.[] | select(.output == "Virtual-1" and (.behind | not))] | length'; }
use() { probe activateWindowId "$1" >/dev/null; sleep .7; }
stack_key() { probe keyHeld 31 1 125 42 >/dev/null; sleep .9; }
title_of() { probe titleBarOf "$1" | jq -r '"\(.x | floor) \(.y | floor)"'; }
centre_of() { of "$1" '.drawn' | jq -r '"\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"'; }
# Carried by its title bar onto the middle of another, and let go after $3 s.
carry_onto() {
    local x y ox oy
    read -r x y < <(title_of "$1"); read -r ox oy < <(centre_of "$2")
    probe pointer "$x" "$y" >/dev/null; sleep .2
    probe contactButton true >/dev/null; sleep .15
    probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
    probe contactMotion $(((x + ox) / 2)) $(((y + oy) / 2)) >/dev/null; sleep .1
    probe contactMotion "$ox" "$oy" >/dev/null; sleep .05
    probe contactMotion $((ox + 2)) "$oy" >/dev/null; sleep "$3"
    probe contactButton false >/dev/null; sleep 1
}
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
client titledCompanion 'Tab A' 500 400; sleep .5
board setBoard Virtual-1 true >/dev/null
probe pointer $((mx + mw / 2)) $((my + mh / 2))
for title in 'Mon A' 'Mon B' 'Mon C'; do
    client titledCompanion "$title" 500 400; sleep .5
    [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || probe sendCaptionToOutput "$title" Virtual-1
    sleep .7
done
ta=$(idOf 'Tab A') ma=$(idOf 'Mon A') mb=$(idOf 'Mon B') mc=$(idOf 'Mon C')
for id in "$ma" "$mb" "$mc"; do probe serverDecorate "$id" >/dev/null; done
sleep .8
check "three places" is "$(places)" 3

# 1. The key stacks the window in use onto the one used before it.
use "$ma"; use "$mb"
there=$(place "$ma")
stack_key
check "key: one Stack of two" is "$(stack "$mb") $(waits "$mb") $(waits "$ma")" "2 false true"
check "key: its other place closed" is "$(places)" 2
check "key: the Context names what waits behind it" is "$(app "$mb" '.paneStack | tojson')" "[\"$ma\"]"
check "key: still in use" is "$(app "$mb" .focused)" true

# 2. It steps in its place, round and back, and nothing else moves.
there=$(place "$mb"); beside=$(place "$mc")
probe key 15 125 >/dev/null; sleep .9
check "step: the next shows, in the same place" is "$(waits "$ma") $(waits "$mb") $(place "$ma")" "false true $there"
check "step: it has the keys" is "$(app "$ma" .focused)" true
check "step: the other place did not move" is "$(place "$mc")" "$beside"
frame=$(of "$ma" '.frame | map(floor)')
check "step: its window stands there" is "$frame" "$there"
probe key 15 125 >/dev/null; sleep .9
check "step: round to the first" is "$(waits "$mb") $(place "$mb")" "false $there"

# 3. One that waits, called from a list, comes forward.
use "$mc"; use "$ma"
check "called: it comes forward in place" is "$(waits "$ma") $(waits "$mb") $(place "$ma")" "false true $there"

# 4. A third joins by the key, and each press after takes the front one deeper.
use "$mc"; stack_key
check "three: one place" is "$(places) $(stack "$mc")" "1 3"
order=$(app "$mc" '.paneStack | tojson')
stack_key
check "three: the front one went one deeper" is "$(waits "$mc")" true
use "$mc"
check "three: and comes back when called" is "$(waits "$mc") $(stack "$mc")" "false 3"

# 5. Pulled out, it has a place of its own and the next keeps the Stack's.
probe keyHeld 22 1 125 42 >/dev/null; sleep 1
check "pull out: alone" is "$(stack "$mc") $(waits "$mc")" "1 false"
check "pull out: two places" is "$(places)" 2
check "pull out: and in use" is "$(app "$mc" .focused)" true

# 6. By hand: let go soon over the middle they trade places, rested they stack.
front=$ma; [[ $(waits "$ma") == true ]] && front=$mb
was=$(place "$front")
use "$mc"; carry_onto "$mc" "$front" .1
check "carry: let go soon, they trade places" is "$(places) $(place "$mc") $(stack "$front")" "2 $was 2"
use "$mc"; carry_onto "$mc" "$front" 1.6
check "carry: rested, it is in front of the Stack" is "$(places) $(stack "$mc") $(waits "$mc")" "1 3 false"

# 7. The front one closes: the next has the place, and the keys.
there=$(place "$mc")
client closeCompanion 'Mon C'; sleep 1.2
next=$ma; [[ $(waits "$ma") == true ]] && next=$mb
check "close: the next has the place" is "$(places) $(place "$next") $(stack "$next")" "1 $there 2"
check "close: and the keys" is "$(app "$next" .focused)" true

# 8. In Spread a Stack is one card, chosen as one.
client titledCompanion 'Mon D' 500 400; sleep 1; md=$(idOf 'Mon D')
probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
probe key 31 125 >/dev/null; sleep .9
check "spread: the Stack is one card" is "$(places) $(waits "$next")" "2 false"
# The card behind it shows its title bar over it, inside the Stack's own
# place, and a click there brings it forward, Spread staying open.
other=$ma; [[ $next == "$ma" ]] && other=$mb
check "spread: the card behind shows its title bar" is "$(of "$other" '"\(.behind) \(.peeks) \(.bar.rung)"')" '"true true 1"'
check "spread: over the front one, a little narrower" is "$(board boardState | jq --arg a "$next" --arg b "$other" \
    '(first(.[] | select(.id == $a)).drawn) as $f | (first(.[] | select(.id == $b))) as $e
     | ($f[1] - $e.drawn[1] - $e.bar.height | fabs) < 1 and $e.drawn[2] < $f[2]')" true
check "spread: inside the Stack's place" is "$(board boardState | jq --arg a "$next" --arg b "$other" --arg c "$md" \
    '(first(.[] | select(.id == $a)).drawn) as $f | (first(.[] | select(.id == $b)).drawn) as $e | (first(.[] | select(.id == $c)).drawn) as $d
     | ($e[1] - $d[1] | fabs) < 2 and ($f[2] - $d[2] | fabs) < 2 and ($f[1] + $f[3] - $d[1] - $d[3] | fabs) < 2')" true
there=$(of "$md" '.drawn | map(round)')
read -r x y < <(of "$other" . | jq -r '"\(.drawn[0] + .drawn[2] / 2 | round) \(.drawn[1] + .bar.height / 2 | round)"')
probe pointer "$x" "$y" >/dev/null; sleep .1
probe button true >/dev/null; sleep .06; probe button false >/dev/null; sleep 1
check "spread: its title bar clicked, that card is in front" is "$(waits "$other") $(waits "$next") $(of "$other" .spread)" "false true true"
check "spread: and nothing moved" is "$(of "$md" '.drawn | map(round)')" "$there"
probe key 1 0 >/dev/null; sleep .9
next=$other

# 9. Minimized, its front comes back in front of it.
use "$next"
probe minimizeWindow "$next" true >/dev/null; sleep .9
check "minimized: the next has the place" is "$(places)" 2
probe minimizeWindow "$next" false >/dev/null; sleep 1.2
check "called back: in front of its Stack" is "$(places) $(stack "$next") $(waits "$next")" "2 2 false"

# 10. Sent to the other display it goes whole, a Stack there, and back again.
name=$(app "$next" .title); mate=$ma; [[ $next == "$ma" ]] && mate=$mb
probe sendCaptionToOutput "$name" Virtual-0 >/dev/null; sleep 2.2
check "sent: neither is on the Board" is "$(board boardState | jq --arg a "$next" --arg b "$mate" '[.[] | select(.id == $a or .id == $b)] | length')" 0
check "sent: both are there" is "$(app "$next" .output) $(app "$mate" .output)" "Virtual-0 Virtual-0"
# That display shows its windows side by side, so the Stack is one half there.
check "sent: the Stack is one half" is "$(app "$next" '"\(.pane) \(.paneStack | length)"')" "true 1"
probe sendCaptionToOutput "$name" Virtual-1 >/dev/null; sleep 2.5
check "back: one place, the Stack whole" is "$(places) $(stack "$next") $(waits "$mate")" "2 2 true"

# 11. As a Stack of cards there, it comes whole too.
probe sendCaptionToOutput "$name" Virtual-0 >/dev/null; sleep 2.2
use "$next"
probe key 48 125 >/dev/null; sleep 1.4
check "cards: the Stack is one Stack of cards" is "$(app "$next" '"\(.pane) \(.stackSize)"')" "false 2"
probe sendCaptionToOutput "$name" Virtual-1 >/dev/null; sleep 2.5
check "cards: the Stack comes to the Board whole" is "$(places) $(stack "$next") $(waits "$mate")" "2 2 true"

# 12. Switched off, its Stacks are Stacks of cards.
board setBoard Virtual-1 false >/dev/null; sleep 2
check "off: a Stack of cards" is "$(app "$next" '"\(.stackSize) \(.output)"')" "2 Virtual-1"
board setBoard Virtual-1 true >/dev/null; sleep 2
check "on: a Stack on the Board" is "$(places) $(stack "$next")" "2 2"

# 13. Sent to the workspace beside by the keys, it goes whole, in its order.
vdm() { qdbus6 org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager."$@"; }
vdm createDesktop 1 Two >/dev/null; sleep .4
use "$next"; before=$(places)
probe keyWithAll 106 >/dev/null; sleep 1.5
check "workspace: the Stack leaves whole" is "$(places)" "$((before - 1))"
qdbus6 org.kde.KWin /KWin org.kde.KWin.setCurrentDesktop 2 >/dev/null; sleep 2
check "workspace: there, one Stack, the same card in front" is "$(stack "$next") $(waits "$next") $(waits "$mate")" "2 false true"
if ((failures)); then echo "FAIL: board stack: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Stack has one place on a Board, stepped, called, joined, pulled out and carried whole between displays'
