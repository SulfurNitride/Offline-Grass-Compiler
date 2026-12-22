#!/usr/bin/env bash
# Build the GrassOracle SKSE plugin (Skyrim 1.6.1170) -> dist/GrassOracle-*.zip
#
# Usage: research/oracle/build.sh
# Outside the builder image it starts itself there; run
# scripts/build-container.sh once first to make the image.
set -euo pipefail

if [[ ! -d /work/research/oracle ]]; then
    root="$(cd "$(dirname "$0")/../.." && pwd)"
    exec docker run --rm -v "${root}:/work:Z" \
        -v "${root}/.cache/vcpkg:/root/.cache/vcpkg:Z" \
        -v skyrim-preloader-vcpkg-cache:/vcpkg-cache \
        --entrypoint /work/research/oracle/build.sh grass-oracle-builder
fi

export VCPKG_MAX_CONCURRENCY=4
export CMAKE_BUILD_PARALLEL_LEVEL=4

build_dir="${OGC_BUILD_DIR:-/work/build/oracle}"
dist_dir="${OGC_DIST_DIR:-/work/dist}"
vcpkg_installed_dir="${OGC_VCPKG_INSTALLED_DIR:-/work/build/vcpkg_installed}"
project_version="0.3.77"
# The image pairs clang 18 with an MSVC STL that asks for clang 19.
export CXXFLAGS="${CXXFLAGS:-} /D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH"

cmake \
    -S /work/research/oracle \
    -B "${build_dir}" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake \
    -DVCPKG_APPLOCAL_DEPS=OFF \
    -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets \
    -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux \
    -DVCPKG_HOST_TRIPLET=x64-linux \
    -DVCPKG_INSTALLED_DIR="${vcpkg_installed_dir}" \
    -DVCPKG_MANIFEST_INSTALL=OFF \
    -DBUILD_TESTING=OFF

cmake --build "${build_dir}" --target package_mod --parallel 4

mkdir -p "${dist_dir}"
cmake -E copy_if_different \
    "${build_dir}/GrassOracle-${project_version}.zip" \
    "${dist_dir}/GrassOracle-${project_version}.zip"

echo "Built ${dist_dir}/GrassOracle-${project_version}.zip"
