#!/usr/bin/env bash
set -euo pipefail

export VCPKG_MAX_CONCURRENCY=4
export CMAKE_BUILD_PARALLEL_LEVEL=4

cmake \
    -S /work \
    -B /work/build \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake \
    -DVCPKG_APPLOCAL_DEPS=OFF \
    -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets \
    -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux \
    -DVCPKG_HOST_TRIPLET=x64-linux \
    -DBUILD_TESTING=OFF

cmake --build /work/build --target package_mod --parallel 4

mkdir -p /work/dist
cmake -E copy_if_different \
    /work/build/GrassOracle-0.3.65.zip \
    /work/dist/GrassOracle-0.3.65.zip

echo "Built /work/dist/GrassOracle-0.3.65.zip"
