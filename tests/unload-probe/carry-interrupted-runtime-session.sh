#!/usr/bin/env bash
# What a card in the hand does when something else happens to it: its app
# closes it, asks to save first, or fills the screen by itself, or the display
# under it or the one it came from is unplugged. After each the hand is empty,
# every window can be reached, and the next card is carried as ever. By mouse
# and by finger, with the Board, and with single cards when
# KADUNCE_CARRY_KIND is cards (carry-interrupted-cards).
#
# With single cards one whose app asks something goes back where it was, and
# one that fills the screen over its own display stays that way.
#
# Needs the tablet fixture, for its two displays. Every check is reported, so
# a failure does not hide the ones after it.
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
        echo "FAIL: carry interrupted: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(kad workspaceContext | jq -c '[.applications[] | [.title, .output, .hasCard, .pane, .minimized]]') $(board boardState | jq -c '[.[] | {window, output, drawn, frame, hand}]') carry $(kad nativeCarryState | jq -c '{carrying, inputBusy, dropSettling, placementOutline}')"
        echo "facts $(probe windowFacts | jq -c '[.[] | select(.minimized | not) | [.caption, .output, .x, .y, .width, .height, .hidden]]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
fact() { probe windowFacts | jq -r --arg c "$1" "first(.[] | select(.caption == \$c)) | $2"; }
on() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" 'first(.applications[] | select(.windowId == $id)) | .output'; }
# Nothing in the hand, nothing kept from the person, nothing left on its way.
idle() { kad nativeCarryState | jq -e '(.carrying | not) and (.inputBusy | not) and (.dropSettling | not)' && [[ $(board boardState | jq '[.[] | select(.hand != null or .place != null)] | length') == 0 ]]; }
go() { if [[ $hand == pointer ]]; then probe contactMotion "$1" "$2"; else probe motion 61 "$1" "$2"; fi >/dev/null; }
centre() { kad workspaceContext | jq -r --arg to "$1" '.displayContext.displays[] | select(.name == $to) | .geometry | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"'; }
# Held by its title bar over the middle of a display.
hold() {
    local title=$1 to=$2 x y
    read -r ex ey < <(centre "$to")
    probe activateWindowId "$(idOf "$title")" >/dev/null; sleep .8
    read -r x y < <(probe titleBarOf "$(idOf "$title")" | jq -r '"\(.x | floor) \(.y | floor)"')
    if [[ $hand == pointer ]]; then probe pointer "$x" "$y"; sleep .2; probe contactButton true; else probe down 61 "$x" "$y"; fi >/dev/null
    sleep .2
    go $((x + 40)) $((y + 30)); sleep .2
    go $(((x + ex) / 2)) $(((y + ey) / 2)); sleep .1
    go "$ex" "$ey"; sleep .5
}
let_go() { go $((ex + 30)) $((ey + 10)); sleep .2; if [[ $hand == pointer ]]; then probe contactButton false; else probe up 61; fi >/dev/null; sleep "${1:-1.6}"; }
# The next card goes to the other display and back.
carries() {
    hold Other Virtual-0; let_go
    check "$say: the next card is carried" is "$(on Other)" Virtual-0
    hold Other Virtual-1; let_go
    check "$say: and back" is "$(on Other)" Virtual-1
    check "$say: the hand is empty" idle
}
opens() { client "$@"; sleep 1.2; local title=$2; [[ $(on "$title") == Virtual-1 ]] || { probe sendCaptionToOutput "$title" Virtual-1 >/dev/null; sleep 1.4; }; probe serverDecorate "$(idOf "$title")" >/dev/null; sleep .5; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
sort=${KADUNCE_CARRY_KIND:-board}
if [[ $sort == board ]]; then
    kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay --type bool true
    kwriteconfig6 --file kaduncerc --group Board --key WholeViews --type bool true
fi
probe pointer 1900 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
if [[ $sort == board ]]; then for display in Virtual-0 Virtual-1; do board setBoard "$display" true >/dev/null; done; sleep .4; fi
hand=pointer
opens titledCompanion Other 400 480
for hand in ${KADUNCE_CARRY_HANDS:-pointer finger}; do
    say="$sort, $hand, closed"
    opens titledCompanion Goes 400 480
    hold Goes Virtual-0
    client closeTitled Goes; sleep .8
    check "$say: nothing is in the hand" test "$(kad nativeCarryState | jq .carrying)" = false
    let_go
    check "$say: it is gone" test -z "$(idOf Goes)"
    carries

    say="$sort, $hand, asks first"
    asks="Asks $hand"
    opens askingCompanion "$asks" 2e8b57
    hold "$asks" Virtual-0
    client closeTitled "$asks"; sleep .8
    let_go
    lands=Virtual-0; [[ $sort == cards ]] && lands=Virtual-1
    check "$say: it is on a display" is "$(on "$asks")" $lands
    ask='Unsaved probe'
    echo "asked by '$ask' $(fact "$ask" '[.output, .x, .y, .width, .height, .hidden, .active] | tostring')"
    check "$say: its question shows there" is "$(fact "$ask" '"\(.output) \(.hidden) \(.minimized)"')" "$lands false false"
    check "$say: over it" is "$(probe windowFacts | jq -r --arg a "$ask" --arg w "$asks" '(first(.[] | select(.caption == $a))) as $q | (first(.[] | select(.caption == $w))) as $w
        | ($q.x + $q.width / 2 > $w.x) and ($q.x + $q.width / 2 < $w.x + $w.width) and ($q.y + $q.height / 2 > $w.y) and ($q.y + $q.height / 2 < $w.y + $w.height)')" true
    probe activateWindowId "$(idOf "$ask")" >/dev/null; probe key 1 0 >/dev/null; sleep .8
    check "$say: answered, only it is left" is "$(idOf "$ask")$(on "$asks")" $lands
    carries

    # Let go, it is a card on the display it is let go on, and its app is told
    # that it fills the screen no more.
    for to in Virtual-0 Virtual-1; do
        say="$sort, $hand, fills the screen over $to"
        opens titledCompanion Film 400 480
        hold Film "$to"
        client fullScreenCompanion Film true; sleep 1
        let_go
        echo "let go $(fact Film '[.output, .fullScreen, .x, .y, .width, .height, .hidden] | tostring')"
        check "$say: it is on that display" is "$(on Film) $(fact Film .hidden)" "$to false"
        if [[ $sort == cards && $to == Virtual-1 ]]; then check "$say: it fills it" is "$(fact Film '.fullScreen and .width == 1280 and .height == 800')" true
        else check "$say: it is a card there" is "$(fact Film '(.fullScreen | not) and .width < 1280 and .height < 800')" true; fi
        check "$say: the hand is empty" idle
        client fullScreenCompanion Film false; sleep 1.4
        check "$say: back from it, it is a card" is "$(fact Film '.fullScreen') $(on Film)" "false $to"
        client closeTitled Film; sleep .8
        carries
    done

    for from in Virtual-0 Virtual-1; do
        say="$sort, $hand, $([[ $from == Virtual-0 ]] && echo "the display it came from" || echo "the display under it") unplugged"
        opens titledCompanion Left 400 480
        probe sendCaptionToOutput Left Virtual-0 >/dev/null; sleep 1.4; hold Left Virtual-1
        kscreen-doctor "output.$from.disable" >/dev/null 2>&1; sleep 1.5
        let_go 2
        other=Virtual-1; [[ $from == Virtual-1 ]] && other=Virtual-0
        check "$say: it is on the one still there" is "$(on Left) $(fact Left .hidden)" "$other false"
        check "$say: the hand is empty" idle
        kscreen-doctor "output.$from.enable" >/dev/null 2>&1; sleep 3
        check "$say: plugged in, it is on a display" bash -c "[[ '$(on Left)' == Virtual-* ]]"
        client closeTitled Left; sleep .8
        [[ $(on Other) == Virtual-1 ]] || { probe sendCaptionToOutput Other Virtual-1 >/dev/null; sleep 1.4; }
        carries
    done
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: carry interrupted: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card in the hand is let go of whole whatever happens to it'
