#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_directory="${project_root}/build/offline"
generator="Unix Makefiles"
if command -v ninja >/dev/null 2>&1; then
    generator="Ninja"
fi

toolchain_arguments=()
if [[ -n "${VCPKG_ROOT:-}" && -f "${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" ]]; then
    toolchain_arguments+=(
        -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
    )
fi

cmake \
    -S "${project_root}/offline" \
    -B "${build_directory}" \
    -G "${generator}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON \
    "${toolchain_arguments[@]}"
cmake --build "${build_directory}" --parallel 4
ctest --test-dir "${build_directory}" --output-on-failure
