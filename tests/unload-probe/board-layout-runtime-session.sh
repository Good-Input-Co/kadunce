#!/usr/bin/env bash
# A layout saved from a Board and opened on another workspace comes back
# whole: its runs of books at their widths, one above another, a Stack, and
# the books out of view. An application that opens another window has it take
# the place, and the one it had stays; one that opens none is brought over,
# and the Board it left closes up. Two windows of one application are two places.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-1
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else
        echo "FAIL: board layout: $name: $*" >&2; failures=$((failures + 1))
        echo "rail $(board rail "$on" | jq -c '{offset, view, columns, runs}')"
        echo "state $(board boardState | jq -c '[.[] | {window, tier, behind, frame}]')"
    fi
}
is() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -c --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
at() { of "$1" .drawn | jq -r --argjson x "$2" --argjson y "$3" '"\(.[0] + .[2] * $x | floor) \(.[1] + .[3] * $y | floor)"'; }
app() { kad workspaceContext | jq -r --arg id "$1" "first(.applications[] | select(.windowId == \$id)) | $2"; }
desktop_of() { probe windowFacts | jq -r --arg c "$1" 'first(.[] | select(.caption == $c)) | .desktops | join(",")'; }
calls() { python3 "$(dirname "${BASH_SOURCE[0]}")/layout-calls.py" "$@"; }
# What a layout keeps, but where it was drawn and which was seen.
kept() { calls read | jq -c '[.[] | select(.display == "Virtual-1") | {apps, stack, run, x: (.x * 50 | round), y: (.y * 50 | round), w: (.width * 50 | round), h: (.height * 50 | round)}]'; }
drop() { board carryApplication "$(app "$1" .appId)" "$1" >/dev/null; kad aimPlacement "$2" "$3" >/dev/null; sleep "${4:-.1}"; kad placeApplication "$(app "$1" .appId)" "$1" "$2" "$3" "drop-$RANDOM" >/dev/null; sleep 1.2; }
key() { probe key "$1" "${2:-0}" >/dev/null; sleep 1; }
spreadKey() { probe pointer "$cx" "$cy" >/dev/null; key 31 125; }
mkdir -p "$XDG_DATA_HOME/applications"
for name in alpha beta gamma delta epsilon zeta eta; do
    { printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$name"
      [[ $name == alpha || $name == beta ]] && printf 'Actions=new-window;\n\n[Desktop Action new-window]\nName=New Window\nExec=true\n'
    } > "$XDG_DATA_HOME/applications/scene-$name.desktop"
