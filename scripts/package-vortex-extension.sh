#!/usr/bin/env bash
# Package the Vortex extension for one game, with its compiler and what else that
# game needs. Vortex installs the zip by dropping it into the Extensions page.
#
# Usage: scripts/package-vortex-extension.sh skyrim|fallout-nv|oblivion [LINUX_FOLDER] [WINDOWS_FOLDER] [GAME_PLUGIN_DLL]
#   -> dist/OfflineGrassCompiler-Skyrim-VERSION-Vortex.zip -FalloutNV- or -Oblivion-
# The arguments are those of package-mo2-plugin.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
game="${1:-}"
linux="${2:-${root}/build/linux-release}"
windows="${3:-${root}/build/windows}"
case "${game}" in
    skyrim) label=Skyrim name="Skyrim Special Edition" program=offline_compile_plan ;;
    fallout-nv) label=FalloutNV name="Fallout New Vegas" program=fnv_grass_compiler plugin=fnv/GrassCacheFNV ;;
    oblivion) label=Oblivion name=Oblivion program=oblivion_grass_compiler plugin=ob/GrassCacheOB ;;
    *) echo "usage: $0 skyrim|fallout-nv|oblivion [LINUX_FOLDER] [WINDOWS_FOLDER] [GAME_PLUGIN_DLL]" >&2; exit 2 ;;
esac
version="$("${root}/scripts/version.sh" "${game}")"
stage="${root}/dist/vortex-${game}"
out="${root}/dist/OfflineGrassCompiler-${label}-${version}-Vortex.zip"
rm -rf "${stage}" "${out}" && mkdir -p "${stage}/bin"
cp "${root}"/vortex-extension/*.js "${root}/LICENSE" "${stage}/"
cp "${linux}/${program}" "${windows}/${program}.exe" "${stage}/bin/"
cp "${root}/third_party/meshoptimizer/LICENSE.md" "${stage}/LICENSE-meshoptimizer.md"
cp "${root}/third_party/rgbcx/LICENSE.md" "${stage}/LICENSE-rgbcx.md"
if [[ "${game}" != skyrim ]]; then
    mkdir "${stage}/files"
    cp "${4:-${root}/build/${plugin}.dll}" "${root}/${game}/plugin/${plugin#*/}.ini" "${stage}/files/"
fi
python3 - "${stage}" "${out}" "${game}" "${name}" "${version}" <<'PY'
import json, os, sys, zipfile
stage, target, game, name, version = sys.argv[1:]
def write(file, value):
    with open(os.path.join(stage, file), "w", encoding="utf-8", newline="\n") as out:
        json.dump(value, out, indent=2)
        out.write("\n")
write("game.json", {"game": game})
write("info.json", {
    "name": f"Offline Grass Compiler ({name})",
    "id": f"offline-grass-compiler-{game}",
    "author": "SulfurNitride",
    "version": version,
    "description": f"Builds grass for {name} from your mods, in seconds and without launching the game.",
})
# info.json and index.js have to be at the top of the archive.
with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
    for folder, _, files in sorted(os.walk(stage)):
        for file in sorted(files):
            path = os.path.join(folder, file)
            archive.write(path, os.path.relpath(path, stage))
PY
ls -la "${out}"
