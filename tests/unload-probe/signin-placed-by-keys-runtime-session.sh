#!/usr/bin/env bash
# Meta+Shift+S stacks the app in use onto the one used before it.
set -uo pipefail
source "$(dirname "$0")/signin-placed-by.bash"
use Notes; use Mail; key 31
report stacked
opens_with Mail Notes
