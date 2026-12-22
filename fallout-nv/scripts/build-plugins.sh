#!/usr/bin/env bash
# Builds GrassCacheFNV.dll and GrassOracleFNV.dll (32-bit) into build/fnv, in
# the image of the FNV Display Tweaks project: clang-cl, lld-link and the x86
# MSVC CRT and SDK.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
docker run --rm -v "${root}:/work:Z" --entrypoint bash fnv-display-tweaks-builder -c '
set -euo pipefail
unset CL _CL_ LINK
cmake -S /work/fallout-nv -B /work/build/fnv -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/work/fallout-nv/cmake/x86-clang-cl.cmake >/dev/null
cmake --build /work/build/fnv
chown -R '"$(id -u):$(id -g)"' /work/build/fnv'
