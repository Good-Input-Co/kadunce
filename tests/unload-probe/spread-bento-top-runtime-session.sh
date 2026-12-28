#!/usr/bin/env bash
# INPUT.md § Active card and CARD-LIFECYCLE.md §6 on the display that can own
# cards: a Bento pair stands in Spread as one entry (as two cards side by
# side, the chosen one naming its partner, with [Spread] PairsAsOne=false); either chosen opens the layout, and a pane of it
# dragged by its title bar to the top edge leaves the layout as the Active
# card. A layout resumed from Spread is a placed one, so its panes carry as
# they do when the layout is first made: with no other card, beside a sleeping
# card, and once that sleeping card has closed, which leaves the layout as it
# was. At a fractional scale the pair holds though a client's frame lands
# part of a pixel off its pane.
#
# Needs the tablet fixture: only a display that can own cards holds cards.
# Every check is reported, so a failure does not hide the ones after it.
set -uo pipefail
[[ ${XDG_RUNTIME_DIR:-} == /tmp/kadunce-unload-*/runtime ]] || exit 1
probe() { qdbus6 org.kde.KWin /UnloadProbe "$@"; }
client() { qdbus6 co.goodinput.UnloadClient /Client "$@"; }
kad() { qdbus6 org.kde.KWin /Kadunce "$@"; }
failures=0
check() {
    local name=$1; shift
    if "$@" >/dev/null 2>&1; then echo "ok: $name"; else echo "FAIL: spread bento top: $name" >&2; failures=$((failures + 1)); fi
}
context() { kad workspaceContext | jq -e "$@"; }
kad_state() { kad nativeCarryState | jq -e "$@"; }
report() {
    echo "state $1 $(kad outputStageState | tr '\n' ' ') $(kad workspaceContext | jq -c '{p: .cardStage.presentation, active: .cardStage.active, sel: .cardStage.selectedCardId, bento: .desktopStage.active, apps: [.applications[] | {title, windowId, hasCard, stackSize, selected, minimized}]}')"
}
# How many times as long every motion takes. KWin reads it again a moment
# after it is asked to.
set_speed() {
    kwriteconfig6 --file kdeglobals --group KDE --key AnimationDurationFactor "$1"
    qdbus6 org.kde.KWin /KWin reconfigure
    sleep .7
}
log="$(dirname "$XDG_RUNTIME_DIR")/session.log"
# Whether the log lines given hold a pane drawn on its way from a smaller
# rect to its place, at a size between the two.
grew() {
    awk '
        /layout motion of/ {
            sizes = $0; n = 0
            while (match(sizes, /[0-9.]+x[0-9.]+\)/)) {
                split(substr(sizes, RSTART, RLENGTH - 1), part, "x")
                area[++n] = part[1] * part[2]
                sizes = substr(sizes, RSTART + RLENGTH)
            }
            from = area[1]; to = area[2]
        }
        /layout motion frame/ && match($0, / [0-9]+x[0-9]+ scale/) {
            split(substr($0, RSTART + 1, RLENGTH - 7), part, "x")
            drawn = part[1] * part[2]
            if (from < to && drawn >= from && drawn < to * .98) found = 1
        }
        END { exit !found }' "$1"
}
for attempt in {1..40}; do
    if qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kadunce_unload_probe; then break; fi
    sleep .1
