#!/usr/bin/env bash
# With single cards, a card that went to the other display behind its Stack's
# front, and that the person takes straight back, stays back: by KWin's own key
# for the next display, and by its title bar. Cards puts such a card back
# itself only when its application's late answer moved it, never when a person
# did.
#
# Needs the tablet fixture, for its two displays, and global shortcuts, for
# KWin's key, given Meta+F9 by the test.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: card turn back: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(kad workspaceContext | jq -c '[.applications[] | [.title, .output, .hasCard, .minimized]]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
on() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" 'first(.applications[] | select(.windowId == $id)) | .output'; }
stands() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .output'; }
# evdev key codes.
Meta=125 Shift=42 S=31 Left=105 Right=106 F9=67
now() { date +%s%N | cut -c1-13; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 400 700 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
for title in Stays Goes; do
    client titledCompanion "$title" 400 480; sleep 1.2
    [[ $(on "$title") == Virtual-0 ]] || { probe sendCaptionToOutput "$title" Virtual-0 >/dev/null; sleep 1.4; }
done
goes=$(idOf Goes) stays=$(idOf Stays)
for id in "$goes" "$stays"; do probe serverDecorate "$id" >/dev/null; done; sleep .4
grabs() {
    if [[ $hand == pointer ]]; then probe pointer "$1" "$2"; probe contactButton true; else probe down 61 "$1" "$2"; fi >/dev/null
}
go() { if [[ $hand == pointer ]]; then probe contactMotion "$1" "$2"; else probe motion 61 "$1" "$2"; fi >/dev/null; }
lets_go() { if [[ $hand == pointer ]]; then probe contactButton false; else probe up 61; fi >/dev/null; sleep 1.6; }
# The Active card's title bar on the far display carried to the near one.
crosses() {
    if [[ $near == Virtual-0 ]]; then grabs 1920 31; go 1880 60; go 1200 300; go 640 400
    else grabs 640 31; go 680 60; go 1360 300; go 1920 400; fi
}
settles() { if [[ $near == Virtual-0 ]]; then go 650 410; else go 1930 410; fi; sleep .2; lets_go; }
# To the far display, by Cards' own key, the Stack with its front.
sends() {
    probe activateWindowId "$goes" >/dev/null; sleep .8
    probe keyHeld "$toward" 1 "$Meta" "$Shift" >/dev/null; sent=$(now)
}
# Both on the near display again, one Stack, for the next try.
gathers() {
    [[ $(on Stays) == "$near" ]] || { probe sendCaptionToOutput Stays "$near" >/dev/null; sleep 1.6; }
    [[ $(on Goes) == "$near" ]] && return
    probe activateWindowId "$goes" >/dev/null; sleep .8
    hand=pointer; crosses; sleep .5; settles
}

for near in Virtual-0 Virtual-1; do
    far=Virtual-1 toward=$Right
    [[ $near == Virtual-1 ]] && far=Virtual-0 toward=$Left
    say="to $far"
    gathers
    [[ $near == Virtual-0 ]] && { sends; sleep 1.6; gathers; }
    sends; sleep 1.6
    check "$say: its Stack goes with it" is "$(on Goes) $(on Stays)" "$far $far"
    probe activateWindowId "$stays" >/dev/null; sleep .8
    probe key "$F9" "$Meta" >/dev/null; sleep 1.6
    check "$say: KWin's key takes the one behind back" is "$(on Stays) $(stands Stays)" "$near $near"

    gathers; sends; sleep .2
    probe activateWindowId "$stays" >/dev/null
    probe key "$F9" "$Meta" >/dev/null; echo "key $(($(now) - sent)) ms after it was sent"
    sleep 1.6
    check "$say: KWin's key at once takes it back too" is "$(on Stays) $(stands Stays)" "$near $near"

    # In Spread no card is in front, and the key moves the one last in use.
    gathers; sends; sleep .1
    probe key "$S" "$Meta" >/dev/null; sleep .1
    probe key "$F9" "$Meta" >/dev/null; echo "key in Spread $(($(now) - sent)) ms after it was sent"
    sleep 1.6
    check "$say: KWin's key at once in Spread takes it back" is "$(on Goes) $(stands Goes)" "$near $near"

    for held in pointer finger; do
        gathers; sends; sleep .2
        probe activateWindowId "$stays" >/dev/null
        hand=$held; crosses
        echo "$hand crossed $(($(now) - sent)) ms after it was sent"
        sleep .3
        check "$say: $hand, taken up at once: it is in the hand" test "$(kad nativeCarryState | jq .carrying)" = true
        settles
        check "$say: $hand, taken up at once: it stays where it is let go" is "$(on Stays) $(stands Stays)" "$near $near"
    done
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: card turn back: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card the person moves straight back stays back'
