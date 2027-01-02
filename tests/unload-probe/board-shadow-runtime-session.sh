#!/usr/bin/env bash
# The shadow a card casts (CardShadow), on a Board: it falls on the desk under
# a card, and none falls in Spread (ITASCA-VISUAL-LANGUAGE.md).
#
# Needs OpenGL compositing and the tablet fixture. Every check is reported, so
# a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: board shadow: $name: $*" >&2; failures=$((failures + 1)); fi
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
probe pointer 600 400
"${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
client_pid=$!
trap 'kill "$client_pid" 2>/dev/null || true' EXIT
sleep 1
client desktopSurface
client hideMain
kwriteconfig6 --file kwinrc --group Effect-kadunce --key CardShadow 0.9
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
sleep .6
client colouredCompanion Card 3a6ea5 500 360; sleep 1.2
card=$(probe windowIdByCaption Card)

# The light and dark just under the card: the desk is one even color, so any
# difference in it is the shadow.
under() {
    local at
    read -ra at < <(qdbus6 org.kde.KWin /Kadunce/Board co.goodinput.Kadunce.Board.boardState \
        | jq -r --arg id "$card" 'first(.[] | select(.id == $id)) | .drawn | "\(.[0] + .[2] / 2 | floor) \(.[1] + .[3] + 4 | floor)"')
    python3 "$here/capture-contrast.py" "${at[@]}" 20 20
}
desk=$(python3 "$here/capture-contrast.py" 630 792 20 8)
echo "contrast under the card on the desk: $desk"
check "a card casts its shadow on the desk" test "${desk:-0}" -gt 2
kad showCardLine >/dev/null; sleep 1.2
spread=$(under)
echo "contrast under the card in Spread: $spread"
check "and none in Spread" test "${spread:-255}" -le 2
probe key 1 0 >/dev/null; sleep 1
desk=$(python3 "$here/capture-contrast.py" 630 792 20 8)
check "back from Spread, it casts it again" test "${desk:-0}" -gt 2
if ((failures)); then echo "FAIL: board shadow: $failures checks failed" >&2; exit 1; fi
echo 'PASS: on a Board a card casts its shadow on the desk and none in Spread'
