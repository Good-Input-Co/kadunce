#!/usr/bin/env bash
# The same, with an application on Plasma's list that never opens.
export KADUNCE_NEVER_OPENS=1
source "$(dirname "$0")/signin-restores-runtime-session.sh"
