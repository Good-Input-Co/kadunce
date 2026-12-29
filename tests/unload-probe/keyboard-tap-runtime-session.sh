#!/usr/bin/env bash
# The keys come up only when the person asks for them (DECISIONS.md § The
# keyboard comes up for the text, not for focus). A tap on a field keeps them;
# the application focusing its field itself after a touch elsewhere, or a new
# window arriving with its field focused, leaves them down; a request through
# Kadunce raises them. In Qt's applications too, a tap anywhere in a terminal
# asks, and so does a tap on another line of an editor, below its last line or
# in a blank document, or in a field while another held the text, but not on a
# toolbar.
#
# Needs the tablet fixture: the window is a card on the touch display.
# Every check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
vk() { qdbus6 org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard."$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: keyboard tap: $name" >&2; failures=$((failures + 1)); fi
}
up() { test "$(vk visible)" = true; }
down() { test "$(vk visible)" = false; }
tap() { probe down "$1" "$2" "$3"; sleep .05; probe up "$1"; sleep .3; }
lower() { probe hideKeyboard; sleep .6; }
report() { echo "  $1: keys $(vk visible) cursor $(probe keyboardState | jq -c '.cursor')"; }
mkdir -p "$XDG_DATA_HOME/applications"
printf '[Desktop Entry]\nType=Application\nName=Probe terminal\nExec=true\nCategories=System;TerminalEmulator;\n' \
    >"$XDG_DATA_HOME/applications/co.goodinput.ProbeTerminal.desktop"
middle() { probe windowFacts | jq -r --arg name "$1" 'first(.[] | select(.caption == $name)) | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"'; }
for attempt in {1..40}; do qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe && break; sleep .1; done
for attempt in {1..40}; do [[ $(vk available 2>/dev/null) == true ]] && break; sleep .1; done
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client topTextCompanion
sleep .8
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep 1
client focusText 'Keyboard top probe'
sleep 1
lower
cursor=$(probe keyboardState | jq -c '.cursor')
report 'the field, focused'
cx=$(jq '.x + 40 | floor' <<<"$cursor"); cy=$(jq '.y + .height / 2 | floor' <<<"$cursor")
frame=$(probe windowFacts | jq -c 'first(.[] | select(.caption == "Keyboard top probe"))')
mx=$(jq '.x + .width / 2 | floor' <<<"$frame"); my=$(jq '.y + .height / 2 | floor' <<<"$frame")

tap 1 "$cx" "$cy"
sleep 1
report 'a tap on the field'
check 'a tap on the line of the text brings the keys up' up
lower

tap 3 "$mx" "$my"
client topTextCompanion
sleep 1.5
report 'a new window'
check 'a new window with its field focused leaves them down' down
lower

kad raiseKeyboard
sleep 1.2
report 'a request'
check 'a request through Kadunce brings them up' up
lower

client terminalTextCompanion co.goodinput.ProbeTerminal
sleep 2
lower
read -r tx ty <<<"$(middle 'Keyboard terminal probe')"
tap 5 "$tx" "$ty"
sleep 1.2
report 'a tap in a terminal, off its line'
check 'a tap anywhere in a Qt terminal brings them up' up
lower

client linesTextCompanion
sleep 2
lower
read -r lx ly <<<"$(middle 'Keyboard lines probe')"
tap 7 "$lx" "$ly"
sleep 1.2
report 'a tap on another line'
check "a tap on another line of a Qt editor brings them up" up
lower

client shortTextCompanion
sleep 2
lower
read -r sx sy <<<"$(middle 'Keyboard short probe')"
tap 17 "$sx" "$sy"
sleep 1.2
report 'a tap below the last line'
check 'a tap below the last line of a short document brings them up' up
lower

client messageCompanion false
sleep 2
lower
read -r px py <<<"$(middle 'Keyboard message probe')"
tap 19 "$px" "$py"
sleep 1.2
report 'a tap in the body, the address holding the text'
check 'a first tap in a field brings them up while another held the text' up
lower

client messageCompanion true
sleep 2
lower
read -r px py <<<"$(middle 'Keyboard page probe')"
tap 21 "$px" "$py"
sleep 1.2
report 'a tap in a page that scrolls, the address holding the text'
check 'a first tap in a page that scrolls brings them up while another held the text' up
lower

# A blank document's cursor is nowhere and does not move for a tap. It has a
# process of its own, as an application just started does.
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" --blank &
blank_pid=$!
trap 'kill "$client_pid" "$blank_pid" 2>/dev/null || true' EXIT
sleep 2
lower
read -r bx by <<<"$(middle 'Keyboard blank probe')"
read -r left top width <<<"$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Keyboard blank probe")) | "\(.x | floor) \(.y | floor) \(.width | floor)"')"
tap 9 $((left + width / 4)) $((top + 70))
sleep 1.2
report "a tap on a blank document's toolbar"
check "a tap on a blank document's toolbar leaves them down" down
lower
tap 11 "$bx" "$by"
sleep 1.2
report 'a tap in a blank document'
check 'a tap in a blank document brings them up' up
lower
tap 13 "$bx" "$by"
sleep 1.2
check 'and again, once they are put away' up
lower
# Qt first places a field's cursor as if the field stood at its window's top,
# so a tap at that very height reads as on its line and does bring the keys.
# This one is clear of it.
tap 15 $((left + width * 3 / 4)) $((top + 80))
sleep 1.2
report 'a tool that opens its own field'
check 'a tool that puts the text in a field elsewhere leaves them down' down
lower

if ((failures)); then echo "FAIL: keyboard tap: $failures checks failed" >&2; exit 1; fi
echo 'PASS: the keys come up for a tap on the text, in a terminal, and a request, and for nothing else'
