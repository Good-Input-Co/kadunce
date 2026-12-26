#!/usr/bin/env bash
# With the Board off and cards on both displays, a card carried to a side edge
# of the other display stays there: it is that display's Active card where it
# holds none, and beside the card shown there where it holds one. By mouse and
# by finger, at either side.
#
# Every check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: card side over: $name: $*" >&2; failures=$((failures + 1))
        echo "state $(kad workspaceContext | jq -c '[.applications[] | {title, output, hasCard, pane, minimized}]') $(probe windowFacts | jq -c '[.[] | select(.minimized | not) | [.caption, .output, .x, .y, .width, .height]]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
on() { kad workspaceContext | jq -r --arg id "$(idOf "$1")" 'first(.applications[] | select(.windowId == $id)) | .output'; }
active() { kad workspaceContext | jq -r --arg d "$1" --arg id "$(idOf "$2")" 'first(.displayContext.displays[] | select(.name == $d)) | .cardStage.activeCardId == $id'; }
panes() { kad workspaceContext | jq -r --arg d "$1" '[.applications[] | select(.pane and .output == $d) | .title] | sort | join(" ")'; }
leftOf() { probe windowGeometry "$(idOf "$1")" | jq '.x'; }
go() { if [[ $1 == pointer ]]; then probe contactMotion "$2" "$3"; else probe motion 61 "$2" "$3"; fi >/dev/null; }
# Takes the window named, by its title bar, to that point.
carry() {
    local title=$1 ex=$2 ey=$3 hand=${4:-pointer} x y
    probe activateWindowId "$(idOf "$title")" >/dev/null; sleep .8
    read -r x y < <(probe titleBarOf "$(idOf "$title")" | jq -r '"\(.x | floor) \(.y | floor)"')
    if [[ $hand == pointer ]]; then probe pointer "$x" "$y"; sleep .2; probe contactButton true; else probe down 61 "$x" "$y"; fi >/dev/null
    sleep .2
    go "$hand" $((x + 40)) $((y + 30)); sleep .2
    go "$hand" $(((x + ex) / 2)) $(((y + ey) / 2)); sleep .1
    go "$hand" "$ex" "$ey"; sleep .6
    if [[ $hand == pointer ]]; then probe contactButton false; else probe up 61; fi >/dev/null
    sleep 1.8
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 500 400 >/dev/null
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .8
for title in One Two; do client titledCompanion "$title" 400 480; sleep 1; probe serverDecorate "$(idOf "$title")" >/dev/null; sleep .6; done
read -r left right mid < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.x + .width) \(.y + .height / 2 | floor)"')
check "both on the first display" is "$(on One) $(on Two)" "Virtual-0 Virtual-0"
for hand in pointer finger; do
    for side in right left; do
        x=$((right - 5)); [[ $side == left ]] && x=$((left + 5))
        carry One "$x" "$mid" "$hand"
        check "$hand, $side: one goes to the display with none" is "$(on One) $(active Virtual-1 One)" "Virtual-1 true"
        carry Two "$x" "$mid" "$hand"
        check "$hand, $side: and one beside it" is "$(on Two) $(panes Virtual-1)" "Virtual-1 One Two"
        if [[ $side == right ]]; then check "$hand: at the right" test "$(leftOf Two)" -gt "$(leftOf One)"
        else check "$hand: at the left" test "$(leftOf Two)" -lt "$(leftOf One)"; fi
        # The second beside the first, not onto it.
        carry Two 500 400 "$hand"; carry One 1200 400 "$hand"
        check "$hand, $side: both go back" is "$(on One) $(on Two)" "Virtual-0 Virtual-0"
    done
done
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: card side over: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a card carried to a side edge of another display stays there'
