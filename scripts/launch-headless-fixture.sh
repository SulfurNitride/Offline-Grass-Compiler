#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" != 3 ]]; then
    echo "usage: launch-headless-fixture.sh PROTON GAME-DIRECTORY ORACLE-LOG" >&2
    exit 2
fi

proton_bin="$1"
game_directory="$2"
oracle_log="$3"

cd "${game_directory}"
# Lifecycle ownership belongs to the isolated runner's pidfd scanner.  This
# helper is intentionally a pure launch boundary: no numeric-PID signal or
# implicit trap may race the exact-prefix cleanup state machine.
exec "${proton_bin}" run ./skse64_loader.exe
