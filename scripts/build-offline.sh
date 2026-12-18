#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${project_root}/build/offline-native"
cmake_tool="${OGC_CMAKE_COMMAND:-cmake}"
jobs=4
host_tests=0

usage() {
    cat <<'USAGE'
Build and test the standalone offline compiler (no game inputs required).

Usage: scripts/build-offline.sh [options] [-- CMake configure options...]
  --build-dir PATH  Use a separate build tree (default: build/offline-native)
  --cmake PATH      CMake executable (or set OGC_CMAKE_COMMAND)
  --jobs N          Build/test concurrency, from 1 through 4 (default: 4)
  --host-tests      Also run the inert namespace tests for the pinned host
  --help           Show this help

The default suite excludes the pinned-host CTest label. The optional host
tests require the reviewed Bubblewrap identity and execute synthetic children
inside a namespace. User-manager transport and game launch are separate tools.
Additional CMake options may supply an explicit dependency prefix, for example:
  -- -DCMAKE_PREFIX_PATH=/path/to/zydis/install
An available VCPKG_ROOT toolchain is used as before; explicit CMake options
can override it. A fresh build prefers Ninja when available.
USAGE
}

configure_args=()
while (($#)); do
    case "$1" in
        --help)
            usage
            exit 0
            ;;
        --host-tests)
            host_tests=1
            shift
            ;;
        --build-dir|--cmake|--jobs)
            if (($# < 2)) || [[ -z "$2" ]]; then
                echo "Missing value for $1" >&2
                exit 2
            fi
            case "$1" in
                --build-dir) build_dir="$2" ;;
                --cmake) cmake_tool="$2" ;;
                --jobs) jobs="$2" ;;
            esac
            shift 2
            ;;
        --)
            shift
            configure_args=("$@")
            break
            ;;
        *)
            echo "Unknown option: $1 (see --help)" >&2
            exit 2
            ;;
    esac
done

if [[ ! "$jobs" =~ ^[1-4]$ ]]; then
    echo "--jobs must be an integer from 1 through 4" >&2
    exit 2
fi

if ! cmake_path="$(command -v -- "$cmake_tool")"; then
    echo "CMake was not found. Install CMake 3.24+ or pass --cmake /path/to/cmake." >&2
    exit 2
fi
ctest_path="$(dirname -- "$cmake_path")/ctest"
if [[ ! -x "$ctest_path" ]]; then
    echo "The matching CTest executable was not found beside $cmake_path." >&2
    exit 2
fi

generator_args=()
explicit_generator=0
for configure_arg in "${configure_args[@]}"; do
    if [[ "$configure_arg" == -G* ]]; then
        explicit_generator=1
    fi
done
if ((explicit_generator == 0)) &&
    [[ ! -f "$build_dir/CMakeCache.txt" && -z "${CMAKE_GENERATOR:-}" ]] &&
    command -v ninja >/dev/null 2>&1; then
    generator_args=(-G Ninja)
fi
toolchain_args=()
if [[ -n "${VCPKG_ROOT:-}" && -f "${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" ]]; then
    toolchain_args=(-DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
fi

"$cmake_path" -S "${project_root}/offline" -B "$build_dir" \
    "${generator_args[@]}" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
    "${toolchain_args[@]}" "${configure_args[@]}"
"$cmake_path" --build "$build_dir" --parallel "$jobs"

test_args=(--test-dir "$build_dir" --output-on-failure --no-tests=error --parallel "$jobs")
if ((host_tests == 0)); then
    echo "Running portable offline tests; pinned-host namespace tests are excluded."
    test_args+=(-LE pinned-host)
fi
"$ctest_path" "${test_args[@]}"
