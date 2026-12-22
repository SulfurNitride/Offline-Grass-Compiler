#!/usr/bin/env bash
# Cross-build the Skyrim and New Vegas compilers for Windows x64 in the grass-oracle-builder
# image (clang-cl, lld-link and the MSVC CRT/SDK headers). zlib and lz4 come
# from vcpkg and link statically.
#
# Usage: scripts/build-compiler-windows.sh   -> build/windows/*.exe, build/fnv-windows/*.exe
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "${root}/build/vcpkg-cache" "${root}/build/vcpkg-offline-win"
docker run --rm -v "${root}:/work:Z" \
    -e VCPKG_DEFAULT_BINARY_CACHE=/work/build/vcpkg-cache \
    --entrypoint bash grass-oracle-builder -c '
set -euo pipefail
cd /tmp
"$VCPKG_ROOT/vcpkg" install zlib lz4 --classic \
    --triplet x64-windows-clang-linux --host-triplet x64-linux \
    --overlay-triplets=/work/cmake/triplets \
    --x-install-root=/work/build/vcpkg-offline-win >/dev/null
# The image pairs clang 18 with an MSVC STL that asks for clang 19.
flags="--target=x86_64-pc-windows-msvc"
for dir in crt/include sdk/include/ucrt sdk/include/um sdk/include/shared; do
    flags+=" /imsvc/usr/share/msvc/${dir}"
done
flags+=" /DWIN32 /D_WINDOWS /EHsc /D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH /D_CRT_SECURE_NO_WARNINGS"
configure() { cmake -S "/work/$1" -B "/work/build/$2" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake \
    -DVCPKG_APPLOCAL_DEPS=OFF -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets \
    -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux -DVCPKG_HOST_TRIPLET=x64-linux \
    -DVCPKG_INSTALLED_DIR=/work/build/vcpkg-offline-win -DVCPKG_MANIFEST_MODE=OFF \
    -DBUILD_TESTING=OFF "-DCMAKE_CXX_FLAGS=${flags}" >/dev/null; }
configure compiler windows
configure fnv/compiler fnv-windows
cmake --build /work/build/windows \
    --target offline_compile_plan offline_cgid_corpus_compare offline_cgid_inspect
cmake --build /work/build/fnv-windows --target fnv_grass_compiler fnv_grass_tests
chown -R "'"$(id -u):$(id -g)"'" /work/build/windows /work/build/fnv-windows /work/build/vcpkg-offline-win /work/build/vcpkg-cache
'
ls -la "${root}/build/windows/"*.exe "${root}/build/fnv-windows/"*.exe
