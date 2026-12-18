#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" != 4 ]]; then
    echo "usage: launch-headless-fixture.sh PROFILE-ATTESTOR PROFILE-SHA256 GAME-DIRECTORY ORACLE-LOG" >&2
    exit 2
fi

profile_attestor="$1"
profile_attestor_sha256="$2"
game_directory="$3"
oracle_log="$4"

cd "${game_directory}"
# Lifecycle ownership belongs to the isolated runner's pidfd scanner.  This
# helper is intentionally a pure launch boundary: no numeric-PID signal or
# implicit trap may race the exact-prefix cleanup state machine.
# Load the pinned attestor through the same bounded O_NOFOLLOW source loader as
# prelaunch setup and registry transport.  The pathname is never executed;
# its bytes are read, hashed, and closed before compilation.  Keep the loader
# protocol deliberately silent so raw Proton/fixture output cannot become a
# durable launcher diagnostic.
exec python3 - "${profile_attestor}" "${profile_attestor_sha256}" <<'PY'
import hashlib
import os
import stat
import sys

MAX_BYTES = 4 * 1024 * 1024
MAX_ARGC = 64
MAX_ARG_BYTES = 4096
MAX_TOTAL_ARG_BYTES = 65536
path = sys.argv[1]
expected = sys.argv[2]
arguments = ["run", "./skse64_loader.exe"]
if (not os.path.isabs(path) or os.path.realpath(path) != path or
        len(expected) != 64 or any(c not in "0123456789abcdef" for c in expected) or
        len(arguments) > MAX_ARGC or
        any(len(item.encode("utf-8")) > MAX_ARG_BYTES for item in arguments) or
        sum(len(item.encode("utf-8")) for item in arguments) > MAX_TOTAL_ARG_BYTES):
    raise SystemExit(125)
try:
    path_before = os.lstat(path)
except OSError:
    raise SystemExit(125)
if (stat.S_ISLNK(path_before.st_mode) or not stat.S_ISREG(path_before.st_mode) or
        path_before.st_size < 1 or path_before.st_size > MAX_BYTES):
    raise SystemExit(125)
fd = -1
chunks = []
try:
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError:
        raise SystemExit(125)
    before = os.fstat(fd)
    if (before.st_dev, before.st_ino, before.st_mode, before.st_size) != (
            path_before.st_dev, path_before.st_ino, path_before.st_mode,
            path_before.st_size):
        raise SystemExit(125)
    digest = hashlib.sha256()
    remaining = before.st_size
    while remaining:
        chunk = os.read(fd, min(65536, remaining))
        if not chunk:
            raise SystemExit(125)
        digest.update(chunk)
        chunks.append(chunk)
        remaining -= len(chunk)
    after = os.fstat(fd)
    path_after = os.lstat(path)
    if (digest.hexdigest() != expected or
            (after.st_dev, after.st_ino, after.st_mode, after.st_size) != (
                before.st_dev, before.st_ino, before.st_mode, before.st_size) or
            stat.S_ISLNK(path_after.st_mode) or
            (path_after.st_dev, path_after.st_ino, path_after.st_mode,
             path_after.st_size) != (before.st_dev, before.st_ino,
                                     before.st_mode, before.st_size)):
        raise SystemExit(125)
finally:
    if fd >= 0:
        os.close(fd)
namespace = {"__name__": "__main__", "__file__": path}
sys.argv = [path, *arguments]
try:
    code = compile(b"".join(chunks), path, "exec")
except (SyntaxError, ValueError, TypeError):
    raise SystemExit(125)
exec(code, namespace)
PY
