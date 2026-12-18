#!/usr/bin/env bash
# Build the release Linux x64 binaries in the grass-oracle-builder image
# (Ubuntu 24.04, g++ 13). zlib and lz4 come from vcpkg and link statically, as
# do OpenSSL libcrypto, libstdc++ and libgcc; the result needs glibc 2.38 or newer.
#
# Usage: scripts/build-offline-linux.sh   -> build/offline-linux-release/*
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "${root}/build/vcpkg-cache" "${root}/build/vcpkg-offline-linux"
docker run --rm -v "${root}:/work:Z" \
    -e VCPKG_DEFAULT_BINARY_CACHE=/work/build/vcpkg-cache \
    --entrypoint bash grass-oracle-builder -c '
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq >/dev/null && apt-get install -y -qq libssl-dev >/dev/null
cd /tmp
"$VCPKG_ROOT/vcpkg" install zlib lz4 --classic --triplet x64-linux \
    --x-install-root=/work/build/vcpkg-offline-linux >/dev/null
rm -rf /tmp/lb
cmake -S /work/offline -B /tmp/lb -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=g++ -DBUILD_TESTING=OFF \
    -DCMAKE_PREFIX_PATH=/work/build/vcpkg-offline-linux/x64-linux \
    -DOPENSSL_USE_STATIC_LIBS=TRUE \
    "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" >/dev/null
cmake --build /tmp/lb \
    --target offline_compile_plan offline_cgid_corpus_compare offline_cgid_inspect
mkdir -p /work/build/offline-linux-release
cp /tmp/lb/offline_compile_plan /tmp/lb/offline_cgid_corpus_compare \
    /tmp/lb/offline_cgid_inspect /work/build/offline-linux-release/
chown -R "'"$(id -u):$(id -g)"'" /work/build/offline-linux-release \
    /work/build/vcpkg-offline-linux /work/build/vcpkg-cache
'
ls -la "${root}/build/offline-linux-release/"
