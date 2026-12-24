#!/usr/bin/env bash
# CARD-LIFECYCLE.md §5 and §6 on the display that can own cards, sized Single:
# a Stack is one half of a side by side. It is made by the key and in Spread,
# from either side; steps in its half, gives the half to its next card as the
# front one closes, and comes back whole from Spread. A Stack or a card let go
# over one half of a pair in Spread joins that half, and the other stays.
# Every check is reported, so a failure does not hide the ones after it.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
source "$(dirname "${BASH_SOURCE[0]}")/spread-carry.bash"
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: solo stack halves: $name" >&2; failures=$((failures + 1)); report "$name"; fi
}
context() { kad workspaceContext | jq -e "$@"; }
idOf() { probe windowIdByCaption "$1"; }
report() {
    echo "state $1 $(kad workspaceContext | jq -c '{p: .cardStage.presentation, sel: .cardStage.selectedCardId,
        apps: [.applications[] | {title, windowId, hasCard, paneStack, stackSize, entry}]}')"
}
presents() { context --arg p "$1" '.cardStage.presentation == $p'; }
layout_shown() { context '.cardStage.presentation == "bento" and ([.displayContext.displays[] | select(.name == "Virtual-0" and .bentoActive)] | length == 1)'; }
is_pane() { context --arg id "$1" 'first(.applications[] | select(.windowId == $id)) | (.hasCard | not) and (.minimized | not)'; }
panes() { context --argjson n "$1" '[.applications[] | select((.hasCard | not) and (.minimized | not))] | length == $n'; }
behind_is() { context --arg id "$1" --argjson ids "$2" 'first(.applications[] | select(.windowId == $id)) | .paneStack == $ids'; }
stack_of() { context --arg id "$1" --argjson n "$2" 'first(.applications[] | select(.windowId == $id)) | .stackSize == $n'; }
rect() { probe windowGeometry "$1" | jq -c '{x: (.x | floor), y: (.y | floor), width: (.width | floor), height: (.height | floor)}'; }
same_rect() { [[ $(rect "$1") == "$2" ]]; }
selected() { [[ $(kad workspaceContext | jq -r '.cardStage.selectedCardId') == "$1" ]]; }
spread_open() { kad showCardLine; sleep 1; }
select_card() {
    local key
    for key in 105 106; do
        for _ in 1 2 3 4 5; do selected "$1" && return 0; probe key "$key" 0; sleep .4; done
    done
    selected "$1"
}
open_selected() { probe key 28 0; sleep 1.2; }
place_of() { kad workspaceContext | jq -r --arg id "$1" 'first(.applications[] | select(.windowId == $id)) | .spreadRect
    | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor) \(.width | floor)"'; }
middle=640
# The outer third of a card that lies nearer the display's middle: x and width.
near_third() { echo $(($1 > middle ? $1 - $2 / 3 : $1 + $2 / 3)); }
# The entry across the display's middle that is not the one held.
centred() { kad workspaceContext | jq -r --arg h "$1" --argjson m "$middle" \
    'first(.applications[] | select(.windowId != $h and .spreadRect and .spreadRect.x <= $m and .spreadRect.x + .spreadRect.width >= $m)) | .windowId'; }
