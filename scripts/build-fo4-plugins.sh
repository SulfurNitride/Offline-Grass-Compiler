#!/usr/bin/env bash
# Builds GrassCacheFO4.dll and GrassOracleFO4.dll into build/fo4, in the image of the Skyrim recorder
# (scripts/build-container.sh makes it).
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
docker run --rm -v "${root}:/work:Z" --entrypoint bash grass-oracle-builder -c '
set -euo pipefail
unset CL _CL_ LINK
cmake --fresh -S /work/fallout4 -B /work/build/fo4 -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake >/dev/null
cmake --build /work/build/fo4
chown -R '"$(id -u):$(id -g)"' /work/build/fo4'
ls -la "${root}"/build/fo4/*.dll
