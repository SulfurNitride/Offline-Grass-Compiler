#!/usr/bin/env bash
# Print the version of a game's compiler, which its release tag repeats.
# Usage: scripts/version.sh skyrim|fallout-nv|oblivion
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
case "${1:-}" in
    skyrim) file=skyrim/CMakeLists.txt ;;
    fallout-nv) file=fallout-nv/compiler/CMakeLists.txt ;;
    oblivion) file=oblivion/compiler/CMakeLists.txt ;;
    *) echo "usage: $0 skyrim|fallout-nv|oblivion" >&2; exit 2 ;;
esac
sed -nE 's/^project\(.* VERSION ([0-9.]+) .*/\1/p' "${root}/${file}"
