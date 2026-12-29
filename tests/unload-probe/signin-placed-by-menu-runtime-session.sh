#!/usr/bin/env bash
# An app is sent to another workspace from its window menu, and one made to fill its display.
set -uo pipefail
# One waits on a workspace never shown, and goes home there.
before_sign_in() { add_workspace; stood[Terminal]=$second; }
source "$(dirname "$0")/signin-placed-by.bash"
python3 "$(dirname "$0")/menu-do.py" "$(id Mail)" toWorkspace "$second"; sleep 1.5
python3 "$(dirname "$0")/menu-do.py" "$(id Notes)" maximize; sleep 1.5
check "it is on the other workspace" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Mail")) | .desktops | join(",")')" "$second"
opens_with Mail Notes
