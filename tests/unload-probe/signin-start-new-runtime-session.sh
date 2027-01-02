#!/usr/bin/env bash
# signin-start-runtime with nothing remembered, the start page first.
SIGNIN_START=first SIGNIN_NEW=true exec bash "$(dirname "$0")/signin-start-runtime-session.sh"
