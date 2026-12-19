#!/usr/bin/env bash
# Package the MO2 plugin with both compiler builds:
#   dist/OfflineGrassCompiler-MO2.zip -> offline_grass_compiler/ (unzip into MO2's plugins/)
# Usage: scripts/package-mo2-plugin.sh [LINUX_COMPILER] [WINDOWS_COMPILER]
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
linux="${1:-${root}/build/offline-sep12/offline_compile_plan}"
windows="${2:-${root}/build/offline-win/offline_compile_plan.exe}"
stage="${root}/dist/mo2-plugin"
rm -rf "${stage}" && mkdir -p "${stage}/offline_grass_compiler/bin"
cp "${root}"/mo2-plugin/offline_grass_compiler/*.py "${stage}/offline_grass_compiler/"
for compiler in "${linux}" "${windows}"; do
    if [[ -f "${compiler}" ]]; then
        cp "${compiler}" "${stage}/offline_grass_compiler/bin/"
    else
        echo "warning: compiler not found, not bundled: ${compiler}" >&2
    fi
done
chmod +x "${stage}/offline_grass_compiler/bin/"* 2>/dev/null || true
cp "${root}/LICENSE" "${stage}/offline_grass_compiler/"
rm -f "${root}/dist/OfflineGrassCompiler-MO2.zip"
# zip keeps the Linux compiler's executable bit.
python3 - "${stage}" "${root}/dist/OfflineGrassCompiler-MO2.zip" <<'PY'
import os, sys, zipfile
stage, target = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
    for folder, _, files in os.walk(os.path.join(stage, "offline_grass_compiler")):
        for name in sorted(files):
            path = os.path.join(folder, name)
            info = zipfile.ZipInfo.from_file(path, os.path.relpath(path, stage))
            info.compress_type = zipfile.ZIP_DEFLATED
            with open(path, "rb") as handle:
                archive.writestr(info, handle.read())
PY
ls -la "${root}/dist/OfflineGrassCompiler-MO2.zip"
