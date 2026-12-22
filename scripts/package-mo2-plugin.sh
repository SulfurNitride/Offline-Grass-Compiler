#!/usr/bin/env bash
# Package the MO2 plugin with the Linux and Windows compilers of both games
# and the New Vegas game plugin (fnv/scripts/build-plugins.sh):
#   dist/OfflineGrassCompiler-MO2.zip -> offline_grass_compiler/ (unzip into MO2's plugins/)
# Usage: scripts/package-mo2-plugin.sh [LINUX_COMPILER] [WINDOWS_COMPILER]
# The New Vegas compilers are the ones the release build scripts made.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
linux="${1:-${root}/build/linux-release/offline_compile_plan}"
windows="${2:-${root}/build/windows/offline_compile_plan.exe}"
stage="${root}/dist/mo2-plugin"
rm -rf "${stage}" && mkdir -p "${stage}/offline_grass_compiler/bin"
cp "${root}"/mo2-plugin/offline_grass_compiler/*.py "${stage}/offline_grass_compiler/"
for compiler in "${linux}" "${windows}" "${root}/build/linux-release/fnv_grass_compiler" \
        "${root}/build/fnv-windows/fnv_grass_compiler.exe"; do
    if [[ -f "${compiler}" ]]; then
        cp "${compiler}" "${stage}/offline_grass_compiler/bin/"
    else
        echo "warning: compiler not found, not bundled: ${compiler}" >&2
    fi
done
mkdir "${stage}/offline_grass_compiler/new_vegas_files"
cp "${root}/build/fnv/GrassCacheFNV.dll" "${root}/fnv/plugin/GrassCacheFNV.ini" \
    "${stage}/offline_grass_compiler/new_vegas_files/"
# The BSA packer: bsa-ba2-tool (MIT), the command-line builds of its pinned
# release, checked against these hashes from the release's SHA256SUMS.
bsa_tag="0.0.4"
bsa_url="https://github.com/SulfurNitride/Rust-BSA-BA2-Handler/releases/download/${bsa_tag}"
bsa_cache="${root}/build/bsa-ba2-tool-${bsa_tag}"
mkdir -p "${bsa_cache}"
while read -r hash asset; do
    if [[ ! -f "${bsa_cache}/${asset}" ]]; then
        curl -fsSL -o "${bsa_cache}/${asset}.part" "${bsa_url}/${asset}"
        mv "${bsa_cache}/${asset}.part" "${bsa_cache}/${asset}"
    fi
    echo "${hash}  ${bsa_cache}/${asset}" | sha256sum -c --quiet - || {
        echo "error: ${asset} does not match its pinned hash" >&2; exit 1; }
done <<'HASHES'
c25a2bebf478364fe4ca1a493473a6508a73feb73876764635dddd036c7bf14c bsa-ba2-tool-cli-linux-x86_64.tar.gz
719a0e8243e1de37d536be891b458b29b84e6606e3c9e8f91bda04650504482f bsa-ba2-tool-cli-windows-x86_64.zip
HASHES
tar -xzf "${bsa_cache}/bsa-ba2-tool-cli-linux-x86_64.tar.gz" -C "${stage}/offline_grass_compiler/bin" \
    --wildcards --no-anchored bsa-ba2-tool
python3 - "${bsa_cache}/bsa-ba2-tool-cli-windows-x86_64.zip" "${stage}/offline_grass_compiler" <<'PY'
import os, sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as archive:
    for name in archive.namelist():
        base = os.path.basename(name)
        target = {"bsa-ba2-tool.exe": "bin/bsa-ba2-tool.exe",
                  "LICENSE": "LICENSE-bsa-ba2-tool"}.get(base)
        if target:
            with open(os.path.join(sys.argv[2], target), "wb") as out:
                out.write(archive.read(name))
PY
find "${stage}/offline_grass_compiler/bin" -mindepth 2 -name bsa-ba2-tool -exec mv {} "${stage}/offline_grass_compiler/bin/" \;
find "${stage}/offline_grass_compiler/bin" -mindepth 1 -type d -exec rm -rf {} +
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
