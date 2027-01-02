#!/usr/bin/env bash
# The lower card of a book, lifted in Spread by its right side and slowly
# carried straight up over the upper one: the row stands as it was, as the hand
# has gone to neither side. Gone to a side as well, the place there opens.
# Escape puts it back, and so does a finger on the screen.
#
# Needs the tablet fixture, whose second display can hold a Board. Every
# check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
board() { qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board."$@"; }
failures=0 on=Virtual-0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $on: $name"; else
        echo "FAIL: board lift: $on: $name: $*" >&2; failures=$((failures + 1))
        echo "drawn $(others '') rail $(board rail "$on" | jq -c '{offset, view, columns}')"
    fi
}
is_() { test "$1" = "$2"; }
idOf() { probe windowIdByCaption "$1"; }
of() { board boardState | jq -r --arg id "$1" "first(.[] | select(.id == \$id)) | $2"; }
# The place of every card but one, from the left.
others() { board boardState | jq -c --arg on "$on" --arg but "$1" '[.[] | select(.output == $on and .id != $but) | .drawn | map(round)] | sort'; }
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .5
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client hideMain; sleep .6
kwriteconfig6 --file kaduncerc --group Board --key AnyDisplay true
kwriteconfig6 --file kaduncerc --group Board --key WholeViews true

for on in Virtual-0 Virtual-1; do
    read -r mx my mw mh < <(kad workspaceContext | jq -r --arg on "$on" '.displayContext.displays[] | select(.name == $on) | .geometry | "\(.x) \(.y) \(.width) \(.height)"')
    probe pointer $((mx + mw / 2)) $((my + mh / 2)) >/dev/null
    check "it takes a Board" test "$(board setBoard "$on" true)" = on; sleep .4
    for name in Upper Lower Next; do client titledCompanion "$name$on" 240 160; sleep 1.2; done
    upper=$(idOf "Upper$on") lower=$(idOf "Lower$on")
    probe activateWindowId "$upper" >/dev/null; sleep .8
    read -r x y < <(of "$upper" '.drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] * .94 | floor)"')
    app=$(kad workspaceContext | jq -r --arg id "$lower" 'first(.applications[] | select(.windowId == $id)) | .appId')
    board carryApplication "$app" "$lower" >/dev/null; kad aimPlacement "$x" "$y" >/dev/null; sleep .4
    kad placeApplication "$app" "$lower" "$x" "$y" "drop-$RANDOM" >/dev/null; sleep 1.2
    check "one stands under the other" test "$(of "$lower" '.drawn[1] | floor')" -gt "$(of "$upper" '.drawn | .[1] + .[3] - 4 | floor')"
    probe key 31 125 >/dev/null; sleep 1.2

    whole=$(others '')
    read -r x y < <(of "$lower" '.drawn | "\(.[0] + .[2] * .92 | floor) \(.[1] + .[3] * .3 | floor)"')
    to=$(of "$upper" '.drawn | .[1] + .[3] * .5 | floor')
    probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .1
    probe pointer "$x" $((y - 20)) >/dev/null; sleep .3
    stood=$(others "$lower") moved=
    for i in {1..24}; do
        probe pointer $((x - i % 3 * 4)) $((y - 20 + (to - y + 20) * i / 24)) >/dev/null; sleep .1
        now=$(others "$lower"); [[ $now == "$stood" ]] || moved=$now
    done
    # Rested over it a good while: that asks for a Stack, never for a gap.
    for _ in {1..12}; do sleep .1; now=$(others "$lower"); [[ $now == "$stood" ]] || moved=$now; done
    echo "$on: stood $stood"
    check "lifted straight up, the row stands" test -z "$moved"
    # Off to that side as well, it is asked for, and the place opens there.
    right=$(of "$upper" '.drawn | .[0] + .[2] * .92 | floor')
    for i in {1..8}; do probe pointer $((x - 90 * i / 8)) "$to" >/dev/null; sleep .03; done
    for i in {1..8}; do probe pointer $((x - 90 + (right - x + 90) * i / 8)) "$to" >/dev/null; sleep .03; done
    sleep 1
    check "gone to a side, the place there opens" test "$(others "$lower")" != "$stood"
    probe key 1 0 >/dev/null; sleep .8; probe button false >/dev/null; sleep .8
    check "Escape puts it back under the other" test "$(of "$lower" '.drawn[1] | floor')" -gt "$(of "$upper" '.drawn | .[1] + .[3] - 4 | floor')"

    # A finger on the screen puts back what the mouse holds, and the button's
    # lift after it does nothing.
    probe pointer "$x" "$y" >/dev/null; sleep .1; probe button true >/dev/null; sleep .1
    probe pointer "$x" $((y - 20)) >/dev/null; sleep .3
    for i in {1..8}; do probe pointer $((x + (right - x) * i / 8)) $((y - 20 + (to - y + 20) * i / 8)) >/dev/null; sleep .05; done; sleep .3
    probe down 62 $((mx + mw / 2)) $((my + mh - 60)) >/dev/null; sleep .1; probe up 62 >/dev/null; sleep .8
    check "a finger puts back what the mouse holds" test "$(of "$lower" '.drawn[1] | floor')" -gt "$(of "$upper" '.drawn | .[1] + .[3] - 4 | floor')"
    probe button false >/dev/null; sleep .8
    check "and the button's lift leaves Spread as it was" is_ "$(others '')" "$whole"
    probe key 1 0 >/dev/null; sleep .8
    board setBoard "$on" false >/dev/null; sleep .4
    for name in Upper Lower Next; do client closeCompanion "$name$on"; done; sleep 1
done
kill -0 "$client_pid"
((failures == 0)) || { echo "FAIL: board lift: $failures checks failed" >&2; exit 1; }
echo 'PASS: a card lifted straight up over the one above it parts nothing'
