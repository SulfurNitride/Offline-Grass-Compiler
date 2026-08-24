#!/usr/bin/env bash
set -euo pipefail
umask 077

if [[ "$#" != 2 ]]; then
    echo "usage: run-oracle-large-ref-merge-isolated.sh CAPTURE-DIRECTORY stock|a|b" >&2
    exit 2
fi
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "${project_root}/scripts/observer-process-lifecycle.sh"
case "$2" in
    stock) case_id=stock-solitude; default_worldspace=00037EDF ;;
    a|b) case_id="fixture-order-${2}"; default_worldspace=02000800 ;;
    *) echo "unsupported order: $2" >&2; exit 2 ;;
esac
source_game="${project_root}/Skyrim Special Edition"
runtime_private="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
captures_root="$(realpath -e -- "${project_root}/captures/private" 2>/dev/null || true)"
plugin_source="${GRASS_ORACLE_PLUGIN_SOURCE:-${project_root}/build/GrassOracle.dll}"
proton_root="${PROTON_ROOT:-/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0}"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
gamescope_bin="$(command -v gamescope || true)"
launcher="${project_root}/scripts/launch-headless-fixture.sh"
fixture_validator="${OGC_FIXTURE_VALIDATOR:-${project_root}/build/offline/offline_large_reference_fixture_parser_tests}"
admission_validator="${OGC_LARGE_REF_ADMISSION_VALIDATOR:-${project_root}/tools/validate_large_ref_admission.py}"
address_source="${GRASS_ORACLE_ADDRESS_LIBRARY_SOURCE:-${runtime_private}/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin}"
config_ini="${project_root}/config/test/Skyrim.ini"
config_prefs="${project_root}/config/test/SkyrimPrefs.ini"
case "$1" in /*) capture_candidate="$1" ;; *) capture_candidate="${PWD}/$1" ;; esac
capture_parent="$(realpath -e -- "$(dirname -- "${capture_candidate}")" 2>/dev/null || true)"
capture_leaf="$(basename -- "${capture_candidate}")"
if [[ -z "${captures_root}" || "${capture_parent}" != "${captures_root}" ||
    -z "${capture_leaf}" || "${capture_leaf}" == "." || "${capture_leaf}" == ".." ||
    "${capture_leaf}" == */* || -e "${capture_candidate}" || -L "${capture_candidate}" ]]; then
    echo "capture directory must be a new direct child of captures/private" >&2
    exit 1
fi
if [[ ! -d "${runtime_private}" || -L "${runtime_private}" ]]; then
    echo "runtime/private must be a real directory" >&2
    exit 1
fi
for required in "${source_game}/SkyrimSE.exe" "${source_game}/skse64_loader.exe" \
    "${plugin_source}" "${address_source}" "${proton_bin}" "${wineserver_bin}" \
    "${gamescope_bin}" "${launcher}" "${fixture_validator}" "${admission_validator}" \
    "${config_ini}" "${config_prefs}"; do
    if [[ -z "${required}" || ! -f "${required}" || -L "${required}" ]]; then
        echo "required immutable input is missing or symlinked: ${required}" >&2
        exit 1
    fi
done
address_source="$(realpath -e -- "${address_source}" 2>/dev/null || true)"
if [[ -z "${address_source}" || "${address_source}" != "${runtime_private}/"* ]]; then
    echo "Address Library must remain a real file under runtime/private" >&2
    exit 1
fi
mkdir -m 700 -- "${capture_candidate}"
capture_directory="$(realpath -e -- "${capture_candidate}")"
exec {capture_directory_fd}<"${capture_directory}"
capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/${capture_directory_fd}")"
capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${capture_directory_fd}")"
[[ "${capture_directory_device}" =~ ^[0-9]+$ && "${capture_directory_inode}" =~ ^[0-9]+$ ]] || {
    echo "capture directory identity could not be held" >&2
    exit 1
}
runtime_id="large-ref-merge-$(date -u +%Y%m%dT%H%M%SZ)-$$"
runtime_root="${runtime_private}/${runtime_id}"
prefix_root="${runtime_root}/compatdata"
prefix_pfx="${prefix_root}/pfx"
overlay_game="${runtime_root}/game-overlay"
fixture_directory="${runtime_root}/fixture"
if [[ -e "${runtime_root}" || -L "${runtime_root}" ]]; then
    echo "fresh runtime root already exists" >&2
    exit 1
