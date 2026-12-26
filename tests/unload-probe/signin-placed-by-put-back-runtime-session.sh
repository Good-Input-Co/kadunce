#!/usr/bin/env bash
# A saved layout put back leaves its apps as they were: they go home as the lid opens.
set -uo pipefail
before_sign_in() {
    add_workspace
    mkdir -p "$XDG_DATA_HOME/applications"
    for app in Chat Terminal Mail Notes Browser; do printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true\n' "$app" >"$XDG_DATA_HOME/applications/$app.desktop"; done
}
source "$(dirname "$0")/signin-placed-by.bash"
calls() { python3 "$(dirname "$0")/layout-calls.py" "$@"; }
over() { gdbus call --session -d org.kde.KWin -o /Kadunce -m co.goodinput.Kadunce.layoutBroughtOver; }
calls read | jq -c '[.[] | select(.apps | index("Mail"))]' >"$XDG_RUNTIME_DIR/layout.json"; cat "$XDG_RUNTIME_DIR/layout.json"
show "$second"
calls open "$XDG_RUNTIME_DIR/layout.json" >/dev/null
for _ in {1..25}; do sleep .3; over | grep -q token && break; done; sleep 2
check "the layout brought it over" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Mail")) | .desktops | join(",")')" "$second"
kad putBackBroughtOver "$(over | grep -o "'token': <'[^']*" | sed "s/.*'//")"; sleep 2
check "put back, it is where it was" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Mail")) | .desktops | join(",")')" "$desktop"
show "$desktop"
opens_with
