#!/usr/bin/env bash
# A display switched to its Board holds every window there (BOARD.md): the
# cards and the layout it showed come onto the Board, the window in use stays
# in use, and the other display keeps its own cards. A window sent from the
# other display takes a place on the Board, one sent or carried there leaves
# its place and becomes that display's card, and switched off, the Board's
# windows are the display's cards again.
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
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board gather: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
apps() { kad workspaceContext | jq -c '[.applications[] | {title, output, hasCard, pane, stage, focused, minimized}]'; }
# On the Board, and on nothing else.
placed() { board boardState | jq -r --arg id "$1" 'any(.[]; .id == $id)'; }
# A card or a pane of the display it stands on.
held_there() { app "$1" "(.hasCard or .pane)"; }
pulled() { board boardState | jq '[.[] | select(.output == "Virtual-1")] | length > 0 and all(.[]; .spread)'; }
count() { board boardState | jq '[.[] | select(.output == "Virtual-1")] | length'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
read -r tx ty tw th < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-0") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
probe pointer $((tx + tw / 2)) $((ty + th / 2))
client titledCompanion 'Tab A' 500 400; sleep .5
client titledCompanion 'Tab B' 500 400; sleep .5
probe pointer $((mx + mw / 2)) $((my + mh / 2))
for title in 'Mon A' 'Mon B' 'Mon C' 'Mon D'; do client titledCompanion "$title" 500 400; sleep .6; done
for title in 'Mon A' 'Mon B' 'Mon C' 'Mon D'; do
    [[ $(app "$(idOf "$title")" .output) == Virtual-1 ]] || probe sendCaptionToOutput "$title" Virtual-1
done
sleep 1
ma=$(idOf 'Mon A') mb=$(idOf 'Mon B') mc=$(idOf 'Mon C') md=$(idOf 'Mon D') ta=$(idOf 'Tab A') tb=$(idOf 'Tab B')
probe minimizeWindow "$md" true >/dev/null
probe activateWindowId "$mb" >/dev/null
sleep .8
echo "before $(apps)"
echo "board: $(board setBoard Virtual-1 true)"
sleep 1.5
echo "on $(apps)"
echo "boardState $(board boardState)"
for id in "$ma" "$mb" "$mc"; do
    check "$(app "$id" .title) is on the Board" is "$(placed "$id")" true
    check "$(app "$id" .title) is no card" is "$(app "$id" .hasCard)" false
done
check "the window in use stays in use" is "$(app "$mb" .focused)" true
check "and on screen" is "$(board boardState | jq -r --arg id "$mb" '.[] | select(.id == $id) | .tier')" live
check "a minimized window waits" is "$(placed "$md")" false
check "the other display keeps its cards" is "$(app "$ta" .output) $(app "$tb" .output) $(placed "$ta") $(placed "$tb")" "Virtual-0 Virtual-0 false false"
probe minimizeWindow "$md" false >/dev/null; sleep .8
check "and comes onto the Board when it is called back" is "$(placed "$md")" true

# Off screen too, a window has its place's shape, so Spread shows it as it is.
sleep 1
probe key 31 125 >/dev/null; sleep .8
echo "shapes $(board boardState | jq -c '[.[] | select(.output == "Virtual-1") | {window, tier, frame, drawn}]')"
check "some of them are off screen" is "$(board boardState | jq '[.[] | select(.output == "Virtual-1" and .frame[0] > 6000)] | length > 0')" true
check "every window has its place's shape" is "$(board boardState | jq '[.[] | select(.output == "Virtual-1") | (.frame[2] / .frame[3]) / (.drawn[2] / .drawn[3])] | all(.[]; . > 0.97 and . < 1.03)')" true
probe key 1 0 >/dev/null; sleep .8

probe sendCaptionToOutput 'Tab A' Virtual-1 >/dev/null; sleep 1.5
check "a card sent from the other display takes a place" is "$(placed "$ta") $(app "$ta" .hasCard)" "true false"
held=$(count)
probe activateWindowId "$ma" >/dev/null; sleep .8
probe sendCaptionToOutput 'Mon A' Virtual-0 >/dev/null; sleep 1.5
echo "sent $(apps)"
check "a window sent to the other display leaves the Board" is "$(placed "$ma") $(count)" "false $((held - 1))"
check "and is held there" is "$(app "$ma" .output) $(held_there "$ma")" "Virtual-0 true"

# The keys carry a window past the Board's end onto the display beyond it.
probe activateWindowId "$mc" >/dev/null; sleep .6
for i in 1 2 3 4 5 6; do
    [[ $(app "$mc" .output) == Virtual-0 ]] && break
    probe keyHeld 105 1 125 42 >/dev/null; sleep .9
done
check "Meta+Shift+Left walks it to the end and on to the next display" is "$(app "$mc" .output) $(placed "$mc")" "Virtual-0 false"
check "where it is held" is "$(held_there "$mc")" true

# Carried by hand onto the other display, out of Spread.
probe activateWindowId "$mb" >/dev/null; sleep .8
probe pointer $((mx + mw / 2)) $((my + mh / 2))
probe key 31 125 >/dev/null; sleep .6
read -r x y < <(board boardState | jq -r --arg id "$mb" '.[] | select(.id == $id) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"')
probe pointer "$x" "$y"; probe button true; sleep .1
probe pointer $((x - 40)) "$y"; sleep .1
probe pointer $((tx + tw / 2)) $((ty + th / 2)); sleep .3
probe button false; sleep 1.5
echo "carried $(placed "$mb") $(held_there "$mb") $(app "$mb" .output) $(board boardState | jq -c --arg id "$mb" 'map(select(.id == $id))')"
check "a card carried out of Spread onto the other display goes there" is "$(app "$mb" .output) $(placed "$mb") $(held_there "$mb")" "Virtual-0 false true"
check "and Spread closes behind it" is "$(pulled)" false

# Carried by hand from the other display, it goes where the place map says.
probe activateWindowId "$md" >/dev/null; sleep .8
probe serverDecorate "$tb" >/dev/null; probe activateWindowId "$tb" >/dev/null; sleep 1
read -r x y < <(probe titleBarOf "$tb" | jq -r '"\(.x | floor) \(.y | floor)"')
onto=$(board boardState | jq -r '[.[] | select(.output == "Virtual-1" and .tier == "live")] | sort_by(.drawn[0]) | first | .id')
read -r ox oy < <(board boardState | jq -r --arg id "$onto" '.[] | select(.id == $id) | .drawn | "\(.[0] + 90 | floor) \(.[1] + .[3] / 2 | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
probe contactMotion $((x + 40)) $((y + 20)) >/dev/null; sleep .15
probe contactMotion $(((x + ox) / 2)) $(((y + oy) / 2)) >/dev/null; sleep .15
probe contactMotion "$ox" "$oy" >/dev/null; sleep .4
probe contactMotion $((ox + 2)) "$oy" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1.8
echo "dbg landed $x $y $ox $oy $onto $tb $(apps) $(board boardState)"

check "a window carried onto the Board has a place there" is "$(placed "$tb") $(app "$tb" .hasCard)" "true false"
check "at the side of the window it was let go on" is "$(board boardState | jq --arg a "$tb" --arg b "$onto" '(map({key: .id, value: .drawn}) | from_entries) as $at | $at[$b][0] - $at[$a][0] - $at[$a][2] | fabs < 20')" true

# One that was off screen when Spread opened goes across the same way.
for title in 'Mon E' 'Mon F'; do client titledCompanion "$title" 500 400; sleep .8; done
away=$(board boardState | jq -r '[.[] | select(.output == "Virtual-1" and .tier == "parked")] | first | .id // empty')
check "a window is off screen" test -n "$away"
probe pointer $((mx + mw / 2)) $((my + mh / 2))
probe key 31 125 >/dev/null; sleep .8
# Slid until its card is on the display.
for i in 1 2 3 4 5 6 7 8; do
    read -r x y < <(board boardState | jq -r --arg id "$away" '.[] | select(.id == $id) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] / 2 | floor)"')
    ((x > mx + 40 && x < mx + mw - 40)) && break
    probe wheel $((x < mx + 40 ? -1 : 1)) >/dev/null; sleep .3
done
probe pointer "$x" "$y"; probe button true; sleep .1
probe pointer $((x - 40)) "$y"; sleep .1
probe pointer $((tx + tw / 2)) $((ty + th / 2)); sleep .3
probe button false; sleep 1.5
echo "away $away $x $y $(app "$away" .output) $(apps) $(board boardState)"
check "a window that was off screen, carried out of Spread, goes there" is "$(app "$away" .output) $(placed "$away") $(held_there "$away")" "Virtual-0 false true"
check "and Spread closes behind that one too" is "$(pulled)" false

echo "board: $(board setBoard Virtual-1 false)"; sleep 1.5
echo "off $(apps) $(board boardState)"
check "switched off, nothing is on a Board" is "$(count)" 0
check "and its windows are its cards again" is "$(kad workspaceContext | jq '[.applications[] | select(.output == "Virtual-1" and (.minimized | not) and (.hasCard | not) and (.pane | not))] | length')" 0
if ((failures)); then echo "FAIL: board gather: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a display switched to its Board holds every window there, sends and takes windows, and gives them back as cards'
