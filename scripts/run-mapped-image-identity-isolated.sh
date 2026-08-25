#!/usr/bin/env bash
set -euo pipefail
umask 077

# Dedicated entry point for the synthetic, Skyrim-free mapped-image probe.
# The Python runner creates the fresh owner-only roots and authenticated
# transient service; this wrapper does not accept or construct game paths.
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec python3 "${project_root}/tools/run_mapped_image_identity.py" "$@"
