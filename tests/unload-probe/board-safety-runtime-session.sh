#!/usr/bin/env bash
# No window on a Board is lost: the last one sent to the other display is that
# display's; one of a fixed size has a place, at its own size; one that fills
# the screen stands over the Board and goes back to its place; a title bar let
# go where it was carried from changes nothing; the rail slides the Board; and
# a Board's display unplugged gives every window to the one left.
#
# Needs the tablet fixture. Every check is reported.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board safety: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
state() { board boardState | jq -c '[.[] | select(.output == "Virtual-1")]'; }
of() { state | jq -c --arg id "$1" ".[] | select(.id == \$id) | $2"; }
facts() { probe windowFacts | jq -c --arg c "$1" "first(.[] | select(.caption == \$c)) | $2"; }
places() { state | jq -c 'map({id, drawn: (.drawn | map(round))}) | sort_by(.id)'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
echo "board: $(board setBoard Virtual-1 true)"
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill -CONT "$client_pid" 2>/dev/null; kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy"
client titledCompanion 'Only' 500 400; sleep 1
only=$(idOf 'Only')
check "one window on the Board" is "$(state | jq length)" 1
probe sendCaptionToOutput 'Only' Virtual-0 >/dev/null; sleep 1.2
check "sent away, the last window is held there" is "$(app "$only" .output) $(app "$only" '(.hasCard or .pane)')" "Virtual-0 true"
check "and nothing of it is left on the Board" is "$(state)" "[]"

probe pointer "$cx" "$cy"
client titledCompanion 'Wide A' 500 400; sleep .8
client fixedCompanion 'Fixed' 2c7a50 460 320; sleep 1
fixed=$(idOf 'Fixed') a=$(idOf 'Wide A')
echo "fixed $(state)"
check "a window of a fixed size has a place on the Board" is "$(of "$fixed" .tier)" '"live"'
check "at its own size, drawn as it is" is "$(of "$fixed" '(.frame == .drawn and .frame[2] < 480)')" true
probe key 31 125 >/dev/null; sleep .8
check "and in Spread, in its own shape" is "$(of "$fixed" '((.drawn[2] / .drawn[3]) / (.frame[2] / .frame[3]) - 1 | fabs < 0.03)')" true
probe key 1 0 >/dev/null; sleep .8

client titledCompanion 'Wide B' 500 400; sleep 2.6 # past where an application puts back its own saved state
b=$(idOf 'Wide B')
was=$(places)
probe maximizeCaption 'Wide B' >/dev/null; sleep .8
echo "filled $(of "$b" .) $(facts 'Wide B' .)"
check "maximized, it fills the screen" is "$(facts 'Wide B' ".width > $mw * 0.9")" true
probe activateWindowId "$fixed" >/dev/null; sleep 1
echo "after $(of "$b" .)"
check "another window used, it is back in its place" is "$(places)" "$was"
probe activateWindowId "$b" >/dev/null; sleep .8

# Its title bar, carried along the top and let go over its own place.
probe serverDecorate "$b" >/dev/null; sleep .6
was=$(places)
read -r x y < <(probe titleBarOf "$b" | jq -r '"\(.x | floor) \(.y | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
probe contactMotion $((x + 30)) $((y + 3)) >/dev/null; sleep .15
probe contactMotion $((x + 60)) $((y + 2)) >/dev/null; sleep .3
probe contactButton false >/dev/null; sleep 1
echo "let go $x $y $(places)"
check "a title bar let go near where it was carried from moves nothing" is "$(places)" "$was"

# The rail a dock draws, and slides the Board by.
# Every window drawn live takes its clicks where it is drawn.
adrift() { state | jq -c '[.[] | select(.tier == "live" and ([.drawn[:2], .frame[:2]] | transpose | any((.[0] - .[1] | fabs) > 1.5)))]'; }
for title in 'Wide C' 'Steps' 'Wide D' 'Wide E'; do
    if [[ $title == Steps ]]; then client steppedCompanion "$title" 5a3c7a 37; else client titledCompanion "$title" 500 400; fi
    sleep 1.2
    check "$title arrived, every window in view stands where it is drawn" is "$(adrift)" "[]"
done
# One keeping a size of its own, whose client draws nothing more, moves too.
probe activateWindowId "$(idOf Steps)" >/dev/null; sleep .8
kill -STOP "$client_pid"
board step back >/dev/null; sleep 1.2
check "a window that draws nothing new still stands where it is drawn" is "$(adrift)" "[]"
echo "arrived still $(state)"
kill -CONT "$client_pid"; sleep .5
rail=$(board rail Virtual-1); echo "rail $rail"
check "the rail has a piece for each column" test "$(jq '.columns | length' <<<"$rail")" -ge 4
check "and names each one's application" is "$(jq '(.names | length) == (.columns | length) and all(.names[]; . == "unload-client")' <<<"$rail")" true
check "and says the Board runs past the screen" is "$(jq '.width > .view and .offset > 0' <<<"$rail")" true
board slideTo Virtual-1 200 false >/dev/null; sleep .1
check "a finger on the rail holds the Board where it is" is "$(board rail Virtual-1 | jq .offset)" 200
board slideTo Virtual-1 200 true >/dev/null; sleep .8
check "let go, it rests at a column" is "$(board rail Virtual-1 | jq '.offset as $at | any(.columns[]; .[0] == $at)')" true
check "with the window in use on screen" is "$(state | jq '[.[] | select(.active and .tier == "live")] | length')" 1
# A window in hand pages the Board at its edge and stays the one in use, and
# Escape takes the Board back to where it was taken up.
e=$(idOf 'Wide E')
probe activateWindowId "$e" >/dev/null; sleep .8
probe serverDecorate "$e" >/dev/null; sleep .6
was=$(board rail Virtual-1 | jq .offset); paged=$(board rail Virtual-1 | jq .paged)
read -r x y < <(probe titleBarOf "$e" | jq -r '"\(.x | floor) \(.y | floor)"')
probe pointer "$x" "$y" >/dev/null; sleep .2
probe contactButton true >/dev/null; sleep .15
probe contactMotion $((x - 40)) $((y + 40)) >/dev/null; sleep .15
probe contactMotion $((mx + 200)) "$cy" >/dev/null; sleep .15
probe contactMotion $((mx + 8)) "$cy" >/dev/null; sleep 1.1
check "carried to the edge, a window pages the Board" test "$(board rail Virtual-1 | jq .offset)" -lt "$was"
check "and stays the one in use, on top" is "$(of "$e" .active) $(probe windowFacts | jq -r '[.[] | select(.class == "unload-client")] | last.caption')" "true Wide E"
probe contactMotion $((mx + 300)) "$cy" >/dev/null; sleep .2
probe key 1 0 >/dev/null; sleep .1
probe contactButton false >/dev/null; sleep 1
check "Escape takes the Board back to where it was taken up" is "$(board rail Virtual-1 | jq .offset)" "$was"
check "with the window whole and in use" is "$(of "$e" '[.active, .tier, .drawn == .frame]')" '[true,"live",true]'

check "none of that is a person paging" is "$(board rail Virtual-1 | jq .paged)" "$paged"
last=$(($(board rail Virtual-1 | jq '.columns | length') - 1))
board goTo Virtual-1 "$last" >/dev/null; sleep .8
check "a piece chosen brings its window into use, whole" is "$(state | jq --argjson x $((mx + mw / 2)) '[.[] | select(.active and .tier == "live" and .drawn[0] + .drawn[2] / 2 > $x)] | length')" 1
board page Virtual-1 -1 >/dev/null; sleep .8
check "a page left goes one along" is "$(board rail Virtual-1 | jq '.offset as $at | any(.columns[:-1][]; .[0] == $at)')" true
check "and is counted as a person's" is "$(board rail Virtual-1 | jq .paged)" $((paged + 1))
board goTo Virtual-1 0 >/dev/null; sleep .8
check "and the first goes back to the start" is "$(board rail Virtual-1 | jq .offset)" 0
board page Virtual-1 -1 >/dev/null; sleep .8
check "a page past the end counts for nothing" is "$(board rail Virtual-1 | jq .paged)" $((paged + 1))
probe activateWindowId "$(idOf 'Wide B')" >/dev/null; sleep .8
probe maximizeCaption 'Wide B' >/dev/null; sleep .8
check "no rail while one window fills the screen" is "$(board rail Virtual-1)" ""
# Something elsewhere is used and a Board window closes: it stays on top.
probe activateWindowId "$b" >/dev/null; sleep .8
probe maximizeCaption 'Wide B' >/dev/null; sleep .8
echo "arrived filled $(facts 'Wide B' .width) $(board rail Virtual-1)"
probe activateWindowId "$only" >/dev/null; sleep .6
client closeCompanion 'Wide D' >/dev/null; sleep 1.2
check "one that fills the screen stays over the Board while another display is used" is "$(facts 'Wide B' ".width > $mw * 0.9") $(probe windowFacts | jq -r '[.[] | select(.class == "unload-client" and .output == "Virtual-1")] | last.caption')" "true Wide B"
probe activateWindowId "$a" >/dev/null; sleep .8
check "and it is back with the Board" test -n "$(board rail Virtual-1)"
check "the other display's rail is its row of cards, not a Board" is "$(board rail Virtual-0 | jq .steps)" true

# An app that opens at the size it remembers is asked again until it fills its
# place. One that never does stands inside it, where it is drawn.
probe pointer "$cx" "$cy" >/dev/null
client rememberingCompanion 'Recalls' 700 900 2 >/dev/null; sleep 2.2
recalls=$(idOf 'Recalls')
check "an app that opens at a size of its own then fills its place" is "$(of "$recalls" '[.tier, .drawn == .frame]') $(facts 'Recalls' '.width > 1000')" '["live",true] true'
check "and stands there" is "$(adrift)" "[]"
client closeCompanion 'Recalls' >/dev/null; sleep .8
client rememberingCompanion 'Refuses' 700 900 99 >/dev/null; sleep 2.6
refuses=$(idOf 'Refuses')
check "one that keeps its size keeps it" is "$(facts 'Refuses' '.width >= 700 and .width <= 708')" true # its title bar may have sides
check "inside its place" is "$(jq -n --argjson f "$(facts 'Refuses' '[.x, .y, .width, .height]')" --argjson d "$(of "$refuses" .drawn)" \
    '$f[0] >= $d[0] - 2 and $f[1] >= $d[1] - 2 and $f[0] + $f[2] <= $d[0] + $d[2] + 2 and $f[1] + $f[3] <= $d[1] + $d[3] + 2')" true
client closeCompanion 'Refuses' >/dev/null; sleep .8

probe key 31 125 >/dev/null; sleep .6
kscreen-doctor output.Virtual-1.disable >/dev/null 2>&1; sleep 2
echo "unplugged $(probe windowFacts | jq -c 'map(select(.class == "unload-client") | {caption, output, x, y, width, height, onDisplay})') $(board boardState)"
check "unplugged, every window is on the display left" is "$(probe windowFacts | jq '[.[] | select(.class == "unload-client")] | all(.output == "Virtual-0" and .onDisplay)')" true
check "and none is a Board's" is "$(board boardState)" "[]"
kill -STOP "$client_pid"
kscreen-doctor output.Virtual-1.enable >/dev/null 2>&1; sleep 2
check "plugged in again, its Board is on" is "$(board board Virtual-1)" true
echo "arrived again $(state) $(probe windowFacts | jq -c 'map(select(.class == "unload-client") | {caption, output, x, y, width, height})')"
check "and every window in view there stands where it is drawn, drawn anew or not" is "$(adrift)" "[]"
check "none is left over the other display" is "$(state | jq 'map(select(.screenOutput != "Virtual-1" and .tier == "live" or (.tier == "parked" and .frame[0] < 8000))) | length')" 0
kill -CONT "$client_pid"; sleep 1
# Switched on under a name the display no longer has, it still switches off.
identity=$(kreadconfig6 --file kaduncerc --group BoardDisplays --key Virtual-1)
kwriteconfig6 --file kaduncerc --group Board --key Old-1 true
kwriteconfig6 --file kaduncerc --group BoardDisplays --key Old-1 "$identity"
board setBoard Virtual-1 false >/dev/null; sleep .4
check "switched off, it is off whatever name it was switched on by" is "${identity:+known} $(board board Virtual-1)" "known false"
if ((failures)); then echo "FAIL: board safety: $failures checks failed" >&2; exit 1; fi
echo 'PASS: no window on a Board is lost: sent away last, fixed in size, filling the screen, or unplugged'
