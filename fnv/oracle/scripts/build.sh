#!/usr/bin/env bash
# Builds GrassOracleFNV.dll (32-bit) in the image of the FNV Display Tweaks
# project: clang-cl, lld-link and the x86 MSVC CRT and SDK.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
root="$(cd "${here}/../.." && pwd)"
docker run --rm -v "${root}:/work:Z" --entrypoint bash fnv-display-tweaks-builder -c '
set -euo pipefail
unset CL _CL_ LINK
cmake -S /work/fnv/oracle -B /work/build/fnv-oracle -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/work/fnv/oracle/cmake/x86-clang-cl.cmake >/dev/null
cmake --build /work/build/fnv-oracle
chown -R '"$(id -u):$(id -g)"' /work/build/fnv-oracle'
