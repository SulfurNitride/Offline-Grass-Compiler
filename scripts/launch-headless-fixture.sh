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
"${proton_bin}" run ./skse64_loader.exe &
proton_pid="$!"

cleanup()
{
    kill "${proton_pid}" >/dev/null 2>&1 || true
    wait "${proton_pid}" >/dev/null 2>&1 || true
}
trap cleanup EXIT INT TERM

wait "${proton_pid}"
status="$?"
trap - EXIT INT TERM
exit "${status}"