fi
# Set before installing traps; only set to 1 after exact prefix creation.
OBSERVER_PREFIX_INITIALIZED=0
OBSERVER_RUNNER_CLEANUP_DONE=0
OBSERVER_RUNNER_CLEANUP_STATUS=1
launcher_pid=""
launcher_starttime=""
runner_final_success=0
mkdir -m 700 -- "${runtime_root}" "${prefix_root}" "${overlay_game}" \
    "${capture_directory}/proton-logs"
exec {runtime_directory_fd}<"${runtime_root}"
runtime_directory_device="$(stat -Lc '%d' "/proc/self/fd/${runtime_directory_fd}")"
runtime_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${runtime_directory_fd}")"
[[ "${runtime_directory_device}" =~ ^[0-9]+$ && "${runtime_directory_inode}" =~ ^[0-9]+$ ]] || {
    echo "runtime directory identity could not be held" >&2
    exit 1
}
cleanup()
{
    local original_status="$?" abnormal=1 cleanup_status=1 remove_status=1
    [[ "${original_status}" == 0 && "${runner_final_success}" == 1 ]] && abnormal=0
    set +e
    observer_runner_cleanup "${abnormal}"; cleanup_status=$?
    if [[ "${original_status}" == 0 && "${runner_final_success}" == 1 && "${cleanup_status}" == 0 ]]; then
        observer_remove_runtime_root_after_cleanup; remove_status=$?
    fi
    trap - EXIT
    if [[ "${original_status}" != 0 ]]; then
        echo "large-ref-merge failed; preserving ${capture_directory}" >&2
        exit "${original_status}"
    fi
    if [[ "${cleanup_status}" != 0 || "${remove_status}" != 0 ]]; then
        echo "large-ref-merge cleanup failed; preserving ${runtime_root}" >&2
        exit 1
    fi
    exit 0
}
trap cleanup EXIT
trap 'exit 143' INT TERM

exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
address_hash="$(sha256sum "${address_source}" | cut -d' ' -f1)"
oracle_dll_hash="$(sha256sum "${plugin_source}" | cut -d' ' -f1)"
verify_immutable_inputs()
{
    [[ "$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)" == "${exe_hash}" ]] || return 1
    [[ "$(sha256sum "${address_source}" | cut -d' ' -f1)" == "${address_hash}" ]] || return 1
    [[ "$(sha256sum "${plugin_source}" | cut -d' ' -f1)" == "${oracle_dll_hash}" ]] || return 1
}
verify_immutable_inputs || { echo "immutable source identity changed" >&2; exit 1; }

# Match the validated REFR runner's stock overlay: archives and immutable game
# inputs stay linked to the ignored test install; only fixture inputs/plugin
# copies are materialized below runtime/private.
while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"
    case "${name}" in
        SkyrimSE.exe|Skyrim.ccc|Data|d3dx9_42.dll|d3dx9_42.log|flowchartx64.dll|Debug.log|imgui.ini|VFSIndexer.log|VFSIndexer-requests.tsv|vkd3d-proton.cache.write)
            continue
            ;;
    esac
    [[ -L "${entry}" ]] && continue
    [[ -e "${overlay_game}/${name}" || -L "${overlay_game}/${name}" ]] || \
        ln -s -- "${entry}" "${overlay_game}/${name}"
done < <(find "${source_game}" -mindepth 1 -maxdepth 1 -print0)
cp --reflink=auto -- "${source_game}/SkyrimSE.exe" "${overlay_game}/SkyrimSE.exe"
mkdir -m 700 -- "${overlay_game}/Data"
while IFS= read -r -d '' entry; do
    name="$(basename -- "${entry}")"
    [[ "${name}" == SKSE ]] && continue
    [[ -L "${entry}" ]] && continue
    [[ -e "${overlay_game}/Data/${name}" || -L "${overlay_game}/Data/${name}" ]] || \
        ln -s -- "${entry}" "${overlay_game}/Data/${name}"
