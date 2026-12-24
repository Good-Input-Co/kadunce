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
# Meta+B, as a person pairs: the card stage then presents the layout, which
# is what the presses beside it ask of it.
probe key 48 125
sleep 1.2
panes() { kad workspaceContext | jq -c '[.applications[] | select(.pane) | .title] | sort'; }
before=$(panes)
echo "panes: $before"
check "the layout is the two windows opened last" is "$before" '["Pane B","unload-client"]'
check "the card stage presents the layout" is "$(kad workspaceContext | jq -r '.cardStage.presentation')" bento
check "the GTK windows wait hidden behind it" is "$(kad workspaceContext | jq '[.applications[] | select(.pane | not) | select(.title | startswith("Hidden"))] | length')" 2
presentation() { kad workspaceContext | jq -r '.cardStage.presentation'; }
hiddenFocused() { kad workspaceContext | jq '[.applications[] | select(.focused and (.title | startswith("Hidden")))] | length'; }
read -r cx top < <(probe windowFacts | jq -r 'first(.[] | select(.caption == "Pane B")) | "\(.x + .width / 2 | floor) \(.y | floor)"')
read -r lx rx my < <(kad workspaceContext | jq -r '[.applications[] | select(.pane) | .corners.frame | split(" ") as [$o, $s] | ($o | split(",") | map(tonumber)) as [$x, $y] | ($s | split("x") | map(tonumber)) as [$w, $h] | {l: $x, r: ($x + $w), m: ($y + $h / 2)}] | "\(map(.l) | min - 3 | floor) \(map(.r) | max + 2 | floor) \(.[0].m | floor)"')
# Above a pane, where only a hidden card's border reaches: nothing happens.
y=$(( top > 3 ? top - 3 : 0 ))
hidden=false
for name in 'Hidden A' 'Hidden B'; do [[ $(probe inMargin "$name" "$cx" "$y") == true ]] && hidden=true; done
echo "above the pane at $cx $y a hidden card's border reaches: $hidden"
check "a hidden card reaches above the pane" is "$hidden" true
probe pointer "$cx" "$y"; sleep .2
probe button true; sleep .08; probe button false; sleep .8
check "a click above the pane leaves the pair" is "$(panes)" "$before"
probe down 81 "$cx" "$y"; sleep .06; probe up 81; sleep .8
check "a tap above the pane leaves the pair" is "$(panes)" "$before"
check "no hidden card took the focus" is "$(hiddenFocused)" 0
# The gutter between the panes is their divider: a click there pages nothing.
inner=$(kad workspaceContext | jq -r '[.applications[] | select(.pane) | .corners.frame | split(" ")[0] | split(",")[0] | tonumber] | max - 5')
probe pointer "$inner" "$my"; sleep .2
probe button true; sleep .08; probe button false; sleep 1
check "a click between the panes leaves the pair" is "$(panes)" "$before"
check "and pages nothing" is "$(kad workspaceContext | jq -r '.cardStage.presentation')" bento
# Beside the pair: the pair is the row's last entry, so the right side stays,
# and the left pages to the entry before it, as beside the Active card.
probe pointer "$rx" "$my"; sleep .2
probe button true; sleep .08; probe button false; sleep 1
check "a click right of the last entry leaves the pair" is "$(panes)" "$before"
probe pointer "$lx" "$my"; sleep .2
probe button true; sleep .08; probe button false; sleep 1.5
echo "after a click left of the pair: $(presentation) $(panes)"
check "a click left of the pair pages to the card before it" is "$(presentation)" active
check "that card is a hidden one, now the Active card" is "$(hiddenFocused)" 1
read -r ax < <(kad workspaceContext | jq -r 'first(.applications[] | select(.focused)) | .corners.frame | split(" ")[0] | split(",")[0]')
probe down 82 $((1280 - 4)) "$my"; sleep .06; probe up 82; sleep 1.5
echo "after a tap right of the Active card: $(presentation) $(panes)"
check "a tap right of it brings the pair back whole" is "$(panes)" "$before"
check "as its layout" is "$(presentation)" bento
if ((failures)); then echo "FAIL: bento hidden gap: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a press beside a layout is the layout'"'"'s: above it nothing, beside it a page, and back onto the pair brings it whole'
