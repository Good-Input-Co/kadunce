#!/usr/bin/env bash
# As signin-placed-by-keys, with cards in place of Boards.
SIGNIN_BOARDS=false
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Notes; use Mail; key 31
check "they are one Stack" is "$(kad workspaceContext | jq '[.applications[] | select(.stackSize == 2)] | length')" 2
opens_with Mail Notes