done
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
desks=(org.kde.KWin /VirtualDesktopManager)
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop 1 Other
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop 2 Third
one=$(qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current)
two=$(qdbus6 --literal "${desks[@]}" org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one" | head -1)
three=$(qdbus6 --literal "${desks[@]}" org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -v "$one\|$two" | head -1)
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .4
board setBoard "$on" true >/dev/null; kad setDisplaySizing "$on" connected >/dev/null
read -r mx my mw mh < <(kad workspaceContext | jq -r '.displayContext.displays[] | select(.name == "Virtual-1") | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
cx=$((mx + mw / 2)) cy=$((my + mh / 2))
probe pointer "$cx" "$cy" >/dev/null
for name in alpha beta gamma delta epsilon zeta; do client appCompanion "scene-$name" "$name" 240 160; sleep 1; done
for name in alpha beta gamma delta epsilon zeta; do printf -v "$name" %s "$(idOf "$name")"; done

# Gamma goes under beta, epsilon behind delta, and the first is made wider.
probe activateWindowId "$beta" >/dev/null; sleep .8
read -r x y < <(at "$beta" .5 .95); drop "$gamma" "$x" "$y"
probe activateWindowId "$delta" >/dev/null; sleep .8
read -r x y < <(at "$delta" .5 .5); drop "$epsilon" "$x" "$y" 1.6
probe activateWindowId "$alpha" >/dev/null; sleep .8
read -r x y < <(at "$alpha" 1 .5)
probe pointer $((x + 5)) "$y" >/dev/null; sleep .3; probe contactButton true >/dev/null; sleep .2
probe contactMotion $((x + mw / 20)) "$y" >/dev/null; sleep .2; probe contactMotion $((x + mw / 8)) "$y" >/dev/null; sleep .4
probe contactButton false >/dev/null; sleep 1
saved=$(kept); calls read > "$XDG_RUNTIME_DIR/layout.json"
echo "saved $saved"
check "it reads every book, a pair one above the other and a Stack" is "$(jq -c 'map(.apps | map(sub("scene-"; ""))) | sort' <<<"$saved")" '[["alpha"],["beta"],["epsilon","delta"],["gamma"],["zeta"]]'
check "the first is wider than half" test "$(jq 'map(select(.apps == ["scene-alpha"]))[0].w > 28' <<<"$saved")" = true
sizes=$(for each in alpha beta gamma delta zeta; do of "${!each}" '.drawn[2:] | map(round)'; done | jq -sc .)

# On the other workspace, one window there already that is no part of it.
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$two"; sleep 1
client appCompanion scene-other own 240 160; sleep 1
answer=$(calls open "$XDG_RUNTIME_DIR/layout.json"); echo "answer $answer"
check "those that open more than one are asked for another" is "$(jq -c '.newWindow | sort' <<<"$answer")" '["scene-alpha","scene-beta"]'
check "every one is launched, open elsewhere or not" is "$(jq '.launch | length' <<<"$answer")" 6
sleep .6; client appCompanion scene-beta beta2 240 160; sleep .7; client appCompanion scene-alpha alpha2 240 160
for i in {1..40}; do sleep .3; [[ $(kept | jq 'length') -ge 5 && $(desktop_of zeta) == "$two" ]] && break; done; sleep 2.5
now=$(kept); echo "now $now"
check "it comes back as it was kept" is "$(jq -c '[.[] | select(.apps != ["unload-client"])] | .[0:5]' <<<"$now")" "$saved"
for each in alpha beta; do
    check "$each stays where it was" is "$(desktop_of "$each")" "$one"
    check "and another stands in the layout" is "$(desktop_of "${each}2")" "$two"
done
for each in gamma delta epsilon zeta; do check "$each, with no other window, came over" is "$(desktop_of "$each")" "$two"; done
alpha=$(idOf alpha2) beta=$(idOf beta2)
check "each at the size it had" is "$(for each in alpha beta gamma delta zeta; do of "${!each}" '.drawn[2:] | map(round)'; done | jq -sc .)" "$sizes"
check "its windows really that size" is "$(board boardState | jq '[.[] | select(.tier == "live" and (.behind | not)) | (.frame[2] - .drawn[2] | fabs < 2) and (.frame[3] - .drawn[3] | fabs < 2)] | all')" true
check "the first of it is in use" is "$(app "$alpha" .focused)" true

# Those brought over can be put back, with the place each had kept for it.
brought=$(gdbus call --session -d org.kde.KWin -o /Kadunce -m co.goodinput.Kadunce.layoutBroughtOver); echo "brought $brought"
check "it says how many came over" grep -q "'count': <4>" <<<"$brought"

# Back on the first: two books, side by side, and no room kept.
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$one"; sleep 1.5
check "the workspace they left has closed up" is "$(board rail "$on" | jq -c '[(.columns | length), .offset]')" '[2,0]'

# Its workspace left while it still opens, it stands when shown again.
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$three"; sleep 1
calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null; sleep .4
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$one"; sleep 11
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "$three"; sleep 3
now=$(kept); echo "left and back $now"
check "left while it opened, it is whole when shown again" is "$(jq -c '.[0:5]' <<<"$now")" "$saved"
# Asked for with Spread open over it, it stands once Spread closes.
front=$(kad workspaceContext | jq -r '[.applications[] | select(.appId == "scene-zeta")][0].windowId')
probe activateWindowId "$front" >/dev/null; sleep .8
probe contactMotion "$cx" "$cy" >/dev/null; board carryApplication scene-zeta "$front" >/dev/null
kad aimPlacement $((mx + mw / 4)) "$cy" >/dev/null; sleep .8; kad placeApplication scene-zeta "$front" $((mx + 12)) "$cy" "moved" >/dev/null; sleep 1.2
now=$(kept); check "moved by hand, it is another order" test "$now" != "$saved"
spreadKey; sleep 1
calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null; sleep 8
check "Spread stays open" is "$(board boardState | jq '[.[] | select(.output == "Virtual-1")] | any(.spread)')" true
spreadKey; sleep 2.5
now=$(kept); echo "after Spread $now"
check "asked for over Spread, it stands once that closes" is "$(jq -c '.[0:5]' <<<"$now")" "$saved"
# Two windows of one application, one of them out of view, each its own place.
known=("$one" "$two" "$three")
fresh() {
    qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.createDesktop "${#known[@]}" "Desk ${#known[@]}"; sleep .3
    known+=("$(qdbus6 --literal "${desks[@]}" org.kde.KWin.VirtualDesktopManager.desktops | grep -o '[0-9a-f-]\{36\}' | grep -vF "$(printf '%s\n' "${known[@]}")" | head -1)")
    qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.current "${known[-1]}"; sleep 1
}
fresh
for name in one two; do client appCompanion scene-alpha "alpha $name" 240 160; sleep 1; done
client appCompanion scene-eta eta 240 160; sleep 1
saved=$(kept); calls read > "$XDG_RUNTIME_DIR/layout.json"; echo "two of one application $saved"
check "both windows of one application are kept" is "$(jq -c 'map(.apps[0]) | sort' <<<"$saved")" '["scene-alpha","scene-alpha","scene-eta"]'
fresh
answer=$(calls open "$XDG_RUNTIME_DIR/layout.json"); echo "answer $answer"
check "and both are asked for" is "$(jq -c '[.launch, .newWindow | map(select(. == "scene-alpha")) | length]' <<<"$answer")" '[2,2]'
sleep .6; for name in three four; do client appCompanion scene-alpha "alpha $name" 240 160; sleep .5; done
for i in {1..40}; do sleep .3; [[ $(kept | jq 'length') -ge 3 ]] && break; done; sleep 2.5
now=$(kept); echo "now $now"
check "it comes back with both" is "$now" "$saved"
check "no window has two owners" test -z "$(kad ownershipViolations)"
if ((failures)); then echo "FAIL: board layout: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a saved layout comes back whole on another workspace'
