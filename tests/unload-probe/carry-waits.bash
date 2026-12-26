# Waits for a scene that carries windows, for a machine of any speed: each asks
# what Kadunce and KWin report, where a fixed time would be too short on a slow
# one. The scene defines `probe` and `kad`.

# Waits `least` seconds, then until no window has moved and no card has changed
# hands for four looks in a row, or fifteen seconds have gone.
settled() {
    local least=${1:-0} was="" now still=0 until=$((SECONDS + 15))
    sleep "$least"
    while (( still < 3 && SECONDS < until )); do
        now=$(probe windowFacts | jq -c 'map([.id, .output, .x, .y, .width, .height, .hidden, .minimized])'
            kad workspaceContext | jq -c '[.cardStage.presentation, .cardStage.selectedCardId,
                [.displayContext.displays[] | [.name, .primary, .shows]],
                [.applications[] | [.windowId, .output, .hasCard, .pane, .paneStack, .stackId, .stackSize, .spreadRect]]]')
        if [[ -n $now && $now == "$was" ]]; then still=$((still + 1)); else still=0; fi
        was=$now
        sleep .12
    done
    (( still >= 3 )) || echo "state never settled"
}
# What the carry would do now, kept to read afterwards, once it answers the jq
# filter given, or as it stands after fifteen seconds.
carry_once() {
    local until=$((SECONDS + 15))
    while kad nativeCarryState >"$XDG_RUNTIME_DIR/carry"; do
        jq -e "$@" "$XDG_RUNTIME_DIR/carry" >/dev/null 2>&1 && return 0
        (( SECONDS < until )) || return 1
        sleep .05
    done
}
# How long a carried window rests on another before it joins it.
rest_to_join() { set_pause "$1"; sleep .5; }
# Sets that hold while Kadunce runs, until the session log says it was taken,
# for the reason set_gutter gives.
set_pause() {
    local log until
    log="$(dirname "$XDG_RUNTIME_DIR")/session.log"
    for _ in {1..5}; do
        kwriteconfig6 --notify --file kwinrc --group Effect-kadunce --key StackPauseMs "$1"
        until=$((SECONDS + 2))
        while (( SECONDS < until )); do
            [[ $(grep -ao 'stacking after [0-9]* ms' "$log" | tail -1) == "stacking after $1 ms" ]] && return 0
            sleep .05
        done
        kwriteconfig6 --file kwinrc --group Effect-kadunce --key StackPauseMs --delete
    done
    echo "the hold of $1 ms was never taken"
    return 1
}
