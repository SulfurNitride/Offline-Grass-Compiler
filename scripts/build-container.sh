#!/usr/bin/env bash
# Make the grass-oracle-builder image (clang-cl, the MSVC headers and vcpkg),
# which every container build here uses. Needed once.
set -euo pipefail

engine=docker
command -v docker >/dev/null 2>&1 || engine=podman
command -v "${engine}" >/dev/null 2>&1 || { echo "Docker or Podman is required." >&2; exit 1; }

root="$(cd "$(dirname "$0")/.." && pwd)"
"${engine}" build -t grass-oracle-builder -f "${root}/Containerfile" "${root}"
