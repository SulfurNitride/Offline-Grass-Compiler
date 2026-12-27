#!/usr/bin/env bash
# Package the MO2 plugin for one game: its compilers for Linux and Windows, and
# what else only that game needs. Unzip into MO2's plugins/. The packages of
# two games can be unzipped into the same folder.
#
# Usage: scripts/package-mo2-plugin.sh skyrim|fallout-nv|oblivion|fallout4 [LINUX_FOLDER] [WINDOWS_FOLDER] [GAME_PLUGIN_DLL]
#   -> dist/OfflineGrassCompiler-Skyrim-VERSION-MO2.zip, -FalloutNV-, -Oblivion- or -Fallout4-
# The folders hold the compilers (default: build/linux-release, build/windows);
# the DLL is the game's (default: build/fnv/GrassCacheFNV.dll, build/ob/GrassCacheOB.dll).
# Fallout 4's window makes only the distant view, which needs none.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
game="${1:-}"
linux="${2:-${root}/build/linux-release}"
windows="${3:-${root}/build/windows}"
case "${game}" in
    skyrim) label=Skyrim program=offline_compile_plan ;;
    fallout-nv) label=FalloutNV program=fnv_grass_compiler files=new_vegas_files plugin=fnv/GrassCacheFNV ;;
    oblivion) label=Oblivion program=oblivion_grass_compiler files=oblivion_files plugin=ob/GrassCacheOB ;;
    fallout4) label=Fallout4 program=fo4_grass_compiler files= ;;
    *) echo "usage: $0 skyrim|fallout-nv|oblivion|fallout4 [LINUX_FOLDER] [WINDOWS_FOLDER] [GAME_PLUGIN_DLL]" >&2; exit 2 ;;
esac
version="$("${root}/scripts/version.sh" "${game}")"
stage="${root}/dist/${game}"
out="${root}/dist/OfflineGrassCompiler-${label}-${version}-MO2.zip"
rm -rf "${stage}" && mkdir -p "${stage}/offline_grass_compiler/bin"
cp "${root}"/mo2-plugin/offline_grass_compiler/*.py "${stage}/offline_grass_compiler/"
cp "${linux}/${program}" "${windows}/${program}.exe" "${stage}/offline_grass_compiler/bin/"
if [[ -n "${files:-}" ]]; then
    mkdir "${stage}/offline_grass_compiler/${files}"
    cp "${4:-${root}/build/${plugin}.dll}" "${root}/${game}/plugin/${plugin#*/}.ini" \
        "${stage}/offline_grass_compiler/${files}/"
fi

if [[ "${game}" == skyrim ]]; then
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
fi
chmod +x "${stage}/offline_grass_compiler/bin/"*
cp "${root}/LICENSE" "${stage}/offline_grass_compiler/"
cp "${root}/third_party/meshoptimizer/LICENSE.md" "${stage}/offline_grass_compiler/LICENSE-meshoptimizer.md"
cp "${root}/third_party/rgbcx/LICENSE.md" "${stage}/offline_grass_compiler/LICENSE-rgbcx.md"
[[ "${game}" != fallout4 ]] || cp "${root}/third_party/bcdec/"LICENSE* "${stage}/offline_grass_compiler/LICENSE-bcdec"
rm -f "${out}"
# zip keeps the Linux compiler's executable bit.
python3 - "${stage}" "${out}" <<'PY'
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
ls -la "${out}"
