#!/usr/bin/env bash
# What Kadunce and KWin move themselves is placed by nobody: an app whose
# workspace is removed goes to another, and still goes home as the lid opens.
set -uo pipefail
before_sign_in() { add_workspace; stood[Mail]=$second; }
source "$(dirname "$0")/signin-placed-by.bash"
check "one is on the second workspace" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Mail")) | .desktops | join(",")')" "$second"
qdbus6 "${desks[@]}" org.kde.KWin.VirtualDesktopManager.removeDesktop "$second"; sleep 1.5
check "removed, it is on the first" is "$(probe windowFacts | jq -r 'first(.[] | select(.caption == "Mail")) | .desktops | join(",")')" "$desktop"
opens_with
