#!/usr/bin/env bash
# Builds GrassCache*.dll and GrassOracle*.dll (32-bit) into build/fnv and build/ob,
# in the image of the FNV Display Tweaks project: clang-cl, lld-link and the x86
# MSVC CRT and SDK.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
docker run --rm -v "${root}:/work:Z" --entrypoint bash fnv-display-tweaks-builder -c '
set -euo pipefail
unset CL _CL_ LINK
for game in fallout-nv:fnv oblivion:ob; do
    cmake --fresh -S /work/${game%:*} -B /work/build/${game#*:} -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE=/work/cmake/x86-clang-cl.cmake >/dev/null
    cmake --build /work/build/${game#*:}
done
chown -R '"$(id -u):$(id -g)"' /work/build/fnv /work/build/ob'
ls -la "${root}"/build/{fnv,ob}/*.dll
