#!/usr/bin/env bash
# Runs a command on a screen of its own that is not shown: a second KWin, with the real
# graphics card. A game there takes neither focus, keyboard nor mouse.
#
# Usage: scripts/hidden-screen.sh COMMAND [ARGUMENT...]      SIZE=1920x1080 for the screen
set -uo pipefail
size="${SIZE:-1920x1080}"
work="$(mktemp -d "${XDG_RUNTIME_DIR:?}/ogc-hidden.XXXXXX")"
trap 'rm -rf "${work:?}"' EXIT
{
    echo '#!/usr/bin/env bash'
    printf 'cd %q\n' "${PWD}"
    printf '%q ' "$@"
    printf '>%q 2>&1\necho $? >%q\n' "${work}/output" "${work}/status"
} >"${work}/run"
chmod +x "${work}/run"
: >"${work}/output"
tail -n +1 -f "${work}/output" &
OGC_HIDDEN=1 dbus-run-session -- kwin_wayland --virtual --width "${size%x*}" --height "${size#*x}" \
    --xwayland --socket "ogc-hidden-$$" --no-lockscreen --no-global-shortcuts \
    --exit-with-session "${work}/run" >"${work}/kwin" 2>&1
sleep 0.2
kill %1
[[ -s "${work}/status" ]] || { echo "the hidden screen did not start:"; tail -5 "${work}/kwin"; exit 1; }
exit "$(<"${work}/status")"
