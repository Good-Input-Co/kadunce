#!/usr/bin/env bash
# CARD-LIFECYCLE § Bento: the cards a layout hides stand behind its panes at
# the Active card's size. An application drawing its own title bar keeps an
# invisible resize border outside its frame, so a hidden one reached past the
# panes into the margin, where a click beside the layout landed on it: KWin
# raised it, the layout called it into a pane, and each click swapped a pane.
# A press there is the layout's, and the pair stays as it was.
#
# Needs the tablet fixture. Every check is reported, so a failure does not hide
# the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: bento hidden gap: $name" >&2; failures=$((failures + 1)); fi
}
is() { test "$1" = "$2"; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
probe pointer 600 400
pids=()
for name in 'Hidden A' 'Hidden B'; do
    python3 "$(dirname "$0")/gtk-pane.py" "$name" &
    pids+=($!)
    sleep .6
done
KADUNCE_TEST_FRAMELESS=1 "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
pids+=($!)
trap 'kill "${pids[@]}" 2>/dev/null || true' EXIT
for attempt in {1..60}; do probe windowFacts | jq -e 'any(.[]; .caption == "unload-client")' >/dev/null && break; sleep .1; done
sleep .6
client colouredCompanion 'Pane B' 3b6ea5 560 420
for attempt in {1..60}; do
    [[ $(probe windowFacts | jq '[.[] | select(.caption == "Hidden A" or .caption == "Hidden B" or .caption == "Pane B")] | length') == 3 ]] && break
    sleep .1
done
sleep .8
idOf() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .id'; }
probe activateWindowId "$(idOf 'Pane B')" >/dev/null
sleep .5
test "$(kad toggleBentoOnOutput Virtual-0)" = true || { echo "FAIL: bento hidden gap: no layout" >&2; exit 1; }
sleep 1.2
panes() { kad workspaceContext | jq -c '[.applications[] | select(.pane) | .title] | sort'; }
before=$(panes)
echo "panes: $before"
check "the layout is the two windows opened last" is "$before" '["Pane B","unload-client"]'
check "the GTK windows wait hidden behind it" is "$(kad workspaceContext | jq '[.applications[] | select(.pane | not) | select(.title | startswith("Hidden"))] | length')" 2
# Points beside the panes that a hidden card's border reaches.
read -r gx gy < <(probe windowFacts | jq -r 'first(.[] | select(.caption == "Hidden B")) | "\(.x + .width + 3 | floor) \(.y + .height / 2 | floor)"')
read -r lx ly < <(probe windowFacts | jq -r 'first(.[] | select(.caption == "Hidden B")) | "\(.x - 3 | floor) \(.y + .height / 2 | floor)"')
touch=80
for point in "$gx $gy" "$lx $ly"; do
    set -- $point
    hidden=false
    for name in 'Hidden A' 'Hidden B'; do [[ $(probe inMargin "$name" "$1" "$2") == true ]] && hidden=true; done
    echo "at $1 $2 a hidden card's border reaches: $hidden"
    check "a hidden card reaches $1 $2" is "$hidden" true
    probe pointer "$1" "$2"; sleep .2
    probe button true; sleep .08; probe button false; sleep .8
    check "a click at $1 $2 leaves the pair" is "$(panes)" "$before"
    touch=$((touch + 1))
    probe down "$touch" "$1" "$2"; sleep .06; probe up "$touch"; sleep .8
    check "a tap at $1 $2 leaves the pair" is "$(panes)" "$before"
done
check "no hidden card took the focus" is "$(kad workspaceContext | jq '[.applications[] | select(.focused and (.title | startswith("Hidden")))] | length')" 0
if ((failures)); then echo "FAIL: bento hidden gap: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a press beside a layout is the layout'"'"'s, not a hidden card'"'"'s'