done < <(find "${source_game}/Data" -mindepth 1 -maxdepth 1 -print0)
mkdir -m 700 -- "${overlay_game}/Data/SKSE" "${overlay_game}/Data/SKSE/Plugins"
cp --reflink=auto -- "${plugin_source}" "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"
cp --reflink=auto -- "${address_source}" "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"

plugin_identity_path="${source_game}/Data/Skyrim.esm"
worldspace="${default_worldspace}"
if [[ "${2}" != stock ]]; then
    python3 "${project_root}/tools/generate_large_ref_fixture.py" --output-dir "${fixture_directory}" --order "$2"
    "${fixture_validator}" "${fixture_directory}" "$2"
    for plugin in MergeMaster.esm MergeSiblingA.esp MergeSiblingB.esp; do
        cp --reflink=auto -- "${fixture_directory}/${plugin}" "${overlay_game}/Data/${plugin}"
    done
    worldspace="$(python3 - "${fixture_directory}/FixtureManifest.json" <<'PY'
import json, sys
value = json.load(open(sys.argv[1], encoding="ascii"))
allowed = ["Skyrim.esm", "Update.esm", "MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp"]
reverse = ["Skyrim.esm", "Update.esm", "MergeMaster.esm", "MergeSiblingB.esp", "MergeSiblingA.esp"]
if value.get("runtime_load_order") not in (allowed, reverse):
    raise SystemExit("fixture runtime load order is not allowlisted")
worldspace = value.get("runtime_worldspace_form_id")
if worldspace != "02000800":
    raise SystemExit("fixture runtime WRLD FormID was not derived from load order")
print(worldspace)
PY
)"
    plugin_identity_path="${fixture_directory}/FixtureManifest.json"
fi
# Runtime field target_input_sha256 is the runner-attested Skyrim.esm/fixture
# manifest identity; the DLL identity is separately checked above.
target_input_hash="$(sha256sum "${plugin_identity_path}" | cut -d' ' -f1)"

env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}" \
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${proton_root}" STEAM_COMPAT_APP_ID=489830 \
    SteamAppId=489830 SteamGameId=489830 "${proton_bin}" run cmd.exe /c exit >/dev/null 2>&1
if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
    echo "Proton did not create the dedicated prefix" >&2; exit 1
fi
OBSERVER_PREFIX_INITIALIZED=1
exec {prefix_directory_fd}<"${prefix_pfx}"
prefix_directory_device="$(stat -Lc '%d' "/proc/self/fd/${prefix_directory_fd}")"
prefix_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${prefix_directory_fd}")"
[[ "${prefix_directory_device}" =~ ^[0-9]+$ && "${prefix_directory_inode}" =~ ^[0-9]+$ ]] || {
    echo "prefix directory identity could not be held" >&2
    exit 1
}
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
mkdir -m 700 -p -- "${ini_directory}" "${ini_directory}/SKSE" "${documents}/My Games/Skyrim.INI/SKSE"
cp -- "${config_ini}" "${ini_directory}/Skyrim.ini"
cp -- "${config_prefs}" "${ini_directory}/SkyrimPrefs.ini"
plugins_file="${prefix_pfx}/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
mkdir -m 700 -p -- "$(dirname -- "${plugins_file}")"
{
    printf '*Skyrim.esm\n*Update.esm\n'
    if [[ "${2}" != stock ]]; then
        printf '*MergeMaster.esm\n'
        if [[ "${2}" == a ]]; then printf '*MergeSiblingA.esp\n*MergeSiblingB.esp\n';
        else printf '*MergeSiblingB.esp\n*MergeSiblingA.esp\n'; fi
    fi
} >"${plugins_file}"

