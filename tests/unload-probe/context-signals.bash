# Counts the workspace context signals sent while "$@" runs and for a short
# while after. Sourced by the scenes that check an announcement.
signals_during() {
    local log; log=$(mktemp)
    dbus-monitor --session "type='signal',interface='co.goodinput.Kadunce',member='workspaceContextChanged'" >"$log" 2>/dev/null &
    local monitor=$!
    # The bus takes the listener's name away as it starts to listen; anything
    # announced before that is missed.
    for _ in {1..50}; do grep -q 'member=NameLost' "$log" && break; sleep .1; done
    "$@"
    sleep .4
    for _ in {1..20}; do grep -q 'member=workspaceContextChanged' "$log" && break; sleep .1; done
    kill "$monitor" 2>/dev/null; wait "$monitor" 2>/dev/null
    grep -c 'member=workspaceContextChanged' "$log"
    rm -f "$log"
}
