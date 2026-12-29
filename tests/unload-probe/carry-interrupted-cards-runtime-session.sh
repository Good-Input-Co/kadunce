#!/usr/bin/env bash
# What carry-interrupted checks, with the Board off and cards on both displays.
KADUNCE_CARRY_KIND=cards exec bash "$(dirname "${BASH_SOURCE[0]}")/carry-interrupted-runtime-session.sh"