if [[ "$(sha256sum "${overlay_game}/SkyrimSE.exe" | cut -d' ' -f1)" != "${exe_hash}" ||
    "$(sha256sum "${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll" | cut -d' ' -f1)" != "${oracle_dll_hash}" ||
    "$(sha256sum "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" | cut -d' ' -f1)" != "${address_hash}" ]]; then
    echo "overlay identity changed before launch" >&2; exit 1
fi
oracle_log_hint="${documents}/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
proton_env=(
    env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${proton_root}" STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830 SteamGameId=489830 GRASS_ORACLE_MODE=large-ref-merge
    GRASS_ORACLE_LARGE_REF_CASE="${case_id}" GRASS_ORACLE_LARGE_REF_WORLDSPACE="${worldspace}"
    GRASS_ORACLE_EXE_SHA256="${exe_hash}" GRASS_ORACLE_ADDRESS_LIBRARY_SHA256="${address_hash}"
    GRASS_ORACLE_TARGET_INPUT_SHA256="${target_input_hash}"
)
gamescope_output="${runtime_root}/gamescope.log"
(
    cd "${overlay_game}"
    "${proton_env[@]}" "${gamescope_bin}" --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${launcher}" "${proton_bin}" "${overlay_game}" "${oracle_log_hint}"
) >"${gamescope_output}" 2>&1 &
launcher_pid="$!"
launcher_starttime="$(observer_process_starttime "${launcher_pid}" || true)"
[[ "${launcher_starttime}" =~ ^[0-9]+$ ]] || { echo "launcher identity unavailable" >&2; exit 1; }
poll_admission()
{
    python3 - "${prefix_directory_fd}" "${prefix_directory_device}" "${prefix_directory_inode}" "${capture_directory_fd}" "${capture_directory_device}" "${capture_directory_inode}" "${admission_validator}" "${exe_hash}" "${address_hash}" "${target_input_hash}" "${case_id}" "${worldspace}" <<'PY' || return 1
import errno, json, os, re, stat, subprocess, sys
prefix_fd = int(sys.argv[1])
prefix_device = int(sys.argv[2])
prefix_inode = int(sys.argv[3])
capture_fd = int(sys.argv[4])
expected_device = int(sys.argv[5])
expected_inode = int(sys.argv[6])
admission_validator = sys.argv[7]
expected_exe = sys.argv[8]
expected_address = sys.argv[9]
expected_target = sys.argv[10]
expected_case = sys.argv[11]
expected_worldspace = sys.argv[12]
limit = 16 * 1024 * 1024
if not hasattr(os, "O_NOFOLLOW") or not hasattr(os, "O_DIRECTORY"):
    raise SystemExit(2)
log_candidates = [
    ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim Special Edition", "SKSE", "GrassOracle.log"),
    ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim.INI", "SKSE", "GrassOracle.log"),
]

def read_regular(root_fd, relative, root_device, root_inode):
    root_info = os.fstat(root_fd)
    if (not stat.S_ISDIR(root_info.st_mode) or root_info.st_dev != root_device or
            root_info.st_ino != root_inode):
        raise SystemExit(2)
    directory_fds = []
    parent_fd = root_fd
    try:
        for component in relative[:-1]:
            parent_fd = os.open(
                component,
                os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                dir_fd=parent_fd)
            directory_fds.append(parent_fd)
        fd = os.open(relative[-1], os.O_RDONLY | os.O_NOFOLLOW, dir_fd=parent_fd)
    except OSError as error:
        for directory_fd in reversed(directory_fds):
            os.close(directory_fd)
        if error.errno == errno.ENOENT:
            return None
        raise SystemExit(2) from error
    for directory_fd in reversed(directory_fds):
        os.close(directory_fd)
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
            raise SystemExit(2)
        chunks = []
        remaining = info.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise SystemExit(2)
            chunks.append(chunk)
            remaining -= len(chunk)
        if os.fstat(fd).st_size != info.st_size:
            raise SystemExit(2)
        return b"".join(chunks)
    finally:
        os.close(fd)

logs = []
for relative in log_candidates:
    content = read_regular(prefix_fd, relative, prefix_device, prefix_inode)
    if content is not None:
        logs.append((relative, content))
if len(logs) != 1:
    raise SystemExit(1)
records = []
prefix_re = re.compile(r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\] \[[A-Za-z]+\] (.*)$")
for path, content in logs:
    for line in content.decode("utf-8", errors="strict").splitlines():
        match = prefix_re.fullmatch(line)
        if match is None or not match.group(1).startswith("{"):
            continue
        try:
            value = json.loads(match.group(1))
        except json.JSONDecodeError:
            continue
        if not isinstance(value, dict):
            continue
        event = value.get("event")
        if event in {"large-ref-merge-capture", "large-ref-merge-ready", "large-ref-merge-ready-map"} or (event == "large-ref-merge" and value.get("status") == "ready"):
            raise SystemExit(2)
        if event == "large-ref-merge-admission":
            records.append(value)
if len(records) != 1:
    raise SystemExit(1)
capture_info = os.fstat(capture_fd)
if (not stat.S_ISDIR(capture_info.st_mode) or capture_info.st_dev != expected_device or
        capture_info.st_ino != expected_inode):
    raise SystemExit(2)
payload = (json.dumps(records[0], separators=(",", ":")) + chr(10)).encode("utf-8")
fd = os.open("admission.jsonl", os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=capture_fd)
try:
    offset = 0
    while offset < len(payload):
        count = os.write(fd, payload[offset:])
        if count <= 0:
            raise SystemExit(2)
        offset += count
    os.fsync(fd)
    os.set_inheritable(fd, True)
    validator = subprocess.run(
        [
            sys.executable,
            admission_validator,
            "--admission-fd", str(fd),
            "--capture-device", str(expected_device),
            "--capture-inode", str(expected_inode),
            "--expected-exe-sha256", expected_exe,
            "--expected-address-library-sha256", expected_address,
            "--expected-target-input-sha256", expected_target,
            "--expected-case", expected_case,
            "--expected-worldspace", expected_worldspace,
        ],
        pass_fds=(fd, capture_fd),
        stdout=subprocess.DEVNULL,
        check=False,
    )
    if validator.returncode != 0:
        raise SystemExit(1)
    def verify_admission_object():
        final_info = os.fstat(fd)
        if not stat.S_ISREG(final_info.st_mode) or final_info.st_size != len(payload):
            raise SystemExit(2)
        os.lseek(fd, 0, os.SEEK_SET)
        chunks = []
        remaining = len(payload)
        while remaining:
            chunk = os.read(fd, remaining)
            if not chunk:
                raise SystemExit(2)
            chunks.append(chunk)
            remaining -= len(chunk)
        content = b"".join(chunks)
        if content != payload or os.fstat(fd).st_size != len(payload):
            raise SystemExit(2)
        entry = os.stat("admission.jsonl", dir_fd=capture_fd, follow_symlinks=False)
        if (not stat.S_ISREG(entry.st_mode) or entry.st_dev != final_info.st_dev or
                entry.st_ino != final_info.st_ino or entry.st_size != final_info.st_size):
            raise SystemExit(2)
    verify_admission_object()
    capture_info = os.fstat(capture_fd)
    if (not stat.S_ISDIR(capture_info.st_mode) or capture_info.st_dev != expected_device or
            capture_info.st_ino != expected_inode):
        raise SystemExit(2)
    summary_fd = os.open(
        "Summary.json",
        os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
        0o600,
        dir_fd=capture_fd)
    try:
        summary = b"large-ref admission validated\n"
        offset = 0
        while offset < len(summary):
            count = os.write(summary_fd, summary[offset:])
            if count <= 0:
                raise SystemExit(2)
            offset += count
        os.fsync(summary_fd)
        summary_info = os.fstat(summary_fd)
        if (not stat.S_ISREG(summary_info.st_mode) or
                summary_info.st_size != len(summary)):
            raise SystemExit(2)
    finally:
        os.close(summary_fd)
    verify_admission_object()
finally:
    os.close(fd)
PY
}
admission_found=0
for _ in $(seq 1 "${OBSERVER_ADMISSION_POLL_TICKS:-1200}"); do
    if poll_admission; then
        admission_found=1
        break
    fi
    if observer_child_reaped_or_gone "${launcher_pid}"; then
        break
    fi
    sleep "${OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS:-1}"
done
if [[ "${admission_found}" != 1 ]]; then
    echo "expected exactly one validated blocked admission event; preserving diagnostics" >&2
    exit 1
fi
preserve_runtime_diagnostics()
{
    python3 - "${prefix_directory_fd}" "${prefix_directory_device}" "${prefix_directory_inode}" "${capture_directory_fd}" "${capture_directory_device}" "${capture_directory_inode}" "${runtime_directory_fd}" "${runtime_directory_device}" "${runtime_directory_inode}" <<'PY' || return 1
import errno, os, stat, sys
prefix_fd = int(sys.argv[1])
prefix_device = int(sys.argv[2])
prefix_inode = int(sys.argv[3])
capture_fd = int(sys.argv[4])
expected_device = int(sys.argv[5])
expected_inode = int(sys.argv[6])
runtime_fd = int(sys.argv[7])
runtime_device = int(sys.argv[8])
runtime_inode = int(sys.argv[9])
limit = 16 * 1024 * 1024
if not hasattr(os, "O_NOFOLLOW") or not hasattr(os, "O_DIRECTORY"):
    raise SystemExit(2)
logs = [
    ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim Special Edition", "SKSE", "GrassOracle.log"),
    ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim.INI", "SKSE", "GrassOracle.log"),
]

def read_regular(root_fd, relative, root_device, root_inode):
    root_info = os.fstat(root_fd)
    if (not stat.S_ISDIR(root_info.st_mode) or root_info.st_dev != root_device or
            root_info.st_ino != root_inode):
        raise SystemExit(2)
    opened_fds = []
    parent_fd = root_fd
    try:
        for component in relative[:-1]:
            parent_fd = os.open(
                component,
                os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                dir_fd=parent_fd)
            opened_fds.append(parent_fd)
        fd = os.open(relative[-1], os.O_RDONLY | os.O_NOFOLLOW, dir_fd=parent_fd)
    except OSError as error:
        for directory_fd in reversed(opened_fds):
            os.close(directory_fd)
        if error.errno == errno.ENOENT:
            return None
        raise SystemExit(2) from error
    for directory_fd in reversed(opened_fds):
        os.close(directory_fd)
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
            raise SystemExit(2)
        chunks = []
        remaining = info.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise SystemExit(2)
            chunks.append(chunk)
            remaining -= len(chunk)
        if os.fstat(fd).st_size != info.st_size:
            raise SystemExit(2)
        return b"".join(chunks)
    finally:
        os.close(fd)

def write_exclusive(name: str, content: bytes) -> None:
    info = os.fstat(capture_fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_dev != expected_device or
            info.st_ino != expected_inode):
        raise SystemExit(2)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
    flags |= os.O_NOFOLLOW
    fd = os.open(name, flags, 0o600, dir_fd=capture_fd)
    try:
        offset = 0
        while offset < len(content):
            offset += os.write(fd, content[offset:])
    finally:
        os.close(fd)
    written = os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    if not stat.S_ISREG(written.st_mode) or written.st_size != len(content):
        raise SystemExit(2)

existing = []
for relative in logs:
    content = read_regular(prefix_fd, relative, prefix_device, prefix_inode)
    if content is not None:
        existing.append(content)
if len(existing) != 1:
    raise SystemExit(1)
gamescope_content = read_regular(
    runtime_fd, ("gamescope.log",), runtime_device, runtime_inode)
if gamescope_content is None:
    raise SystemExit(1)
write_exclusive("GrassOracle.log", existing[0])
write_exclusive("gamescope.log", gamescope_content)
PY
}
preserve_runtime_diagnostics || {
    echo "could not securely preserve raw runtime diagnostics" >&2
    exit 1
}
verify_immutable_inputs || { echo "immutable source identity changed during run" >&2; exit 1; }
runner_final_success=1
