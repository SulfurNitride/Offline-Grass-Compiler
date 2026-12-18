#!/usr/bin/env bash
set -euo pipefail
umask 077

if [[ "$#" != 2 ]]; then
    echo "usage: run-oracle-large-ref-merge-isolated.sh CAPTURE-DIRECTORY stock|a|b" >&2
    exit 2
fi
project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
default_plugin_source="${project_root}/build/validation-win-release/GrassOracle.dll"
default_plugin_sha256="b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c"
plugin_source_overridden=0
if [[ "${GRASS_ORACLE_PLUGIN_SOURCE+x}" == x ]]; then
    plugin_source="${GRASS_ORACLE_PLUGIN_SOURCE}"
    plugin_source_overridden=1
else
    plugin_source="${default_plugin_source}"
fi
plugin_digest_explicit=0
if [[ "${GRASS_ORACLE_PLUGIN_SHA256+x}" == x ]]; then
    plugin_digest="${GRASS_ORACLE_PLUGIN_SHA256}"
    plugin_digest_explicit=1
else
    plugin_digest="${default_plugin_sha256}"
fi
plugin_attestor="${project_root}/tools/attest_oracle_plugin.py"
if [[ -z "${plugin_source}" || "${plugin_source}" != /* ||
    "$(realpath -e -- "${plugin_source}" 2>/dev/null || true)" != "${plugin_source}" ||
    -L "${plugin_source}" ]]; then
    echo "oracle plugin source must be an absolute canonical non-symlink file" >&2
    exit 1
fi
if [[ ! -f "${plugin_attestor}" || -L "${plugin_attestor}" ||
    "$(realpath -e -- "${plugin_attestor}" 2>/dev/null || true)" != "${plugin_attestor}" ]]; then
    echo "oracle plugin attestor is missing or non-canonical" >&2
    exit 1
fi
if [[ "${plugin_source_overridden}" == 1 && "${plugin_digest_explicit}" != 1 ]]; then
    echo "an overridden oracle plugin requires GRASS_ORACLE_PLUGIN_SHA256" >&2
    exit 1
fi
if [[ "${plugin_source_overridden}" != 1 && "${plugin_digest_explicit}" == 1 &&
    "${plugin_digest}" != "${default_plugin_sha256}" ]]; then
    echo "the default oracle plugin requires its reviewed SHA-256" >&2
    exit 1
fi
if [[ ! "${plugin_digest}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "GRASS_ORACLE_PLUGIN_SHA256 must be exactly 64 lowercase hex characters" >&2
    exit 1
fi
# This held-descriptor helper is the reviewed artifact binding.  Its marker
# checks are compatibility/stale-build diagnostics only; they do not identify
# the PE.  The later staged-copy/native checks remain mandatory, and the final
# pathname-to-exec operation retains its documented TOCTOU residual.
python3 "${plugin_attestor}" --path "${plugin_source}" \
    --expected-sha256 "${plugin_digest}" >/dev/null || exit 1
if [[ "${plugin_source_overridden}" == 1 ]]; then
    export GRASS_ORACLE_PLUGIN_SOURCE GRASS_ORACLE_PLUGIN_SHA256
elif [[ "${plugin_digest_explicit}" == 1 ]]; then
    export GRASS_ORACLE_PLUGIN_SHA256
fi
script_path="$(realpath -e -- "${BASH_SOURCE[0]}" 2>/dev/null || true)"
source "${project_root}/scripts/observer-cgroup-scope.sh"
if [[ -z "${script_path}" || ! -f "${script_path}" || -L "${script_path}" ]]; then
    echo "runner script identity could not be held" >&2
    exit 1
fi
observer_scope_bootstrap "${script_path}" "$@"
observer_scope_validate_and_hold || exit 1
source "${project_root}/scripts/observer-process-lifecycle.sh"
collision_prelaunch_helper="${project_root}/scripts/observer-collision-prelaunch-setup.sh"
if [[ ! -f "${collision_prelaunch_helper}" || -L "${collision_prelaunch_helper}" ||
    "$(realpath -e -- "${collision_prelaunch_helper}" 2>/dev/null || true)" != "${collision_prelaunch_helper}" ]]; then
    echo "authenticated collision profile loader is missing or non-canonical" >&2
    exit 1
fi
source "${collision_prelaunch_helper}"
export -f observer_collision_prelaunch_run_verified_profile \
    observer_collision_prelaunch_child_capture_keep_fd \
    observer_collision_prelaunch_child_boundary_safe \
    observer_exec_without_sensitive_fds_except \
    observer_close_sensitive_fds_except
observer_enable_cgroup_scope || {
    echo "authenticated scoped cleanup boundary could not be enabled" >&2
    exit 1
}
observer_register_sensitive_fd "${OBSERVER_CGROUP_DIR_FD}" || {
    echo "held cgroup FD could not be registered" >&2
    exit 1
}
case "$2" in
    stock) case_id=stock-solitude; default_worldspace=00037EDF ;;
    a|b) case_id="fixture-order-${2}"; default_worldspace=05000800 ;;
    *) echo "unsupported order: $2" >&2; exit 2 ;;
esac
source_game="${project_root}/Skyrim Special Edition"
runtime_private="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
captures_root="$(realpath -e -- "${project_root}/captures/private" 2>/dev/null || true)"
proton_root="${PROTON_ROOT:-/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0}"
proton_bin="${proton_root}/proton"
wineserver_bin="${proton_root}/files/bin/wineserver"
wine64_bin="${proton_root}/files/bin/wine64"
ntdll_unix_bin="${proton_root}/files/lib/wine/x86_64-unix/ntdll.so"
ntdll_windows_bin="${proton_root}/files/lib/wine/x86_64-windows/ntdll.dll"
selected_proton_profile_id="ogc.selected-proton-10.0-5-input-v1"
selected_proton_profile_sha256="e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
expected_proton_script_sha256="f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"
expected_wineserver_sha256="e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149"
expected_wine64_sha256="0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35"
expected_ntdll_unix_sha256="fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3"
expected_ntdll_windows_sha256="99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f"
steam_client="${STEAM_CLIENT_ROOT:-/var/home/luke/.local/share/Steam}"
gamescope_bin="$(command -v gamescope || true)"
launcher="${project_root}/scripts/launch-headless-fixture.sh"
fixture_validator="${OGC_FIXTURE_VALIDATOR:-${project_root}/build/offline/offline_large_reference_fixture_parser_tests}"
admission_validator="${OGC_LARGE_REF_ADMISSION_VALIDATOR:-${project_root}/tools/validate_large_ref_admission.py}"
refusal_validator="${OGC_LARGE_REF_REFUSAL_VALIDATOR:-${project_root}/tools/validate_large_ref_refusal.py}"
cmdline_shape_validator="${OGC_LARGE_REF_CMDLINE_SHAPE_VALIDATOR:-${project_root}/tools/validate_large_ref_cmdline_shape_refusal.py}"
root_trigger_validator="${OGC_LARGE_REF_ROOT_TRIGGER_VALIDATOR:-${project_root}/tools/validate_large_ref_root_trigger_identity.py}"
census_tool="${OGC_LARGE_REF_ROOT_CENSUS:-${project_root}/tools/large_ref_root_census.py}"
profile_attestor="${OGC_SELECTED_PROTON_PROFILE_ATTESTOR:-${project_root}/tools/attest_selected_proton_profile.py}"
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
cleanup_evidence_writer="${OGC_CLEANUP_EVIDENCE_WRITER:-${project_root}/tools/write_observer_cleanup_failure.py}"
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
if [[ -z "${steam_client}" || "${steam_client}" != /* ||
    ! -d "${steam_client}" || -L "${steam_client}" ]]; then
    echo "Steam client root must be an absolute real directory" >&2
    exit 1
fi
steam_client="$(realpath -e -- "${steam_client}" 2>/dev/null || true)"
steamapps_root="${steam_client}/steamapps"
if [[ -z "${steam_client}" || ! -d "${steamapps_root}" ||
    -L "${steamapps_root}" ]]; then
    echo "Steam client root has no safe steamapps directory" >&2
    exit 1
fi
if [[ -z "${proton_root}" || "${proton_root}" != /* ||
    ! -d "${proton_root}" || -L "${proton_root}" ]]; then
    echo "selected Proton root must be an absolute real directory" >&2
    exit 1
fi
proton_root_canonical="$(realpath -e -- "${proton_root}" 2>/dev/null || true)"
if [[ -z "${proton_root_canonical}" || "${proton_root_canonical}" != "${proton_root}" ||
    ! -d "${proton_root}" || -L "${proton_root}" ]]; then
    echo "selected Proton root must be absolute, canonical, and non-symlink" >&2
    exit 1
fi
for profile_input in "${proton_bin}" "${wineserver_bin}" "${wine64_bin}" \
    "${ntdll_unix_bin}" "${ntdll_windows_bin}"; do
    profile_canonical="$(realpath -e -- "${profile_input}" 2>/dev/null || true)"
    if [[ -z "${profile_canonical}" || "${profile_canonical}" != "${profile_input}" ||
        ! -f "${profile_input}" || -L "${profile_input}" ]]; then
        echo "selected Proton profile input must be canonical, regular, and non-symlinked: ${profile_input}" >&2
        exit 1
    fi
done
if [[ ! -f "${profile_attestor}" || -L "${profile_attestor}" ||
    "$(realpath -e -- "${profile_attestor}" 2>/dev/null || true)" != "${profile_attestor}" ]]; then
    echo "selected Proton profile attestor is missing or symlinked" >&2
    exit 1
fi
profile_attestor_sha256="$(sha256sum "${profile_attestor}" | cut -d' ' -f1)"
if [[ "${profile_attestor_sha256}" != "${expected_profile_attestor_sha256}" ]]; then
    echo "selected Proton profile attestor does not match the pinned digest" >&2
    exit 1
fi
export OGC_SELECTED_PROTON_SCRIPT="${proton_bin}"
export OGC_SELECTED_PROTON_WINESERVER="${wineserver_bin}"
export OGC_SELECTED_PROTON_WINE64="${wine64_bin}"
export OGC_SELECTED_PROTON_NTDLL_UNIX="${ntdll_unix_bin}"
export OGC_SELECTED_PROTON_NTDLL_WINDOWS="${ntdll_windows_bin}"
export OGC_SELECTED_PROTON_PROFILE_ID="${selected_proton_profile_id}"
export OGC_SELECTED_PROTON_PROFILE_SHA256="${selected_proton_profile_sha256}"
exec {steam_client_fd}<"${steam_client}"
observer_register_sensitive_fd "${steam_client_fd}" || {
    echo "held Steam-client FD could not be registered" >&2
    exit 1
}
steam_client_device="$(stat -Lc '%d' "/proc/self/fd/${steam_client_fd}")"
steam_client_inode="$(stat -Lc '%i' "/proc/self/fd/${steam_client_fd}")"
[[ "${steam_client_device}" =~ ^[0-9]+$ &&
    "${steam_client_inode}" =~ ^[0-9]+$ ]] || {
    echo "Steam client root identity could not be held" >&2
    exit 1
}
verify_steam_client_root()
{
    local current
    current="$(stat -Lc '%d:%i' "/proc/self/fd/${steam_client_fd}" 2>/dev/null || true)"
    [[ "${current}" == "${steam_client_device}:${steam_client_inode}" ]] || return 1
    [[ "$(realpath -e -- "${steam_client}" 2>/dev/null || true)" == "${steam_client}" ]] || return 1
    return 0
}
verify_proton_inputs()
{
    # The helper opens all five inputs with O_NOFOLLOW, hashes bounded held
    # descriptors, rechecks device/inode/mode/size and pathname identity, and
    # retains those descriptors through the wrapped Proton exec. The shell's
    # canonical precheck is only an outer input-containment gate.
    observer_collision_prelaunch_run_verified_profile \
        "${profile_attestor}" "${profile_attestor_sha256}" --verify-only
}
verify_steam_client_root && verify_proton_inputs || {
    echo "Steam client or Proton identity changed before setup" >&2
    exit 1
}
for required in "${source_game}/SkyrimSE.exe" "${source_game}/skse64_loader.exe" \
    "${plugin_source}" "${address_source}" "${proton_bin}" "${wineserver_bin}" \
    "${wine64_bin}" "${ntdll_unix_bin}" "${ntdll_windows_bin}" "${profile_attestor}" \
    "${gamescope_bin}" "${launcher}" "${fixture_validator}" "${admission_validator}" "${refusal_validator}" \
    "${cmdline_shape_validator}" "${root_trigger_validator}" "${cleanup_evidence_writer}" \
    "${config_ini}" "${config_prefs}"; do
    if [[ -z "${required}" || ! -f "${required}" || -L "${required}" ]]; then
        echo "required immutable input is missing or symlinked: ${required}" >&2
        exit 1
    fi
done
plugin_source_size="$(stat -Lc '%s' "${plugin_source}" 2>/dev/null || true)"
if [[ ! "${plugin_source_size}" =~ ^[1-9][0-9]*$ ||
    "${plugin_source_size}" -gt 536870912 ]]; then
    echo "oracle plugin source exceeds the bounded native module input size" >&2
    exit 1
fi
if [[ ! -f "${census_tool}" || -L "${census_tool}" ]]; then
    echo "large-reference root census tool is missing or symlinked" >&2
    exit 1
fi
address_source="$(realpath -e -- "${address_source}" 2>/dev/null || true)"
if [[ -z "${address_source}" || "${address_source}" != "${runtime_private}/"* ]]; then
    echo "Address Library must remain a real file under runtime/private" >&2
    exit 1
fi
mkdir -m 700 -- "${capture_candidate}"
capture_directory="$(realpath -e -- "${capture_candidate}")"
exec {capture_directory_fd}<"${capture_directory}"
observer_register_sensitive_fd "${capture_directory_fd}" || {
    echo "held capture-directory FD could not be registered" >&2
    exit 1
}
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
steam_skyrim_prefix="${steamapps_root}/compatdata/489830"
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
runner_starttime="$(observer_process_starttime "$$" || true)"
[[ "${runner_starttime}" =~ ^[0-9]+$ ]] || {
    echo "runner identity unavailable for root census" >&2
    exit 1
}
runner_final_success=0
mkdir -m 700 -- "${runtime_root}" "${prefix_root}" "${overlay_game}" \
    "${capture_directory}/proton-logs"
exec {runtime_directory_fd}<"${runtime_root}"
observer_register_sensitive_fd "${runtime_directory_fd}" || {
    echo "runtime directory FD could not be registered" >&2
    exit 1
}
runtime_directory_device="$(stat -Lc '%d' "/proc/self/fd/${runtime_directory_fd}")"
runtime_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${runtime_directory_fd}")"
[[ "${runtime_directory_device}" =~ ^[0-9]+$ && "${runtime_directory_inode}" =~ ^[0-9]+$ ]] || {
    echo "runtime directory identity could not be held" >&2
    exit 1
}
OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="${runtime_directory_fd}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="${runtime_directory_device}"
OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="${runtime_directory_inode}"
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE
runtime_root_canonical="$(realpath -e -- "${runtime_root}" 2>/dev/null || true)"
steam_skyrim_prefix_canonical="$(realpath -m -- "${steam_skyrim_prefix}" 2>/dev/null || true)"
if [[ -z "${runtime_root_canonical}" || -z "${steam_skyrim_prefix_canonical}" ||
    "${runtime_root_canonical}" == "${steam_skyrim_prefix_canonical}" ||
    "${runtime_root_canonical}" == "${steam_skyrim_prefix_canonical}/"* ||
    "${steam_skyrim_prefix_canonical}" == "${runtime_root_canonical}"/* ]]; then
    echo "fresh runtime root overlaps Steam's normal Skyrim prefix" >&2
    exit 1
fi
if ! observer_prefix_scope_is_safe \
    "${runtime_root_canonical}" "${prefix_root}" "${prefix_pfx}"; then
    echo "dedicated prefix scope could not be established before Proton" >&2
    exit 1
fi
cleanup()
{
    local original_status="$?" abnormal=1 cleanup_status=1 retain_status=1
    [[ "${original_status}" == 0 && "${runner_final_success}" == 1 ]] && abnormal=0
    set +e
    observer_runner_cleanup "${abnormal}"; cleanup_status=$?
    if [[ "${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_PENDING:-0}" == 1 ]]; then
        if ! observer_finalize_tagged_helper_diagnostic; then
            cleanup_status=1
            echo "large-ref-merge prefix-initialization diagnostic preservation failed: ${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR:-unknown}" >&2
        fi
    fi
    if [[ "${original_status}" == 0 && "${runner_final_success}" == 1 && "${cleanup_status}" == 0 ]]; then
        observer_finalize_runtime_root_retained; retain_status=$?
    fi
    if [[ "${original_status}" == 0 && "${runner_final_success}" == 1 &&
        ( "${cleanup_status}" != 0 || "${retain_status}" != 0 ) ]]; then
        echo "large-ref-merge cleanup failure stage=${OBSERVER_CLEANUP_STAGE:-cleanup-unknown} reason=${OBSERVER_CLEANUP_REASON:-unknown} cleanup_status=${cleanup_status} retain_status=${retain_status}" >&2
        if ! python3 "${cleanup_evidence_writer}" \
            "${capture_directory_fd}" "${capture_directory_device}" \
            "${capture_directory_inode}" \
            "${OBSERVER_CLEANUP_STAGE:-cleanup-unknown}" \
            "${OBSERVER_CLEANUP_REASON:-unknown}" \
            "${cleanup_status}" "${retain_status}" \
            "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}"; then
            echo "could not securely preserve CleanupFailure.json" >&2
        fi
    fi
    trap - EXIT
    if [[ "${original_status}" != 0 ]]; then
        echo "large-ref-merge failed; preserving ${capture_directory}" >&2
        exit "${original_status}"
    fi
    if [[ "${cleanup_status}" != 0 || "${retain_status}" != 0 ]]; then
        echo "large-ref-merge cleanup failed; preserving ${runtime_root}" >&2
        exit 1
    fi
    exit 0
}
trap cleanup EXIT
trap 'exit 143' INT TERM

exe_hash="$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)"
address_hash="$(sha256sum "${address_source}" | cut -d' ' -f1)"
verify_immutable_inputs()
{
    [[ "$(sha256sum "${source_game}/SkyrimSE.exe" | cut -d' ' -f1)" == "${exe_hash}" ]] || return 1
    [[ "$(sha256sum "${address_source}" | cut -d' ' -f1)" == "${address_hash}" ]] || return 1
    # Every later source observation is compared to the reviewed prelaunch
    # digest; no later pathname hash is allowed to become the authority.
    [[ "$(sha256sum "${plugin_source}" | cut -d' ' -f1)" == "${plugin_digest}" ]] || return 1
}
verify_immutable_inputs || { echo "immutable source identity changed" >&2; exit 1; }

# This nonce is the sole authority tying the native event, census artifact,
# and release object to this invocation.  It is generated by Python's CSPRNG,
# never derived from a PID, timestamp, or user-controlled value.
operation_nonce="$(python3 -c 'import secrets; print(secrets.token_hex(32))')"
if [[ ! "${operation_nonce}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "cryptographic root-rendezvous nonce generation failed" >&2
    exit 1
fi
release_name="root-release-${operation_nonce}"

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

verify_staged_plugin()
{
    local staged_plugin="${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"
    [[ -f "${staged_plugin}" && ! -L "${staged_plugin}" ]] || return 1
    [[ "$(sha256sum "${staged_plugin}" | cut -d' ' -f1)" == "${plugin_digest}" ]] || return 1
    python3 "${plugin_attestor}" --path "${staged_plugin}" \
        --expected-sha256 "${plugin_digest}" >/dev/null
}

plugin_identity_path="${source_game}/Data/Skyrim.esm"
worldspace="${default_worldspace}"
validate_fixture_manifest() {
    local manifest_path="$1"
    local requested_order="$2"
    python3 - "${manifest_path}" "${requested_order}" <<'PY'
import json
import sys

manifest_path = sys.argv[1]
requested_order = sys.argv[2]
base = [
    "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm",
    "Dragonborn.esm",
]
siblings = {
    "a": ["MergeSiblingA.esp", "MergeSiblingB.esp"],
    "b": ["MergeSiblingB.esp", "MergeSiblingA.esp"],
}
if requested_order not in siblings:
    raise SystemExit("unsupported fixture order for manifest attestation")
sibling_order = siblings[requested_order]
runtime_order = [*base, "MergeMaster.esm", *sibling_order]
with open(manifest_path, encoding="ascii") as stream:
    value = json.load(stream)
expected_case = f"fixture-order-{requested_order}"
if value.get("schema") != 1 or value.get("case_id") != expected_case:
    raise SystemExit("fixture manifest case identity does not match requested order")
if value.get("load_order") != ["MergeMaster.esm", *sibling_order]:
    raise SystemExit("fixture manifest synthetic load order does not match requested order")
if value.get("runtime_load_order") != runtime_order:
    raise SystemExit("fixture manifest runtime load order does not match requested order")
expected_indices = {name: index for index, name in enumerate(runtime_order)}
if value.get("runtime_plugin_indices") != expected_indices:
    raise SystemExit("fixture manifest runtime plugin indices do not match requested order")
if value.get("worldspace_local_form_id") != "00000800":
    raise SystemExit("fixture manifest local WRLD FormID is not allowlisted")
if value.get("runtime_worldspace_form_id") != "05000800":
    raise SystemExit("fixture manifest runtime WRLD FormID is not derived from requested order")
if value.get("reversed_sibling_order") != (requested_order == "b"):
    raise SystemExit("fixture manifest sibling-order flag does not match requested order")
plugins = value.get("plugins")
if not isinstance(plugins, list) or [entry.get("name") for entry in plugins] != ["MergeMaster.esm", *sibling_order]:
    raise SystemExit("fixture manifest plugin entries do not match requested order")
print("05000800")
PY
}
if [[ "${2}" != stock ]]; then
    python3 "${project_root}/tools/generate_large_ref_fixture.py" --output-dir "${fixture_directory}" --order "$2"
    "${fixture_validator}" "${fixture_directory}" "$2"
    for plugin in MergeMaster.esm MergeSiblingA.esp MergeSiblingB.esp; do
        cp --reflink=auto -- "${fixture_directory}/${plugin}" "${overlay_game}/Data/${plugin}"
    done
    worldspace="$(validate_fixture_manifest "${fixture_directory}/FixtureManifest.json" "$2")"
    plugin_identity_path="${fixture_directory}/FixtureManifest.json"
fi
# Runtime field target_input_sha256 is the runner-attested Skyrim.esm/fixture
# manifest identity; the DLL identity is separately checked above.
target_input_hash="$(sha256sum "${plugin_identity_path}" | cut -d' ' -f1)"

verify_steam_client_root && verify_proton_inputs || {
    echo "Steam client or Proton identity changed before prefix initialization" >&2
    exit 1
}
verify_staged_plugin || {
    echo "staged GrassOracle artifact changed before prefix initialization" >&2
    exit 1
}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD="${runtime_directory_fd}"
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE="${runtime_directory_device}"
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE="${runtime_directory_inode}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD="${capture_directory_fd}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE="${capture_directory_device}"
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE="${capture_directory_inode}"
OBSERVER_TAGGED_HELPER_DIAGNOSTIC_WRITER="${project_root}/tools/write_large_ref_prefix_initialization.py"
prefix_initialization_status=0
export STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}" STEAM_COMPAT_APP_ID=489830
export SteamAppId=489830 SteamGameId=489830
observer_run_tagged_helper prefix-initialization \
    bash -c \
        'OBSERVER_SENSITIVE_FDS=""; export OBSERVER_SENSITIVE_FDS; observer_collision_prelaunch_run_verified_profile "$@"' \
        large-ref-profile "${profile_attestor}" "${profile_attestor_sha256}" \
        run cmd.exe /c exit ||
    prefix_initialization_status=$?
if [[ "${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}" != 1 ]]; then
    if ! observer_finalize_tagged_helper_diagnostic; then
        echo "prefix-initialization diagnostic preservation failed: ${OBSERVER_TAGGED_HELPER_DIAGNOSTIC_ERROR:-unknown}" >&2
        exit 1
    fi
fi
if [[ "${prefix_initialization_status}" != 0 ||
    "${OBSERVER_TAGGED_HELPER_IDENTITY_ERROR:-0}" == 1 ]]; then
    echo "prefix-initialization refused: helper_status=${OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null} timed_out=${OBSERVER_TAGGED_HELPER_TIMED_OUT:-0} identity=${OBSERVER_TAGGED_HELPER_IDENTITY_STATUS:-not-observed} diagnostic=${capture_directory}/PrefixInitialization.json" >&2
    exit 1
fi
if [[ ! -d "${prefix_pfx}" || -L "${prefix_pfx}" ]]; then
    echo "Proton did not create the dedicated prefix" >&2; exit 1
fi
OBSERVER_PREFIX_INITIALIZED=1
exec {prefix_directory_fd}<"${prefix_pfx}"
observer_register_sensitive_fd "${prefix_directory_fd}" || {
    echo "prefix directory FD could not be registered" >&2
    exit 1
}
prefix_directory_device="$(stat -Lc '%d' "/proc/self/fd/${prefix_directory_fd}")"
prefix_directory_inode="$(stat -Lc '%i' "/proc/self/fd/${prefix_directory_fd}")"
[[ "${prefix_directory_device}" =~ ^[0-9]+$ && "${prefix_directory_inode}" =~ ^[0-9]+$ ]] || {
    echo "prefix directory identity could not be held" >&2
    exit 1
}
prefix_root_canonical="$(realpath -e -- "${prefix_root}" 2>/dev/null || true)"
prefix_pfx_canonical="$(realpath -e -- "${prefix_pfx}" 2>/dev/null || true)"
if [[ -z "${prefix_root_canonical}" || -z "${prefix_pfx_canonical}" ||
    "${prefix_root_canonical}" != "${runtime_root_canonical}/"* ||
    "${prefix_pfx_canonical}" != "${prefix_root_canonical}/"* ]]; then
    echo "dedicated Proton prefix escaped the fresh runtime root" >&2
    exit 1
fi
if ! observer_prefix_scope_is_safe \
    "${runtime_root_canonical}" "${prefix_root_canonical}" "${prefix_pfx_canonical}"; then
    echo "dedicated process ownership scope could not be validated" >&2
    exit 1
fi
if [[ "$(realpath -e -- "${prefix_pfx}" 2>/dev/null || true)" != "${prefix_pfx_canonical}" ]]; then
    echo "dedicated prefix identity changed after containment proof" >&2
    exit 1
fi
documents="${prefix_pfx}/drive_c/users/steamuser/Documents"
ini_directory="${documents}/My Games/Skyrim Special Edition"
mkdir -m 700 -p -- "${ini_directory}" "${ini_directory}/SKSE" "${documents}/My Games/Skyrim.INI/SKSE"
cp -- "${config_ini}" "${ini_directory}/Skyrim.ini"
cp -- "${config_prefs}" "${ini_directory}/SkyrimPrefs.ini"
plugins_file="${prefix_pfx}/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
mkdir -m 700 -p -- "$(dirname -- "${plugins_file}")"
write_plugins_file() {
    local case_id="$1"
    local output_path="$2"
    if [[ "${case_id}" == stock ]]; then
        printf '*Skyrim.esm\n*Update.esm\n*Dawnguard.esm\n*HearthFires.esm\n*Dragonborn.esm\n' >"${output_path}"
    elif [[ "${case_id}" == a ]]; then
        printf '*Skyrim.esm\n*Update.esm\n*Dawnguard.esm\n*HearthFires.esm\n*Dragonborn.esm\n*MergeMaster.esm\n*MergeSiblingA.esp\n*MergeSiblingB.esp\n' >"${output_path}"
    elif [[ "${case_id}" == b ]]; then
        printf '*Skyrim.esm\n*Update.esm\n*Dawnguard.esm\n*HearthFires.esm\n*Dragonborn.esm\n*MergeMaster.esm\n*MergeSiblingB.esp\n*MergeSiblingA.esp\n' >"${output_path}"
    else
        echo "unsupported large-reference case for Plugins.txt: ${case_id}" >&2
        return 1
    fi
}
write_plugins_file "${2}" "${plugins_file}"
if [[ -L "${plugins_file}" || ! -f "${plugins_file}" ]]; then
    echo "pre-launch Plugins.txt attestation target is not a regular file" >&2
    exit 1
fi
case "${2}" in
    stock)
        expected_plugins='*Skyrim.esm
*Update.esm
*Dawnguard.esm
*HearthFires.esm
*Dragonborn.esm
'
        ;;
    a)
        expected_plugins='*Skyrim.esm
*Update.esm
*Dawnguard.esm
*HearthFires.esm
*Dragonborn.esm
*MergeMaster.esm
*MergeSiblingA.esp
*MergeSiblingB.esp
'
        ;;
    b)
        expected_plugins='*Skyrim.esm
*Update.esm
*Dawnguard.esm
*HearthFires.esm
*Dragonborn.esm
*MergeMaster.esm
*MergeSiblingB.esp
*MergeSiblingA.esp
'
        ;;
    *)
        echo "unsupported large-reference case for Plugins.txt attestation: ${2}" >&2
        exit 1
        ;;
esac
if ! printf '%s' "${expected_plugins}" | cmp -s - "${plugins_file}"; then
    echo "pre-launch Plugins.txt attestation failed" >&2
    exit 1
fi

# These are independent path/hash/stat rechecks of the staged copy. The
# runner does not retain an executable handle and cannot bind this pathname to
# the already loaded Windows image. The selected-Proton wrapper independently
# re-attests all five runtime inputs immediately before every Proton use and
# retains their descriptors through exec; the path-to-exec operation retains a
# documented residual TOCTOU window.
if [[ "$(sha256sum "${overlay_game}/SkyrimSE.exe" | cut -d' ' -f1)" != "${exe_hash}" ||
    "$(sha256sum "${overlay_game}/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin" | cut -d' ' -f1)" != "${address_hash}" ]]; then
    echo "overlay identity changed before launch" >&2; exit 1
fi
verify_staged_plugin || {
    echo "staged GrassOracle artifact failed reviewed digest/marker attestation" >&2
    exit 1
}
staged_module_size="$(stat -Lc '%s' "${overlay_game}/SkyrimSE.exe" 2>/dev/null || true)"
if [[ ! "${staged_module_size}" =~ ^[1-9][0-9]*$ ||
    "${staged_module_size}" -gt 536870912 ||
    "${staged_module_size}" != "$(stat -Lc '%s' "${source_game}/SkyrimSE.exe" 2>/dev/null || true)" ]]; then
    echo "staged SkyrimSE.exe size is outside the native attestation bound" >&2
    exit 1
fi
overlay_game_canonical="$(realpath -e -- "${overlay_game}" 2>/dev/null || true)"
overlay_module_canonical="$(realpath -e -- "${overlay_game}/SkyrimSE.exe" 2>/dev/null || true)"
if [[ -z "${overlay_game_canonical}" || -z "${overlay_module_canonical}" ||
    "${overlay_game_canonical}" != "${runtime_root_canonical}/game-overlay" ||
    "${overlay_module_canonical}" != "${overlay_game_canonical}/SkyrimSE.exe" ]]; then
    echo "staged overlay canonical path attestation failed" >&2
    exit 1
fi
oracle_log_hint="${documents}/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
release_path_host="${runtime_root}/${release_name}"
release_path_windows="Z:${release_path_host//\//\\}"
windows_overlay="Z:${overlay_game_canonical//\//\\}\\"
expected_module_path="${windows_overlay}SkyrimSE.exe"
if [[ "${expected_module_path}" != Z:\\* || "${#expected_module_path}" -gt 32767 ||
    "${expected_module_path}" == *$'\n'* || "${expected_module_path}" == *$'\r'* ||
    "${expected_module_path}" == *..\\* ]]; then
    echo "expected staged module path encoding is unsafe" >&2
    exit 1
fi
proton_env=(
    env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}"
    STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}" STEAM_COMPAT_APP_ID=489830
    SteamAppId=489830 SteamGameId=489830 GRASS_ORACLE_MODE=large-ref-merge
    GRASS_ORACLE_LARGE_REF_CASE="${case_id}" GRASS_ORACLE_LARGE_REF_WORLDSPACE="${worldspace}"
    GRASS_ORACLE_EXE_SHA256="${exe_hash}" GRASS_ORACLE_ADDRESS_LIBRARY_SHA256="${address_hash}"
    GRASS_ORACLE_TARGET_INPUT_SHA256="${target_input_hash}"
    GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID="${selected_proton_profile_id}"
    GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256="${selected_proton_profile_sha256}"
    GRASS_ORACLE_EXPECTED_MODULE_PATH="${expected_module_path}"
    GRASS_ORACLE_EXPECTED_MODULE_SIZE="${staged_module_size}"
    GRASS_ORACLE_LARGE_REF_NONCE="${operation_nonce}"
    GRASS_ORACLE_LARGE_REF_RELEASE_PATH="${release_path_windows}"
)
write_registry_and_verify()
{
    (
        env STEAM_COMPAT_DATA_PATH="${prefix_root}" WINEPREFIX="${prefix_pfx}" \
            STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}" STEAM_COMPAT_APP_ID=489830 \
            SteamAppId=489830 SteamGameId=489830 \
            python3 - "${runtime_directory_fd}" "${runtime_directory_device}" \
        "${runtime_directory_inode}" "${prefix_directory_fd}" \
        "${prefix_directory_device}" "${prefix_directory_inode}" \
        "${profile_attestor:-${proton_bin}}" \
        "${profile_attestor_sha256}" \
        "${windows_overlay}" <<'PY'
import os
import re
import stat
import subprocess
import sys

runtime_fd = int(sys.argv[1])
expected_device = int(sys.argv[2])
expected_inode = int(sys.argv[3])
prefix_fd = int(sys.argv[4])
prefix_device = int(sys.argv[5])
prefix_inode = int(sys.argv[6])
profile_source = sys.argv[7]
profile_hash = sys.argv[8]
expected_path = sys.argv[9]
registry_key = r"HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition"
registry_directory_name = "ogc-registry"
query_script_name = "query-installed-path.cmd"
query_output_name = "installed-path-query.txt"
runtime_output_name = "registry-installed-path.txt"
query_script_bytes = (
    b"@echo off\r\n"
    b"reg.exe query \"HKLM\\Software\\Wow6432Node\\Bethesda Softworks\\Skyrim Special Edition\" "
    b"/v \"installed path\" >\"C:\\ogc-registry\\installed-path-query.txt\" 2>&1\r\n"
    b"exit /b %errorlevel%\r\n"
)

def require_directory(fd: int, device: int, inode: int | None) -> None:
    info = os.fstat(fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_dev != device or
            (inode is not None and info.st_ino != inode)):
        raise SystemExit(2)

require_directory(runtime_fd, expected_device, expected_inode)
require_directory(prefix_fd, prefix_device, prefix_inode)
drive_fd = os.open("drive_c", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                   dir_fd=prefix_fd)
try:
    try:
        os.mkdir(registry_directory_name, 0o700, dir_fd=drive_fd)
    except FileExistsError:
        pass
    registry_fd = os.open(
        registry_directory_name,
        os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
        dir_fd=drive_fd,
    )
finally:
    os.close(drive_fd)
require_directory(registry_fd, prefix_device, None)
script_fd = os.open(
    query_script_name,
    os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
    0o600,
    dir_fd=registry_fd,
)
try:
    offset = 0
    while offset < len(query_script_bytes):
        count = os.write(script_fd, query_script_bytes[offset:])
        if count <= 0:
            raise SystemExit(2)
        offset += count
    os.fsync(script_fd)
    script_info = os.fstat(script_fd)
    if (not stat.S_ISREG(script_info.st_mode) or
            script_info.st_size != len(query_script_bytes)):
        raise SystemExit(2)
finally:
    os.close(script_fd)
seed_fd = os.open(
    query_output_name,
    os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
    0o600,
    dir_fd=registry_fd,
)
seed_info = os.fstat(seed_fd)
if not stat.S_ISREG(seed_info.st_mode):
    raise SystemExit(2)
profile_command = [
    "bash", "-c",
    'OBSERVER_SENSITIVE_FDS=""; export OBSERVER_SENSITIVE_FDS; '
    'observer_collision_prelaunch_run_verified_profile "$@"',
    "large-ref-profile", profile_source, profile_hash,
]
try:
    add = subprocess.run(
        profile_command + ["run", "reg.exe", "add", registry_key, "/v", "installed path",
         "/t", "REG_SZ", "/d", expected_path, "/f"],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False,
        close_fds=True, pass_fds=())
    if add.returncode != 0:
        raise SystemExit(1)
    # Invoke only the fixed descriptor-created script. The expected overlay is
    # never interpolated into Windows command text; the script's fixed key,
    # value, and output path are re-attested after execution below.
    query = subprocess.run(
        profile_command + ["run", "cmd.exe", "/d", "/s", "/c",
         r"call C:\ogc-registry\query-installed-path.cmd"],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False,
        close_fds=True, pass_fds=())
    if query.returncode != 0:
        raise SystemExit(1)
    os.fsync(seed_fd)
finally:
    os.close(seed_fd)
query_fd = os.open(
    query_output_name,
    os.O_RDONLY | os.O_NOFOLLOW,
    dir_fd=registry_fd,
)
try:
    output_info = os.fstat(query_fd)
    if not stat.S_ISREG(output_info.st_mode):
        raise SystemExit(2)
    if (output_info.st_dev != seed_info.st_dev or
            output_info.st_ino != seed_info.st_ino):
        raise SystemExit(2)
    if output_info.st_size == 0 or output_info.st_size > 65536:
        raise SystemExit(2)
    os.lseek(query_fd, 0, os.SEEK_SET)
    chunks = []
    remaining = output_info.st_size
    while remaining:
        chunk = os.read(query_fd, remaining)
        if not chunk:
            raise SystemExit(2)
        chunks.append(chunk)
        remaining -= len(chunk)
    data = b"".join(chunks)
finally:
    os.close(query_fd)
script_check_fd = os.open(
    query_script_name,
    os.O_RDONLY | os.O_NOFOLLOW,
    dir_fd=registry_fd,
)
try:
    script_check_info = os.fstat(script_check_fd)
    if (not stat.S_ISREG(script_check_info.st_mode) or
            script_check_info.st_dev != script_info.st_dev or
            script_check_info.st_ino != script_info.st_ino or
            script_check_info.st_size != len(query_script_bytes)):
        raise SystemExit(2)
    os.lseek(script_check_fd, 0, os.SEEK_SET)
    script_check_data = b""
    while len(script_check_data) < len(query_script_bytes):
        chunk = os.read(script_check_fd, len(query_script_bytes) - len(script_check_data))
        if not chunk:
            raise SystemExit(2)
        script_check_data += chunk
    if script_check_data != query_script_bytes:
        raise SystemExit(2)
finally:
    os.close(script_check_fd)
entry = os.stat(query_output_name, dir_fd=registry_fd, follow_symlinks=False)
if (entry.st_dev != output_info.st_dev or entry.st_ino != output_info.st_ino or
        entry.st_size != len(data)):
    raise SystemExit(2)
decoded = []
for encoding in ("utf-8-sig", "utf-16", "utf-16le"):
    try:
        text = data.decode(encoding)
        if text not in decoded:
            decoded.append(text)
    except UnicodeDecodeError:
        pass
row_re = re.compile(r"^[ \t]*installed path[ \t]+REG_SZ[ \t]+(.*)$")
rows = []
for value in decoded:
    rows.extend(match.group(1) for line in value.splitlines()
                if (match := row_re.fullmatch(line)) is not None)
if len(rows) != 1:
    raise SystemExit(2)
payload = rows[0]
# Registry value name/type/payload matching is deliberately case-sensitive.
# The canonical overlay path contains no traversal components; reject any
# candidate traversal before requiring exact case-sensitive decoded-value
# equality.
if any(part == ".." for part in payload.replace("/", "\\").split("\\")):
    raise SystemExit(2)
if payload != expected_path:
    raise SystemExit(2)
diagnostic_fd = os.open(
    runtime_output_name,
    os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
    0o600,
    dir_fd=runtime_fd,
)
try:
    offset = 0
    while offset < len(data):
        count = os.write(diagnostic_fd, data[offset:])
        if count <= 0:
            raise SystemExit(2)
        offset += count
    os.fsync(diagnostic_fd)
    diagnostic_info = os.fstat(diagnostic_fd)
    if (not stat.S_ISREG(diagnostic_info.st_mode) or
            diagnostic_info.st_size != len(data)):
        raise SystemExit(2)
finally:
    os.close(diagnostic_fd)
os.close(registry_fd)
PY
    ) &
    local registry_helper_pid="$!"
    if declare -F observer_wait_tagged_helper >/dev/null 2>&1; then
        observer_wait_tagged_helper "${registry_helper_pid}" registry-helper \
            "${OBSERVER_REGISTRY_HELPER_GRACE_TICKS:-100}"
    else
        # The extracted fake-Proton unit tests run this function without the
        # lifecycle library.  Production always has the bounded tagged-helper
        # waiter above; this test-only fallback observes finite completion.
        local ticks=100
        local helper_state helper_status=0
        while (( ticks > 0 )); do
            if [[ ! -e "/proc/${registry_helper_pid}/stat" ]]; then
                break
            fi
            helper_state="$(awk '{
                separator=0
                for (offset=length($0); offset>1; --offset)
                    if (substr($0, offset, 2)==") ") { separator=offset; break }
                if (separator) print substr($0, separator+2, 1)
            }' "/proc/${registry_helper_pid}/stat" 2>/dev/null || true)"
            if [[ "${helper_state}" == Z ]]; then
                break
            fi
            sleep 0.01
            (( ticks-- )) || true
        done
        if (( ticks == 0 )) && [[ -e "/proc/${registry_helper_pid}/stat" &&
            "${helper_state}" != Z ]]; then
            return 1
        fi
        wait "${registry_helper_pid}" || helper_status=$?
        return "${helper_status}"
    fi
}
verify_steam_client_root && verify_proton_inputs && verify_immutable_inputs || {
    echo "identity changed before dedicated registry setup" >&2
    exit 1
}
verify_staged_plugin || {
    echo "staged GrassOracle artifact changed before registry setup" >&2
    exit 1
}
write_registry_and_verify || {
    echo "dedicated-prefix Skyrim installed-path registry setup failed" >&2
    exit 1
}
verify_steam_client_root && verify_proton_inputs && verify_immutable_inputs || {
    echo "identity changed after dedicated registry setup" >&2
    exit 1
}
prefix_after="$(stat -Lc '%d:%i' "/proc/self/fd/${prefix_directory_fd}" 2>/dev/null || true)"
if [[ "${prefix_after}" != "${prefix_directory_device}:${prefix_directory_inode}" ||
    "$(realpath -e -- "${prefix_pfx}" 2>/dev/null || true)" != "${prefix_pfx_canonical}" ]] ||
    ! observer_prefix_scope_is_safe \
        "${runtime_root_canonical}" "${prefix_root_canonical}" "${prefix_pfx_canonical}"; then
    echo "dedicated prefix identity changed after registry setup" >&2
    exit 1
fi
verify_staged_plugin || {
    echo "staged GrassOracle artifact changed before gamescope launch" >&2
    exit 1
}
gamescope_output="${runtime_root}/gamescope.log"
(
    observer_close_sensitive_fds_in_child || exit 125
    cd "${overlay_game}"
    "${proton_env[@]}" "${gamescope_bin}" --backend headless --output-width 854 --output-height 480 \
        --nested-width 854 --nested-height 480 --nested-refresh 30 -- \
        "${proton_env[@]}" bash "${launcher}" "${profile_attestor}" \
        "${profile_attestor_sha256}" "${overlay_game}" "${oracle_log_hint}"
) >"${gamescope_output}" 2>&1 &
launcher_pid="$!"
launcher_starttime="$(observer_process_starttime "${launcher_pid}" || true)"
[[ "${launcher_starttime}" =~ ^[0-9]+$ ]] || { echo "launcher identity unavailable" >&2; exit 1; }
poll_admission()
{
    # Admission and refusal validators are separate required immutable inputs;
    # a schema fallback would make a refusal path ambiguous.
    python3 - "${prefix_directory_fd}" "${prefix_directory_device}" "${prefix_directory_inode}" "${capture_directory_fd}" "${capture_directory_device}" "${capture_directory_inode}" "${admission_validator}" "${refusal_validator}" "${exe_hash}" "${address_hash}" "${target_input_hash}" "${case_id}" "${worldspace}" "${staged_module_size:?staged module size missing}" "${selected_proton_profile_id:-ogc.selected-proton-10.0-5-input-v1}" "${selected_proton_profile_sha256:-e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7}" <<'PY' || { status=$?; return "${status}"; }
import errno, json, os, re, stat, subprocess, sys
prefix_fd = int(sys.argv[1])
prefix_device = int(sys.argv[2])
prefix_inode = int(sys.argv[3])
capture_fd = int(sys.argv[4])
expected_device = int(sys.argv[5])
expected_inode = int(sys.argv[6])
admission_validator = sys.argv[7]
refusal_validator = sys.argv[8]
expected_exe = sys.argv[9]
expected_address = sys.argv[10]
expected_target = sys.argv[11]
expected_case = sys.argv[12]
expected_worldspace = sys.argv[13]
expected_module_size = int(sys.argv[14])
expected_profile_id = sys.argv[15]
expected_profile_sha256 = sys.argv[16]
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
        # Skyrim appends its diagnostic log while the admission event is being
        # followed by the separate root rendezvous.  A bounded same-FD retry
        # handles that expected append race; malformed/truncated input still
        # refuses after the cap and the held descriptor remains authoritative.
        for _ in range(4):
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
            if os.fstat(fd).st_size == info.st_size:
                return b"".join(chunks)
            os.lseek(fd, 0, os.SEEK_SET)
        raise SystemExit(2)
    finally:
        os.close(fd)

def verify_output_object(file_fd, name, expected):
    info = os.fstat(file_fd)
    if not stat.S_ISREG(info.st_mode) or info.st_size != len(expected):
        raise SystemExit(2)
    os.lseek(file_fd, 0, os.SEEK_SET)
    chunks = []
    remaining = len(expected)
    while remaining:
        chunk = os.read(file_fd, remaining)
        if not chunk:
            raise SystemExit(2)
        chunks.append(chunk)
        remaining -= len(chunk)
    if b"".join(chunks) != expected or os.fstat(file_fd).st_size != len(expected):
        raise SystemExit(2)
    try:
        entry = os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    except OSError:
        raise SystemExit(2)
    if (not stat.S_ISREG(entry.st_mode) or entry.st_dev != info.st_dev or
            entry.st_ino != info.st_ino or entry.st_size != info.st_size):
        raise SystemExit(2)
    directory_info = os.fstat(capture_fd)
    if (not stat.S_ISDIR(directory_info.st_mode) or
            directory_info.st_dev != expected_device or
            directory_info.st_ino != expected_inode):
        raise SystemExit(2)

logs = []
for relative in log_candidates:
    content = read_regular(prefix_fd, relative, prefix_device, prefix_inode)
    if content is not None:
        logs.append((relative, content))
if len(logs) != 1:
    raise SystemExit(1)
records = []
refusal_records = []
prefix_re = re.compile(r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\] \[[A-Za-z]+\] (.*)$")
def no_duplicate_pairs(pairs):
    value = {}
    for key, item in pairs:
        if key in value:
            raise ValueError("duplicate JSON key")
        value[key] = item
    return value

for path, content in logs:
    try:
        lines = content.decode("utf-8", errors="strict").splitlines()
    except UnicodeDecodeError:
        raise SystemExit(2)
    for line in lines:
        match = prefix_re.fullmatch(line)
        if match is None:
            continue
        payload = match.group(1)
        if not payload.startswith("{"):
            continue
        try:
            value = json.loads(payload, object_pairs_hook=no_duplicate_pairs)
        except (json.JSONDecodeError, ValueError):
            raise SystemExit(2)
        if not isinstance(value, dict):
            raise SystemExit(2)
        event = value.get("event")
        if event in {"large-ref-merge-capture", "large-ref-merge-ready", "large-ref-merge-ready-map"} or (event == "large-ref-merge" and value.get("status") == "ready"):
            raise SystemExit(2)
        if event == "large-ref-merge-admission":
            records.append(value)
        if event == "large-ref-merge-refusal":
            refusal_records.append(value)

if records and refusal_records:
    raise SystemExit(2)
if len(records) > 1 or len(refusal_records) > 1:
    raise SystemExit(2)
if not records and not refusal_records:
    raise SystemExit(1)

capture_info = os.fstat(capture_fd)
if (not stat.S_ISDIR(capture_info.st_mode) or capture_info.st_dev != expected_device or
        capture_info.st_ino != expected_inode):
    raise SystemExit(2)
is_refusal = bool(refusal_records)
name = "refusal.jsonl" if is_refusal else "admission.jsonl"
record = refusal_records[0] if is_refusal else records[0]
payload = (json.dumps(record, separators=(",", ":")) + chr(10)).encode("utf-8")
fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=capture_fd)
try:
    offset = 0
    while offset < len(payload):
        count = os.write(fd, payload[offset:])
        if count <= 0:
            raise SystemExit(2)
        offset += count
    os.fsync(fd)
    os.set_inheritable(fd, True)
    validator_argv = [
        sys.executable,
        refusal_validator if is_refusal else admission_validator,
        "--refusal-fd" if is_refusal else "--admission-fd", str(fd),
        "--capture-device", str(expected_device),
        "--capture-inode", str(expected_inode),
        "--expected-exe-sha256", expected_exe,
        "--expected-address-library-sha256", expected_address,
        "--expected-target-input-sha256", expected_target,
        "--expected-case", expected_case,
        "--expected-worldspace", expected_worldspace,
        "--expected-module-size", str(expected_module_size),
        "--expected-profile-id", expected_profile_id,
        "--expected-profile-sha256", expected_profile_sha256,
    ]
    validator = subprocess.run(
        validator_argv,
        pass_fds=(fd, capture_fd),
        stdout=subprocess.DEVNULL,
        check=False,
    )
    if validator.returncode != 0:
        raise SystemExit(2)
    verify_output_object(fd, name, payload)
    if is_refusal:
        marker_fd = os.open(
            "RefusalSummary.json",
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
            0o600,
            dir_fd=capture_fd)
        try:
            marker = (b"{\"schema\":1,\"event\":\"large-ref-merge-refusal-summary\","
                      b"\"status\":\"blocked\",\"result\":\"refusal-validated\"}\n")
            offset = 0
            while offset < len(marker):
                count = os.write(marker_fd, marker[offset:])
                if count <= 0:
                    raise SystemExit(2)
                offset += count
            os.fsync(marker_fd)
            verify_output_object(marker_fd, "RefusalSummary.json", marker)
        finally:
            os.close(marker_fd)
        # Re-attest the refusal after the summary write. Neither object may be
        # replaced between validation and the status-3 return.
        verify_output_object(fd, name, payload)
        raise SystemExit(3)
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
    verify_output_object(fd, name, payload)
finally:
    os.close(fd)
PY
}
admission_found=0
refusal_found=0
for _ in $(seq 1 "${OBSERVER_ADMISSION_POLL_TICKS:-1200}"); do
    if poll_admission; then
        admission_found=1
        break
    else
        poll_status=$?
        if [[ "${poll_status}" == 3 ]]; then
            refusal_found=1
            break
        fi
        if [[ "${poll_status}" == 2 ]]; then
            echo "large-ref runtime emitted malformed, duplicate, or forbidden event" >&2
            exit 1
        fi
    fi
    if observer_child_reaped_or_gone "${launcher_pid}"; then
        break
    fi
    sleep "${OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS:-1}"
done
if [[ "${admission_found}" != 1 && "${refusal_found}" != 1 ]]; then
    echo "expected exactly one validated blocked admission or refusal event; preserving diagnostics" >&2
    exit 1
fi
if [[ "${refusal_found}" != 1 &&
    ( "${case_id}" == fixture-order-a || "${case_id}" == fixture-order-b ) ]]; then
    # The native event is held, but Wine may still reap a short-lived launcher
    # helper from the same service cgroup.  Let that bounded launch churn settle
    # before taking the exact member inventory; membership changes during the
    # census itself remain a refusal.
    sleep "${OBSERVER_ROOT_RENDEZVOUS_SETTLE_SECONDS:-2}"
    # Establish one conservative monotonic deadline before image hashing and
    # the first held-cgroup/proc census. Every census/ack invocation receives
    # this same deadline; the native hold remains authoritative for late
    # completion and never receives an intentional release after expiry.
    operation_deadline="$(python3 -c 'import time; print(f"{time.monotonic() + 18.0:.9f}")')"
    if [[ ! "${operation_deadline}" =~ ^[0-9]+\.[0-9]{9}$ ]]; then
        echo "root rendezvous monotonic deadline generation failed" >&2
        exit 1
    fi
    rendezvous_found=0
    cmdline_shape_refusal_found=0
    for _ in $(seq 1 "${OBSERVER_ROOT_RENDEZVOUS_POLL_TICKS:-900}"); do
        set +e
        python3 "${census_tool}" \
            --prefix-fd "${prefix_directory_fd}" \
            --prefix-device "${prefix_directory_device}" \
            --prefix-inode "${prefix_directory_inode}" \
            --capture-dir-fd "${capture_directory_fd}" \
            --capture-device "${capture_directory_device}" \
            --capture-inode "${capture_directory_inode}" \
            --cgroup-fd "${OBSERVER_CGROUP_DIR_FD}" \
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}" \
            --cgroup-inode "${OBSERVER_CGROUP_INODE}" \
            --staged-image "${overlay_game}/SkyrimSE.exe" \
            --staged-image-sha256 "${exe_hash}" \
            --expected-module-path "${expected_module_path}" \
            --expected-module-size "${staged_module_size}" \
            --expected-profile-id "${selected_proton_profile_id}" \
            --expected-profile-sha256 "${selected_proton_profile_sha256}" \
            --uid "$(id -u)" \
            --output-dir-fd "${capture_directory_fd}" \
            --output-name RootRendezvous.json \
            --runner-pid "$$" --runner-starttime "${runner_starttime}" \
            --release-dir-fd "${runtime_directory_fd}" \
            --release-name "${release_name}" \
            --expected-nonce "${operation_nonce}" \
            --expected-case "${case_id}" \
            --expected-exe "${exe_hash}" \
            --expected-address-library "${address_hash}" \
            --expected-target-input "${target_input_hash}" \
            --expected-release-path "${release_path_windows}" \
            --deadline-monotonic "${operation_deadline}" \
            --proc-root /proc
        rendezvous_status=$?
        set -e
        if [[ "${rendezvous_status}" == 0 ]]; then
            rendezvous_found=1
            break
        fi
        if [[ "${rendezvous_status}" == 3 ]]; then
            # Status 3 remains the ordinary census refusal contract.  A
            # Both diagnostic artifacts must validate: the historical shape
            # record and the root-mapping trigger identity. Neither promotes
            # ownership or creates a release path.
            set +e
            python3 "${cmdline_shape_validator}" \
                --capture-dir-fd "${capture_directory_fd}" \
                --capture-device "${capture_directory_device}" \
                --capture-inode "${capture_directory_inode}" \
                --expected-nonce "${operation_nonce}" \
                --expected-case "${case_id}" \
                --expected-worldspace "${worldspace}" \
                --expected-exe "${exe_hash}" \
                --expected-address-library "${address_hash}" \
                --expected-target-input "${target_input_hash}"
            cmdline_shape_status=$?
            set -e
            if [[ "${cmdline_shape_status}" == 0 ]]; then
                set +e
                python3 "${root_trigger_validator}" \
                    --capture-dir-fd "${capture_directory_fd}" \
                    --capture-device "${capture_directory_device}" \
                    --capture-inode "${capture_directory_inode}" \
                    --prefix-fd "${prefix_directory_fd}" \
                    --prefix-device "${prefix_directory_device}" \
                    --prefix-inode "${prefix_directory_inode}" \
                    --expected-nonce "${operation_nonce}" \
                    --expected-case "${case_id}" \
                    --expected-worldspace "${worldspace}" \
                    --expected-exe "${exe_hash}" \
                    --expected-address-library "${address_hash}" \
                    --expected-target-input "${target_input_hash}" \
                    --expected-module-size "${staged_module_size}" \
                    --expected-profile-id "${selected_proton_profile_id}" \
                    --expected-profile-sha256 "${selected_proton_profile_sha256}"
                root_trigger_status=$?
                set -e
                if [[ "${root_trigger_status}" != 0 ]]; then
                    echo "large-ref root census refused without a validated root-trigger identity artifact" >&2
                    exit 1
                fi
                cmdline_shape_refusal_found=1
                break
            fi
            if [[ "${cmdline_shape_status}" == 1 ]]; then
                echo "large-ref root rendezvous census refused without a cmdline-shape artifact" >&2
            else
                echo "large-ref root rendezvous cmdline-shape artifact was malformed or unsafe" >&2
            fi
            exit 1
        fi
        if [[ "${rendezvous_status}" != 1 ]]; then
            echo "large-ref root rendezvous census refused" >&2
            exit 1
        fi
        if observer_child_reaped_or_gone "${launcher_pid}"; then
            break
        fi
        sleep "${OBSERVER_ROOT_RENDEZVOUS_POLL_INTERVAL_SECONDS:-0.2}"
    done
    if [[ "${rendezvous_found}" != 1 && "${cmdline_shape_refusal_found}" != 1 ]]; then
        echo "fixture root rendezvous was not established before timeout" >&2
        exit 1
    fi
    if [[ "${cmdline_shape_refusal_found}" == 1 ]]; then
        echo "large-ref root census refused: stage=cmdline-shape reason=empty-argument; release/ack prohibited" >&2
    fi
    if [[ "${cmdline_shape_refusal_found}" != 1 ]]; then
        # Census success only publishes the nonce-bound release object. Native
        # success is accepted only after its separate strict acknowledgement is
        # observed and copied into an exclusive private artifact.
        ack_found=0
        for _ in $(seq 1 "${OBSERVER_ROOT_RELEASE_ACK_POLL_TICKS:-120}"); do
        set +e
        python3 "${census_tool}" \
            --prefix-fd "${prefix_directory_fd}" \
            --prefix-device "${prefix_directory_device}" \
            --prefix-inode "${prefix_directory_inode}" \
            --capture-dir-fd "${capture_directory_fd}" \
            --capture-device "${capture_directory_device}" \
            --capture-inode "${capture_directory_inode}" \
            --cgroup-fd "${OBSERVER_CGROUP_DIR_FD}" \
            --cgroup-device "${OBSERVER_CGROUP_DEVICE}" \
            --cgroup-inode "${OBSERVER_CGROUP_INODE}" \
            --staged-image "${overlay_game}/SkyrimSE.exe" \
            --staged-image-sha256 "${exe_hash}" \
            --expected-module-path "${expected_module_path}" \
            --expected-module-size "${staged_module_size}" \
            --expected-profile-id "${selected_proton_profile_id}" \
            --expected-profile-sha256 "${selected_proton_profile_sha256}" \
            --uid "$(id -u)" \
            --output-dir-fd "${capture_directory_fd}" \
            --output-name RootRendezvous.json \
            --runner-pid "$$" --runner-starttime "${runner_starttime}" \
            --expected-nonce "${operation_nonce}" \
            --expected-case "${case_id}" \
            --expected-exe "${exe_hash}" \
            --expected-address-library "${address_hash}" \
            --expected-target-input "${target_input_hash}" \
            --expected-release-path "${release_path_windows}" \
            --deadline-monotonic "${operation_deadline}" \
            --ack-only --ack-name RootReleaseAck.json \
            --proc-root /proc
            ack_status=$?
            set -e
            if [[ "${ack_status}" == 0 ]]; then
                ack_found=1
                break
            fi
            if [[ "${ack_status}" != 1 ]]; then
                echo "large-ref root release acknowledgement refused" >&2
                exit 1
            fi
            sleep "${OBSERVER_ROOT_RELEASE_ACK_POLL_INTERVAL_SECONDS:-0.1}"
        done
        if [[ "${ack_found}" != 1 ]]; then
            echo "native root release acknowledgement was not accepted before deadline" >&2
            exit 1
        fi
    fi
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
if [[ "${cmdline_shape_refusal_found:-0}" == 1 ]]; then
    echo "large-ref cmdline-shape refusal validated; preserving diagnostics and runtime root; no release/ack" >&2
    exit 3
fi
if [[ "${refusal_found}" == 1 ]]; then
    echo "large-ref runtime refusal validated; preserving diagnostics and runtime root" >&2
    exit 3
fi
runner_final_success=1