# Whether the entry of $1 and $2 has the display's middle well inside it: near
# its edge a card is let go between entries.
across() { context --arg a "$1" --arg b "$2" --argjson m "$middle" '[.applications[] | select((.windowId == $a or .windowId == $b) and .spreadRect) | .spreadRect]
    | (map(.x) | min) as $l | (map(.x + .width) | max) as $r | ($r - $l) / 4 as $in | $l + $in <= $m and $m <= $r - $in' >/dev/null; }
# Leaned a little at a time to one side, then the other, the row under finger
# $1 brings $3 or $4 to the middle, $2 held.
bring() {
    local lean side
    for side in -200 200; do for lean in {1..20}; do
        probe motion "$1" "$((middle + side))" "$((cy + 20))"; sleep .12
        probe motion "$1" "$middle" "$((cy + 20))"; sleep .35
        across "$3" "$4" && return
    done; done
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
kwriteconfig6 --file kaduncerc --group Spread --key PairsAsOne true
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
declare -A w
w[Base]=$(kad workspaceContext | jq -r '.applications[0].windowId')
for name in Alpha Beta Gamma; do client titledCompanion "$name" 500 400; sleep 1; w[$name]=$(idOf "$name"); done
middle=$(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | .x + .width / 2 | floor')
half() { [[ $(rect "$1" | jq '.width') -lt $((middle * 3 / 2)) ]]; }

# Gamma goes in front of Beta: a Stack of two, Active, with Alpha beside it.
probe keyHeld 31 1 125 42; sleep 1.2
check "a Stack stands Active" stack_of "${w[Gamma]}" 2
# 1. The key pairs the Stack with the nearest card, whole.
probe key 48 125; sleep 1.2
check "key: the layout shows" layout_shown
check "key: two halves" panes 2
check "key: the Stack fills its half, its other card behind" behind_is "${w[Gamma]}" "[\"${w[Beta]}\"]"
other=$(kad workspaceContext | jq -r --arg g "${w[Gamma]}" 'first(.applications[] | select((.hasCard | not) and .windowId != $g)) | .windowId')
place=$(rect "${w[Gamma]}"); beside=$(rect "$other")

# 2. The Stack steps in its half, there and back.
probe activateWindowId "${w[Gamma]}" >/dev/null; sleep .4
probe key 15 125; sleep 1
check "step: the next card shows" behind_is "${w[Beta]}" "[\"${w[Gamma]}\"]"
check "step: in the same place" same_rect "${w[Beta]}" "$place"
check "step: the other half did not move" same_rect "$other" "$beside"
probe key 15 125; sleep 1
check "step: round to the first" behind_is "${w[Gamma]}" "[\"${w[Beta]}\"]"

# 3. Through Spread and back, both halves return as they were.
spread_open
check "spread: open" presents cardLine
check "spread: the half's Stack is whole" stack_of "${w[Gamma]}" 2
check "spread: its front card keeps the half's size" same_rect "${w[Gamma]}" "$place"
check "spread: and the one behind it" same_rect "${w[Beta]}" "$place"
check "spread: the pair is one entry" context --arg a "${w[Gamma]}" --arg b "$other" --arg c "${w[Beta]}" \
    '[.applications[] | select(.windowId == $a or .windowId == $b or .windowId == $c) | .entry] | unique | length == 1'
# The other card shows an edge at the front one's right, inside the half, and
# clear of the other half.
steps_back() { context --arg f "$1" --arg b "$2" --arg o "$other" '[.applications[] | {key: .windowId, value: .spreadRect}] | from_entries
    | .[$f] as $f | .[$b] as $b | .[$o] as $o
    | $b.x > $f.x and $b.x + $b.width > $f.x + $f.width and $b.y > $f.y and $b.height < $f.height
    and ($b.x + $b.width <= $o.x or $o.x + $o.width <= $f.x)'; }
check "spread: the Stack steps back inside its half" steps_back "${w[Gamma]}" "${w[Beta]}"
# A tap on that edge brings its card forward, and Spread stays open.
edge() { kad workspaceContext | jq -r --arg id "$1" 'first(.applications[] | select(.windowId == $id)) | .spreadRect
    | "\(.x + .width - 4 | floor) \(.y + .height / 2 | floor)"'; }
tap_edge() { local ex ey; read -r ex ey < <(edge "$1"); probe down 84 "$ex" "$ey"; sleep .08; probe up 84; sleep .8; }
tap_edge "${w[Beta]}"
check "edge: Spread stays open" presents cardLine
check "edge: its card came forward" selected "${w[Beta]}"
check "edge: at the half's size too" same_rect "${w[Beta]}" "$place"
check "edge: the first stands behind it" steps_back "${w[Beta]}" "${w[Gamma]}"
tap_edge "${w[Gamma]}"
check "edge: and back" steps_back "${w[Gamma]}" "${w[Beta]}"
select_card "${w[Gamma]}"; open_selected
check "spread: the layout is back" layout_shown
check "spread: with its Stack" behind_is "${w[Gamma]}" "[\"${w[Beta]}\"]"
check "spread: in the same place" same_rect "${w[Gamma]}" "$place"

# 4. The front card closes: the next one keeps the half.
probe activateWindowId "${w[Gamma]}" >/dev/null; sleep .4
client closeCompanion "Gamma"; sleep 1.4
check "close: the layout stays" layout_shown
check "close: the next card is the half" is_pane "${w[Beta]}"
check "close: in the same place" same_rect "${w[Beta]}" "$place"
check "close: the other half did not move" same_rect "$other" "$beside"

# 5. In Spread, a lone card let go over one half of the pair joins that half.
client titledCompanion "Delta" 500 400; sleep 1.2; w[Delta]=$(idOf Delta)
spread_open
check "join: the pair is one entry" context --arg a "${w[Beta]}" --arg b "$other" \
    '[.applications[] | select(.windowId == $a or .windowId == $b) | .entry] | unique | length == 1'
select_card "${w[Delta]}"; sleep .4
read -r cx cy cw < <(place_of "${w[Delta]}")
probe down 81 "$cx" "$cy"; sleep .45
# The row closes up behind it, and the pair comes across the middle.
bring 81 "${w[Delta]}" "${w[Beta]}" "$other"
sleep 1
probe up 81; sleep 1.2
check "join: the card is in that half's Stack" stack_of "${w[Delta]}" 2
check "join: the pair is still one entry" context --arg a "${w[Delta]}" --arg b "${w[Beta]}" --arg c "$other" \
    '[.applications[] | select(.windowId == $a or .windowId == $b or .windowId == $c) | .entry] | unique | length == 1'
# Whichever half the middle fell on is the one it joined.
joined=$(kad workspaceContext | jq -r --arg d "${w[Delta]}" 'first(.applications[] | select(.windowId == $d)) as $s
    | first(.applications[] | select(.stackId == $s.stackId and .windowId != $d)) | .windowId')
if [[ $joined == "$other" ]]; then other=${w[Beta]}; swap=$beside; beside=$place; place=$swap; fi
check "join: the other half is alone" stack_of "$other" 1
select_card "${w[Delta]}"; sleep .3
open_selected
check "join: the pair is shown again" layout_shown
check "join: the card in front, the half's behind it" behind_is "${w[Delta]}" "[\"$joined\"]"
check "join: the other half is as it was" same_rect "$other" "$beside"

spread_open
check "join: in Spread the card is the half's size" same_rect "${w[Delta]}" "$(rect "$joined")"
check "join: which did not change" same_rect "$joined" "$place"
open_selected
check "join: and shown once more" layout_shown
probe activateWindowId "${w[Delta]}" >/dev/null; sleep .4

# 6. The key pulls the front card out: the next one keeps the half.
place=$(rect "${w[Delta]}")
probe keyHeld 22 1 125 42; sleep 1.4
check "pull out: the next card keeps the half" same_rect "$joined" "$place"
check "pull out: the pair stays whole" same_rect "$other" "$beside"
check "pull out: the card stands alone" stack_of "${w[Delta]}" 1

# 7. The key ends the layout. In Spread a gathered Stack is let go beside a
# lone card, and the two are a side by side.
probe key 48 125; sleep 1.2
check "ended: every window is a card" panes 0
kad showActive; sleep .5
spread_open
select_card "${w[Beta]}"; sleep .3
open_selected
probe keyHeld 31 1 125 42; sleep 1.2
face=$(kad workspaceContext | jq -r '.cardStage.selectedCardId')
check "gather: a Stack again" stack_of "$face" 2
mate=$(kad workspaceContext | jq -r --arg f "$face" 'first(.applications[] | select(.windowId == $f)) as $s
    | first(.applications[] | select(.stackId == $s.stackId and .windowId != $f)) | .windowId')
spread_open
read -r cx cy cw < <(place_of "$face")
probe down 82 "$cx" "$cy"
# Held still, the card gathers its Stack.
sleep 1.8
for step in 1 2 3 4 5 6 7 8 9 10; do probe motion 82 "$((cx - cw * step / 25))" "$((cy + 20))"; sleep .04; done
sleep 1.5
under=$(centred "$face")
# From the row's middle, where it stands, over the card's outer third.
probe motion 82 "$middle" "$((cy + 20))"; sleep .6
read -r ux uy uw < <(place_of "$under")
probe motion 82 "$(near_third "$ux" "$uw")" "$((cy + 20))"; sleep .7
read -r ux2 _ _ < <(place_of "$under"); sleep .5; read -r ux3 _ _ < <(place_of "$under")
check "glass: the row holds still under it" test -n "$ux2" -a "$ux2" = "$ux3"
probe up 82; sleep 1.5
check "gather: a side by side" layout_shown
check "gather: two halves" panes 2
check "gather: the Stack is one half" behind_is "$face" "[\"$mate\"]"
check "gather: it took a half" half "$face"

# 8. A lone card beside a Stack: the Stack is the other half.
probe key 48 125; sleep 1.2
spread_open
select_card "$under"; sleep .4
read -r cx cy cw < <(place_of "$under")
probe down 83 "$cx" "$cy"; sleep .45
# Leaned to its side, the row slides until the Stack's near side is under the
# finger and holds still there, the pair offered.
probe motion 83 "$((middle - 200))" "$((cy + 20))"
last=
for step in {1..30}; do
    sleep .4; now=$(place_of "$face")
    [[ -n $now && $now == "$last" ]] && break
    last=$now
done
echo "held over: $now"
probe up 83; sleep 1.5
check "beside a Stack: a side by side" layout_shown
check "beside a Stack: the Stack is the other half" context --arg u "$under" '[.applications[] | select(.windowId != $u and (.paneStack | length) == 1)] | length == 1'
check "beside a Stack: the card is alone in its half" is_pane "$under"

# 9. Both halves Stacks: beside a Stack of its own an app opens, is gathered
# with the card before it, and the key pairs the two Stacks. Both stay whole as
# the pair is opened, and in Spread after it.
probe key 48 125; sleep 1.2
spread_open
select_card "$under"; open_selected
client titledCompanion "Echo" 500 400; sleep 1.2; w[Echo]=$(idOf Echo)
probe keyHeld 31 1 125 42; sleep 1.2
check "both: a second Stack" stack_of "${w[Echo]}" 2
# The first Stack stands at the row's end, so its neighbour is the second.
spread_open
select_card "$face" || select_card "$mate"; open_selected
probe key 48 125; sleep 1.4
spread_open
both() { context --arg e "${w[Echo]}" --arg u "$under" --arg f "$face" --arg m "$mate" '[.applications[] | {key: .windowId, value: .}] | from_entries
    | [.[$e], .[$u], .[$f], .[$m]] as $c | ([$c[].entry] | unique | length) == 1 and ([$c[].stackSize] | unique) == [2]
    and $c[0].stackId == $c[1].stackId and $c[2].stackId == $c[3].stackId and $c[0].stackId != $c[2].stackId'; }
check "both: each half is a Stack, in one entry" both
select_card "${w[Echo]}"; open_selected
check "both: the pair is shown" layout_shown
check "both: each half has its card behind it" context '[.applications[] | select((.paneStack | length) == 1)] | length == 2'
check "both: the cards behind are no pair" context '[.applications[] | select(.hasCard) | .entry] | length > 1 and (unique | length) == length'
spread_open
check "both: and whole again in Spread" both
select_card "${w[Echo]}"; open_selected
check "both: shown once more" layout_shown

# 10. Beside the layout a panel keeps the press that lands on it, by hand and by
# pointer; clear of the panel the margin pages.
client dockSurface 40; sleep 1.2
read -r right bottom < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x + .width - 3) \(.y + .height - 12)"')
for x in 3 "$right"; do
    probe pointer "$x" "$bottom"; sleep .1; probe button true; sleep .08; probe button false; sleep 1
    check "panel: a click on it beside the layout is its own ($x)" layout_shown
    probe down 85 "$x" "$bottom"; sleep .08; probe up 85; sleep 1
    check "panel: and a tap ($x)" layout_shown
done
probe down 86 "$right" "$cy"; sleep .08; probe up 86; sleep 1.2
if layout_shown >/dev/null; then probe down 87 3 "$cy"; sleep .08; probe up 87; sleep 1.2; fi
check "panel: clear of it, a tap in the margin pages" presents active

# 11. One half closed in Spread, card by card: its other card keeps the half,
# and once both are gone the Stack left is a card's size, every card of it.
whole() { local card; for card; do ! half "$card" || return 1; done; }
titled() { kad workspaceContext | jq -r --arg id "$1" 'first(.applications[] | select(.windowId == $id)) | .title'; }
spread_open
check "parted: a half each before" half "$mate"
client closeCompanion Echo; sleep 1.2
check "parted: the card behind has the half" half "$under"
check "parted: the Stack beside it is still a half" half "$mate"
client closeCompanion "$(titled "$under")"; sleep 1.4
check "parted: a Stack alone" stack_of "$face" 2
check "parted: every card of it is a card's size" whole "$face" "$mate"

# 12. Everything goes back.
test "$(probe releaseRuntime)" = true || true
sleep .8
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
if ((failures)); then echo "FAIL: solo stack halves: $failures checks" >&2; exit 1; fi
echo 'PASS: a Stack is one half of a side by side on a Single display, made, stepped, closed, joined and pulled out'