done
touch=90
for pass in alone sleeper closed; do
    touch=$((touch + 3))
    # The pair stands as one entry in the first two passes, and as two cards
    # with [Spread] PairsAsOne=false in the last.
    pairs_as_one=true
    [[ $pass == closed ]] && pairs_as_one=false
    kwriteconfig6 --file kaduncerc --group Spread --key PairsAsOne "$pairs_as_one"
    probe pointer 600 400
    "${KADUNCE_UNLOAD_PROBE_BUILD}/bin/unload-client" &
    client_pid=$!
    trap 'kill "$client_pid" 2>/dev/null || true' EXIT
    sleep 1
    probe contactObserve
    probe contactStart >/dev/null
    client colouredCompanion "Neighbour" "c03a3a" 700 500
    sleep .8
    neighbour=$(probe windowIdByCaption "Neighbour")
    sleeper=
    if [[ $pass != alone ]]; then
        client colouredCompanion "Sleeper" "2e8b57" 560 420
        sleep .8
        sleeper=$(probe windowIdByCaption "Sleeper")
    fi
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kwin4_effect_kadunce
    sleep 1
    main=$(kad workspaceContext | jq -r --arg n "$neighbour" --arg s "$sleeper" \
        '[.applications[] | select(.windowId != $n and .windowId != $s)][0].windowId')
    probe contactFocus >/dev/null
    sleep .5
    if [[ -n $sleeper ]]; then
        # A card put to sleep beside the pair, as a minimized application is.
        probe minimizeWindow "$sleeper" true >/dev/null
        sleep .6
    fi
    # The neighbour is the card used before the Active one, so it is the partner.
    probe activateWindowId "$neighbour" >/dev/null
    sleep .4
    probe contactFocus >/dev/null
    sleep .5
    check "$pass: the Active card" context --arg id "$main" '.cardStage.presentation == "active" and .cardStage.selectedCardId == $id'

    # Carried by its title bar to the left edge, the Active card pairs with
    # its neighbour, the card used before it; then Spread.
    bounds=$(probe windowGeometry "$main")
    x=$(jq '.x+.width/2|floor' <<<"$bounds"); y=$(jq '.y+40|floor' <<<"$bounds")
    probe pointer "$x" "$y"
    client armMove
    probe down "$((touch + 2))" "$x" "$y"
    sleep .15
    probe motion "$((touch + 2))" 650 400; sleep .15
    probe motion "$((touch + 2))" 5 400; sleep .3
    probe up "$((touch + 2))"
    # It grows into its pane from where it was let go, rather than jumping
    # there from under the finger.
    pairing=()
    for sample in {1..16}; do
        pairing+=("$(kad nativeCarryState | jq -c --arg id "$main" \
            '[.bentoMotion[] | select(.window == $id and .arrival)][0] // empty | {started, rect, target}')")
        sleep .02
    done
    printf '%s\n' "${pairing[@]}" | grep . | sed "s/^/state $pass-pairing /"
    check "$pass: the carried card grows into its pane from where it was let go" \
        jq -se 'map(select(.rect != .target)) | length > 0' < <(printf '%s\n' "${pairing[@]}" | grep .)
    sleep 1.2
    # The carry kept the lift from KWin's title bar handling; the hold it
    # left is let go, so the next touch reaches what it lands on.
    check "$pass: no title bar still holds the lifted contact" kad_state '.titleBarHold == -1'
    report "$pass-paired"
    # At a fractional scale a pane can sit part of a pixel off its rect.
    echo "$pass: pane frames $(probe windowGeometry "$main" | jq -c .) $(probe windowGeometry "$neighbour" | jq -c .)"
    check "$pass: a Bento pair" context '.desktopStage.active'
    if [[ -n $sleeper ]]; then
        check "$pass: the sleeping window is a card, asleep" \
            context --arg id "$sleeper" 'first(.applications[] | select(.windowId == $id)) | .hasCard and .minimized'
    fi
    # The pane in use shrinks into its own card in the row, from the screen
    # it filled, rather than cutting to Spread. Slowed until the pair
    # is back, so that a machine drawing slowly still draws it on the way.
    set_speed 5
    kad showCardLine
    shrink=()
    for sample in {1..6}; do shrink+=("$(kad nativeCarryState | jq '.lineRect.width')"); done
    sleep 2
    rest=$(kad nativeCarryState | jq '.lineRect.width')
    echo "state $pass-shrink card widths ${shrink[*]} at rest $rest"
    check "$pass: the pane in use shrinks into its card" \
        jq -se --argjson r "$rest" '$r > 0 and (map(select(. > $r)) | length > 0)' < <(printf '%s\n' "${shrink[@]}")
    report "$pass-spread"
    if [[ $pairs_as_one == true ]]; then
        # §4: the pair is one entry, drawn as the display shows it, the card
        # carried to the left edge on the left, and named as the pair.
        check "$pass: the pair is one entry" context --arg m "$main" --arg n "$neighbour" \
            '[.applications[] | select(.windowId == $m or .windowId == $n) | .entry] | (length == 2 and .[0] == .[1] and .[0] != null)'
        check "$pass: the pair stands left pane first" context --arg m "$main" --arg n "$neighbour" \
            '(first(.applications[] | select(.windowId == $m)) | .spreadRect.x) < (first(.applications[] | select(.windowId == $n)) | .spreadRect.x)'
        check "$pass: the entry names both panes" context \
            '.cardStage.spreadEntry.bento and (.cardStage.spreadEntry.name | test(" and "))'
    else
        # [Spread] PairsAsOne=false: each pane is a card of its own, side by
        # side in the layout's order: the card carried to the left edge stands
        # just before its partner.
        check "$pass: each pane is a card of its own" context --arg m "$main" --arg n "$neighbour" \
            '[.applications[] | select((.windowId == $m or .windowId == $n) and .hasCard and .stackSize == 1)] | length == 2'
        check "$pass: the pair stands side by side, left pane first" context --arg m "$main" --arg n "$neighbour" \
            '(first(.applications[] | select(.windowId == $m)) | .entry) + 1 == (first(.applications[] | select(.windowId == $n)) | .entry)'
        check "$pass: the chosen card names its partner" context \
            '.cardStage.spreadEntry.bento and (.cardStage.spreadEntry.name | test(" · with "))'
    fi

    # A tap on the chosen pane's card opens the layout on it.
    read -r gx gy < <(kad workspaceContext | jq -r 'first(.applications[] | select(.selected and .spreadRect)) | .spreadRect
        | "\(.x + .width / 2 | floor) \(.y + .height / 2 | floor)"')
    logged=$(stat -c %s "$log")
    probe down "$touch" "$gx" "$gy"
    sleep .08
    probe up "$touch"
    sleep 2
    # Each pane grows from where its card was drawn, smaller than its place
    # in the layout, rather than appearing there at once. A narrow pane's card
    # can be wider than the pane, so it is the area that grows. Read from the
    # session log, frame by frame as Kadunce drew it: asked while the panes
    # grow, a machine drawing slowly may answer only once they stand.
    tail -c "+$((logged + 1))" "$log" | grep -aA8 'layout motion of .* ended' \
        >"$XDG_RUNTIME_DIR/growth" || true
    sed "s/^/state $pass-growth /" "$XDG_RUNTIME_DIR/growth"
    check "$pass: a pane grows from its card into the layout" grew "$XDG_RUNTIME_DIR/growth"
    set_speed 1
    report "$pass-opened"
    check "$pass: the tap opens the layout" context --arg m "$main" --arg n "$neighbour" \
        '.desktopStage.active and ([.applications[] | select((.windowId == $m or .windowId == $n) and .hasCard)] | length == 0)'

    if [[ $pass == closed ]]; then
        # The sleeping card closes while the layout is shown; the layout stays.
        client closeCompanion "Sleeper"
        sleep 1
        report "$pass-sleeper-closed"
        check "$pass: the layout stands once the sleeping card closes" context '.desktopStage.active'
        check "$pass: both panes are still on the display" context --arg m "$main" --arg n "$neighbour" \
            '[.applications[] | select((.windowId == $m or .windowId == $n) and (.minimized | not))] | length == 2'
    fi

    # The pane is dragged by its title bar to the top edge and let go.
    bounds=$(probe windowGeometry "$main")
    x=$(jq '.x+.width/2|floor' <<<"$bounds"); y=$(jq '.y+40|floor' <<<"$bounds")
    probe pointer "$x" "$y"
    client armMove
    probe down $((touch + 1)) "$x" "$y"
    sleep .15
    carry=$(kad nativeCarryState)
    echo "$pass: picked up $(jq -c '{carrying, inputBusy}' <<<"$carry")"
    check "$pass: Kadunce carries the pane" jq -e '.carrying' <<<"$carry"
    for step in 300 160 60 12 2; do probe motion $((touch + 1)) "$x" "$step"; sleep .1; done
    probe up $((touch + 1))
    # It grows from where it was let go into the Active place, rather than
    # vanishing under the finger and appearing there.
    settle=()
    for sample in {1..12}; do
        settle+=("$(kad nativeCarryState | jq -c 'select(.dropSettling) | {dropWindow, dropStarted, dropRect, dropTarget}')")
        sleep .02
    done
    printf '%s\n' "${settle[@]}" | grep . | sed "s/^/$pass: top /"
    check "$pass: the pane glides from where it was let go into the Active place" \
        jq -se --arg id "$main" 'map(select(.dropWindow == $id and .dropRect != .dropTarget)) | length > 0' \
        < <(printf '%s\n' "${settle[@]}" | grep .)
    sleep 1.2
    report "$pass-top"
    check "$pass: let go at the top edge, the pane is the Active card" \
        context --arg id "$main" '.cardStage.presentation == "active" and .cardStage.selectedCardId == $id'
    check "$pass: the layout is gone" context '(.desktopStage.active | not)'
    check "$pass: its partner is a card of its own" \
        context --arg id "$neighbour" 'first(.applications[] | select(.windowId == $id)) | .hasCard and .stackSize == 1'
    if [[ $pass == sleeper ]]; then
        check "$pass: the sleeping card is still a card, asleep" \
            context --arg id "$sleeper" 'first(.applications[] | select(.windowId == $id)) | .hasCard and .minimized'
    fi
    check "$pass: no ownership violations" context '(.ownershipViolations // []) | length == 0'

    test "$(probe releaseRuntime)" = true
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kwin4_effect_kadunce
    sleep .3
    probe contactDrop
    kill "$client_pid"; wait "$client_pid" 2>/dev/null
    sleep .3
done

if ((failures)); then echo "FAIL: spread bento top: $failures checks failed" >&2; exit 1; fi
echo 'PASS: a Bento pair opened from Spread gives up a pane dragged to the top edge as the Active card'
