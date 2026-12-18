#!/usr/bin/env bash
set -euo pipefail

# The offline paths are deliberately process-free.  Native launch is an
# explicit opt-in and reuses the reviewed exact-prefix lifecycle helpers.
usage() {
    echo "usage: $0 ROLE CAPTURE-DIRECTORY (--preflight|--stage-only|--launch) [--admission-test] [options]" >&2
    exit 2
}
[[ $# -ge 3 ]] || usage
original_args=("$@")
role="$1"; capture_input="$2"; shift 2
[[ "$role" =~ ^run-0[1-3]$ ]] || { echo "role must be exactly run-01, run-02, or run-03" >&2; exit 2; }
project_root="$(realpath -e -- "$(dirname "${BASH_SOURCE[0]}")/..")"
runner_tool="${project_root}/tools/run_land_texture_selection_v3_provenance.py"
normalizer="${project_root}/tools/normalize_land_texture_selection_v3_provenance.py"
source_game="${project_root}/Skyrim Special Edition"
dll_source="${project_root}/build/validation-win-land-v3-provenance/GrassOracle.dll"
address_library_source="/var/home/luke/Games/Skyrim Modded/mods/Address Library for SKSE Plugins/SKSE/Plugins/versionlib-1-6-1170-0.bin"
address_library_explicit=0
game_root_explicit=0; exe_hash_explicit=0; loader_hash_explicit=0
dll_explicit=0; dll_hash_explicit=0; address_hash_explicit=0
exe_sha256="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
loader_sha256="730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc"
dll_sha256="a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3"
address_sha256="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
activation_file=""; destination=""; runtime_input=""; mode=""; admission_test=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --preflight|--stage-only|--launch)
            [[ -z "$mode" ]] || { echo "conflicting mode" >&2; exit 2; }; mode="${1#--}"; shift ;;
        --admission-test)
            [[ "$admission_test" == 0 ]] || { echo "duplicate --admission-test" >&2; exit 2; }; admission_test=1; shift ;;
        --destination) [[ $# -ge 2 && -z "$destination" ]] || usage; destination="$2"; shift 2 ;;
        --runtime-root) [[ $# -ge 2 && -z "$runtime_input" ]] || usage; runtime_input="$2"; shift 2 ;;
        --activation-file) [[ $# -ge 2 && -z "$activation_file" ]] || usage; activation_file="$2"; shift 2 ;;
        --game-root) [[ $# -ge 2 ]] || usage; source_game="$2"; game_root_explicit=1; shift 2 ;;
        --game-exe-sha256) [[ $# -ge 2 ]] || usage; exe_sha256="$2"; exe_hash_explicit=1; shift 2 ;;
        --skse-loader-sha256) [[ $# -ge 2 ]] || usage; loader_sha256="$2"; loader_hash_explicit=1; shift 2 ;;
        --dll) [[ $# -ge 2 ]] || usage; dll_source="$2"; dll_explicit=1; shift 2 ;;
        --dll-sha256) [[ $# -ge 2 ]] || usage; dll_sha256="$2"; dll_hash_explicit=1; shift 2 ;;
        --address-library) [[ $# -ge 2 ]] || usage; address_library_source="$2"; address_library_explicit=1; shift 2 ;;
        --address-library-sha256) [[ $# -ge 2 ]] || usage; address_sha256="$2"; address_hash_explicit=1; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[[ -n "$mode" ]] || { echo "an explicit mode is required" >&2; exit 2; }
if (( admission_test )) && [[ "$mode" != launch ]]; then
    echo "--admission-test is only valid with --launch" >&2
    exit 2
fi
run_python() { python3 -I "$runner_tool" "$@"; }
verify_pinned_file() {
    run_python --validate-regular --source-path "$1" --expected-hash "$2" \
        --identity-label "$3" >/dev/null
}
for tool_input in "$runner_tool" "$normalizer"; do
    [[ -f "$tool_input" && ! -L "$tool_input" && "$(realpath -e -- "$tool_input")" == "$tool_input" ]] || {
        echo "runner tool identity is not canonical" >&2; exit 1;
    }
done

if [[ "$mode" == preflight ]]; then
    [[ -z "$destination$activation_file$runtime_input" ]] || { echo "preflight accepts no output paths" >&2; exit 2; }
    run_python --preflight --game-root "$source_game" \
        --game-exe-sha256 "$exe_sha256" --skse-loader-sha256 "$loader_sha256" \
        --dll "$dll_source" --dll-sha256 "$dll_sha256" \
        --address-library "$address_library_source" --address-library-sha256 "$address_sha256"
    exit $?
fi
if [[ "$mode" == stage-only ]]; then
    [[ -n "$destination" && -z "$runtime_input" && "$address_library_explicit" == 1 ]] || { echo "stage-only requires an overlay destination, explicit test input, and no runtime" >&2; exit 2; }
    stage_private_root="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
    stage_destination="$(realpath -e -- "$destination" 2>/dev/null || true)"
    stage_parent="$(realpath -e -- "$(dirname -- "$destination")" 2>/dev/null || true)"
    stage_leaf="$(basename -- "$destination")"
    stage_mode="$(stat -Lc '%a' "$stage_destination" 2>/dev/null || true)"
    stage_uid="$(stat -Lc '%u' "$stage_destination" 2>/dev/null || true)"
    steam_prefix="$(realpath -m -- /var/home/luke/.local/share/Steam/steamapps/compatdata/489830)"
    [[ "$stage_destination" == "$destination" && "$stage_parent" == "$stage_private_root" && "$stage_leaf" =~ ^land-v3-provenance-[A-Za-z0-9_-]+$ && -d "$stage_destination" && ! -L "$stage_destination" && "$stage_uid" == "$(id -u)" && "$stage_mode" =~ ^[0-7]+$ && $((8#$stage_mode & 18)) == 0 && "$stage_destination" != "$steam_prefix" && "$stage_destination" != "$steam_prefix/"* && "$steam_prefix" != "$stage_destination/"* ]] || {
        echo "stage destination must be an existing owner-only land-v3-provenance child of runtime/private" >&2; exit 2;
    }
    if [[ -n "$activation_file" ]]; then
        activation_parent="$(realpath -e -- "$(dirname -- "$activation_file")" 2>/dev/null || true)"
        [[ "$activation_file" == /* && "$activation_file" == "$stage_destination/"* && "$activation_parent" == "$stage_destination/"* && -d "$activation_parent" && ! -L "$activation_parent" ]] || {
            echo "stage activation must remain below the private stage destination" >&2; exit 2;
        }
    fi
    # No prefix, Proton, Wine, Steam, or game tree is accessed here.
    stage_args=(--stage-only --destination "$destination" --dll "$dll_source" --dll-sha256 "$dll_sha256" --address-library "$address_library_source" --address-library-sha256 "$address_sha256")
    [[ -z "$activation_file" ]] || stage_args+=(--activation-file "$activation_file")
    run_python "${stage_args[@]}"
    exit $?
fi
[[ -z "$destination$activation_file" && -n "$runtime_input" ]] || {
    echo "launch requires only caller-explicit --runtime-root" >&2; exit 2;
}
if (( game_root_explicit || exe_hash_explicit || loader_hash_explicit ||
    dll_explicit || dll_hash_explicit || address_library_explicit ||
    address_hash_explicit )); then
    echo "launch rejects identity/path overrides; use the pinned controlled inputs" >&2
    exit 2
fi

# Establish the immutable input identity before creating any private runtime
# or capture output. The launch path uses the same process-free admission
# contract exposed by --preflight.
run_python --preflight --game-root "$source_game" \
    --game-exe-sha256 "$exe_sha256" --skse-loader-sha256 "$loader_sha256" \
    --dll "$dll_source" --dll-sha256 "$dll_sha256" \
    --address-library "$address_library_source" --address-library-sha256 "$address_sha256" \
    >/dev/null

# This is an explicit, process-free test boundary for the launch admission
# branch. It exercises the canonical scanner initialization that the native
# branch uses, while stopping before cgroup/prefix/runtime setup. Inherited
# lowercase and uppercase values are deliberately overwritten here and in the
# native branch; neither can select a cleanup scanner.
initialize_land_lifecycle_tool_state() {
    observer_prefix_scan_tool="${project_root}/scripts/observer-prefix-process-scan.py"
    OBSERVER_PREFIX_SCAN_TOOL="${observer_prefix_scan_tool}"
}
if (( admission_test )); then
    initialize_land_lifecycle_tool_state
    [[ "$observer_prefix_scan_tool" == "$project_root/scripts/observer-prefix-process-scan.py" &&
        "$OBSERVER_PREFIX_SCAN_TOOL" == "$project_root/scripts/observer-prefix-process-scan.py" ]] || {
        echo "canonical prefix scanner admission failed" >&2
        exit 1
    }
    printf '%s\n' 'launch-admission-ready-no-runtime'
    exit 0
fi

# Native mode starts only after this explicit boundary.  The helper sources
# below own cgroup admission, descriptor-bound staging, and exact cleanup.
script_path="$(realpath -e -- "${BASH_SOURCE[0]}" 2>/dev/null || true)"
[[ -f "$script_path" && ! -L "$script_path" ]] || exit 1
source "${project_root}/scripts/observer-cgroup-scope.sh"
observer_scope_bootstrap "$script_path" "${original_args[@]}"
observer_scope_validate_and_hold || exit 1
source "${project_root}/scripts/observer-process-lifecycle.sh"
observer_enable_cgroup_scope || exit 1
observer_register_sensitive_fd "$OBSERVER_CGROUP_DIR_FD" || exit 1

captures_private_root="$(realpath -e -- "${project_root}/captures/private" 2>/dev/null || true)"
runtime_private_root="$(realpath -e -- "${project_root}/runtime/private" 2>/dev/null || true)"
private_root_uid="$(id -u)"
private_root_helper="${project_root}/scripts/observer-land-private-root.sh"
[[ -f "$private_root_helper" && ! -L "$private_root_helper" &&
    "$(realpath -e -- "$private_root_helper" 2>/dev/null || true)" == "$private_root_helper" ]] || exit 1
source "$private_root_helper"
captures_private_identity="$(observer_land_private_root_identity "$captures_private_root")"
runtime_private_identity="$(observer_land_private_root_identity "$runtime_private_root")"
observer_land_private_root_is_safe "$captures_private_root" "$captures_private_identity" "$private_root_uid" || exit 1
observer_land_private_root_is_safe "$runtime_private_root" "$runtime_private_identity" "$private_root_uid" || exit 1
exec {captures_private_root_fd}<"$captures_private_root"
exec {runtime_private_root_fd}<"$runtime_private_root"
observer_register_sensitive_fd "$captures_private_root_fd" || exit 1
observer_register_sensitive_fd "$runtime_private_root_fd" || exit 1
[[ "$(observer_land_private_root_identity "/proc/self/fd/$captures_private_root_fd")" == "$captures_private_identity" &&
    "$(observer_land_private_root_identity "/proc/self/fd/$runtime_private_root_fd")" == "$runtime_private_identity" ]] || exit 1
private_roots_still_held() {
    local captures_path_identity runtime_path_identity captures_fd_identity runtime_fd_identity
    captures_path_identity="$(observer_land_private_root_identity "$captures_private_root")"
    runtime_path_identity="$(observer_land_private_root_identity "$runtime_private_root")"
    captures_fd_identity="$(observer_land_private_root_identity "/proc/self/fd/$captures_private_root_fd")"
    runtime_fd_identity="$(observer_land_private_root_identity "/proc/self/fd/$runtime_private_root_fd")"
    [[ "$captures_path_identity" == "$captures_private_identity" &&
        "$runtime_path_identity" == "$runtime_private_identity" &&
        "$captures_fd_identity" == "$captures_private_identity" &&
        "$runtime_fd_identity" == "$runtime_private_identity" &&
        "$captures_path_identity" == "$captures_fd_identity" &&
        "$runtime_path_identity" == "$runtime_fd_identity" ]]
}
private_roots_still_held || exit 1
# A single owner-only advisory lock serializes every LAND native run.  The
# lock file itself is intentionally retained in the ignored private root so
# an interrupted process cannot leave a stale directory that blocks recovery;
# flock releases it with the owning process.
# This is the historical/global LAND lock shared with the frozen v2 runner.
# Keeping one identity across versions prevents concurrent Steam/Gamescope
# launches from colliding while preserving the v2 path unchanged.
native_lock="$runtime_private_root/.land-v2-native.lock"
observer_land_lock_is_safe "$native_lock" "$private_root_uid" || exit 1
umask 077
native_lock_before="$(stat -Lc '%d:%i:%f:%s:%u:%a' "$native_lock" 2>/dev/null || true)"
if [[ -n "$native_lock_before" ]]; then
    IFS=: read -r native_lock_device native_lock_inode native_lock_type native_lock_size native_lock_uid native_lock_mode <<<"$native_lock_before"
    [[ "$native_lock_uid" == "$private_root_uid" && "$native_lock_mode" =~ ^[0-7]+$ &&
        $((8#$native_lock_mode & 18)) == 0 ]] || exit 1
fi
exec {native_lock_fd}<>"$native_lock"
native_lock_fd_identity="$(stat -Lc '%d:%i:%f:%s:%u:%a' "/proc/self/fd/$native_lock_fd" 2>/dev/null || true)"
native_lock_path_identity="$(stat -Lc '%d:%i:%f:%s:%u:%a' "$native_lock" 2>/dev/null || true)"
IFS=: read -r native_lock_device native_lock_inode native_lock_type native_lock_size native_lock_uid native_lock_mode <<<"$native_lock_fd_identity"
[[ -f "$native_lock" && ! -L "$native_lock" && "$(realpath -e -- "$native_lock")" == "$native_lock" &&
    "$native_lock_fd_identity" == "$native_lock_path_identity" &&
    "$native_lock_uid" == "$private_root_uid" && "$native_lock_mode" =~ ^[0-7]+$ &&
    $((8#$native_lock_mode & 18)) == 0 &&
    ( -z "$native_lock_before" || "$native_lock_before" == "$native_lock_fd_identity" ) ]] || {
    echo "native lock path changed during descriptor admission" >&2; exit 1;
}
flock -n "$native_lock_fd" || { echo "another LAND native run is active" >&2; exit 2; }
observer_register_sensitive_fd "$native_lock_fd" || { echo "native lock descriptor registration failed" >&2; exit 1; }
private_roots_still_held || { echo "private root identity changed during lock admission" >&2; exit 1; }
capture_candidate="$capture_input"; [[ "$capture_candidate" == /* ]] || { echo "capture must be an absolute caller-explicit path" >&2; exit 2; }
capture_candidate_canonical="$(realpath -m -- "$capture_candidate")"
capture_parent="$(realpath -e -- "$(dirname -- "$capture_candidate")" 2>/dev/null || true)"; capture_leaf="$(basename -- "$capture_candidate")"
[[ "$capture_candidate_canonical" == "$capture_candidate" && "$capture_parent" == "$captures_private_root" && "$capture_leaf" =~ ^land-v3-provenance-[A-Za-z0-9_-]+$ && ! -e "$capture_candidate" && ! -L "$capture_candidate" ]] || {
    echo "capture must be a fresh land-v3-provenance child of captures/private" >&2; exit 1;
}
mkdir -m 700 -- "$capture_candidate"; capture_directory="$(realpath -e -- "$capture_candidate")"
private_roots_still_held || { echo "private root identity changed after capture creation" >&2; exit 1; }
exec {capture_directory_fd}<"$capture_directory"; observer_register_sensitive_fd "$capture_directory_fd" || exit 1
capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/$capture_directory_fd")"; capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/$capture_directory_fd")"
runtime_candidate="$runtime_input"; [[ "$runtime_candidate" == /* ]] || exit 1
runtime_candidate_canonical="$(realpath -m -- "$runtime_candidate")"
runtime_parent="$(realpath -e -- "$(dirname -- "$runtime_candidate")" 2>/dev/null || true)"; runtime_leaf="$(basename -- "$runtime_candidate")"
[[ "$runtime_candidate_canonical" == "$runtime_candidate" && "$runtime_parent" == "$runtime_private_root" && "$runtime_leaf" =~ ^land-v3-provenance-[A-Za-z0-9_-]+$ && ! -e "$runtime_candidate" && ! -L "$runtime_candidate" ]] || {
    echo "runtime must be a fresh land-v3-provenance child of runtime/private" >&2; exit 1;
}
mkdir -m 700 -- "$runtime_candidate"; runtime_root="$(realpath -e -- "$runtime_candidate")"
private_roots_still_held || { echo "private root identity changed after runtime creation" >&2; exit 1; }
exec {runtime_directory_fd}<"$runtime_root"; observer_register_sensitive_fd "$runtime_directory_fd" || exit 1
runtime_directory_device="$(stat -Lc '%d' "/proc/self/fd/$runtime_directory_fd")"; runtime_directory_inode="$(stat -Lc '%i' "/proc/self/fd/$runtime_directory_fd")"
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="$runtime_directory_fd" OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="$runtime_directory_device" OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="$runtime_directory_inode"
prefix_root="$runtime_root/compatdata"; prefix_pfx="$prefix_root/pfx"; overlay_game="$runtime_root/game-overlay"
mkdir -m 700 -- "$prefix_root" "$overlay_game" "$overlay_game/Data" "$overlay_game/Data/SKSE" "$overlay_game/Data/SKSE/Plugins"
source_game="$(realpath -e -- "$source_game")"; plugin_source="$dll_source"
for input in "$source_game/SkyrimSE.exe" "$source_game/skse64_loader.exe" "$plugin_source" "$address_library_source"; do
    [[ -f "$input" && ! -L "$input" && "$(realpath -e -- "$input")" == "$input" ]] || exit 1
done
[[ "$(sha256sum "$source_game/SkyrimSE.exe" | awk '{print $1}')" == "$exe_sha256" && "$(sha256sum "$source_game/skse64_loader.exe" | awk '{print $1}')" == "$loader_sha256" && "$(sha256sum "$plugin_source" | awk '{print $1}')" == "$dll_sha256" && "$(sha256sum "$address_library_source" | awk '{print $1}')" == "$address_sha256" ]] || exit 1
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
expected_headless_launcher_sha256="560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075"
profile_attestor="$project_root/tools/attest_selected_proton_profile.py"; headless_launcher="$project_root/scripts/launch-headless-fixture.sh"
[[ -f "$profile_attestor" && ! -L "$profile_attestor" && "$(realpath -e -- "$profile_attestor")" == "$profile_attestor" && -f "$headless_launcher" && ! -L "$headless_launcher" && "$(realpath -e -- "$headless_launcher")" == "$headless_launcher" ]] || exit 1
[[ "$(sha256sum "$profile_attestor" | awk '{print $1}')" == "$expected_profile_attestor_sha256" && "$(sha256sum "$headless_launcher" | awk '{print $1}')" == "560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075" ]] || exit 1
proton_root="/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0"; proton_bin="$proton_root/proton"; wineserver_bin="$proton_root/files/bin/wineserver"; wine64_bin="$proton_root/files/bin/wine64"; ntdll_unix_bin="$proton_root/files/lib/wine/x86_64-unix/ntdll.so"; ntdll_windows_bin="$proton_root/files/lib/wine/x86_64-windows/ntdll.dll"
steamclient64_source="/var/home/luke/.local/share/Steam/linux64/steamclient.so"; steamclient32_source="/var/home/luke/.local/share/Steam/linux32/steamclient.so"
steamclient64_sha256="abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7"; steamclient32_sha256="79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b"
steamclient64_size=46520512; steamclient32_size=48880896
expected_proton_sha256="f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"
expected_wineserver_sha256="e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149"
expected_wine64_sha256="0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35"
expected_ntdll_unix_sha256="fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3"
expected_ntdll_windows_sha256="99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f"
for input in "$proton_bin" "$wineserver_bin" "$wine64_bin" "$ntdll_unix_bin" "$ntdll_windows_bin"; do [[ -f "$input" && ! -L "$input" && "$(realpath -e -- "$input")" == "$input" ]] || exit 1; done
[[ "$(sha256sum "$proton_bin" | awk '{print $1}')" == "$expected_proton_sha256" && "$(sha256sum "$wineserver_bin" | awk '{print $1}')" == "$expected_wineserver_sha256" && "$(sha256sum "$wine64_bin" | awk '{print $1}')" == "$expected_wine64_sha256" && "$(sha256sum "$ntdll_unix_bin" | awk '{print $1}')" == "$expected_ntdll_unix_sha256" && "$(sha256sum "$ntdll_windows_bin" | awk '{print $1}')" == "$expected_ntdll_windows_sha256" ]] || exit 1
verify_pinned_file "$proton_bin" "$expected_proton_sha256" proton-script
verify_pinned_file "$wineserver_bin" "$expected_wineserver_sha256" wineserver
verify_pinned_file "$wine64_bin" "$expected_wine64_sha256" wine64
verify_pinned_file "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" ntdll-unix
verify_pinned_file "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" ntdll-windows
verify_pinned_file "$profile_attestor" "$expected_profile_attestor_sha256" profile-attestor
verify_pinned_file "$headless_launcher" "$expected_headless_launcher_sha256" headless-launcher
verify_pinned_steam_client() {
    run_python --validate-regular --source-path "$1" --expected-hash "$2" \
        --expected-size "$3" --identity-label "$4" >/dev/null
}
windows_overlay="Z:${overlay_game//\//\\}\\"
overlay_plugins_directory="$overlay_game/Data/SKSE/Plugins"; overlay_plugin="$overlay_plugins_directory/GrassOracle.dll"; overlay_address_library="$overlay_plugins_directory/versionlib-1-6-1170-0.bin"
gamescope_bin="/usr/bin/gamescope"; expected_gamescope_sha256="b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082"
plugin_source_hash_before="$dll_sha256"; actual_address_library_hash="$address_sha256"
prelaunch_setup_only=0; prelaunch_staging_only=0; controlled_trace_mode=0; controlled_model_stage_mode=0; capture_loaded_window=0; diagnose_process_ownership=0; external_capture_complete=1
launcher_pid=""; launcher_uid=""; launcher_starttime=""; external_capture_pid=""; external_capture_starttime=""; external_error=""; external_metadata=""; external_mode=""
runner_final_success=0; OBSERVER_RUNNER_CLEANUP_DONE=0; OBSERVER_RUNNER_CLEANUP_RUNNING=0; OBSERVER_RUNNER_CLEANUP_STATUS=125; OBSERVER_PREFIX_INITIALIZED=0
prefix_directory_fd=""; prefix_directory_device=""; prefix_directory_inode=""
native_outcome_writer="$project_root/tools/write_collision_native_outcome.py"; native_outcome_writer_sha256="4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b"; prelaunch_setup_writer="$project_root/tools/write_collision_prelaunch_setup.py"; prelaunch_setup_writer_sha256="86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"; cleanup_evidence_writer="$project_root/tools/write_observer_cleanup_failure.py"; registry_query_validator="$project_root/tools/validate_collision_registry_query.py"; registry_transport_tool="$project_root/tools/run_collision_registry_transport.py"; capture_manifest_tool="$project_root/tools/write_collision_capture_manifest.py"; capture_validation_tool="$project_root/tools/validate_collision_capture.py"; expected_registry_validator_sha256="3967bc3af8685e90fbe12f9cd2a9572324ce24d532f46aa9a10bc6f844c0fca1"; expected_registry_transport_sha256="5e304114bd1b466b70e2696846cb0d5875efd82736d7a62ce5f36ccc8ebfddd0"; expected_capture_manifest_sha256="9e8c87f0c0d6371044a2cf1fc437ba30407180f5132305ea813a965423c1bad5"; expected_capture_validation_sha256="3552b32e17a3bda40e9a5460c7c96d09d5ab49d0638e1ef088f41b178319a28d"
initialize_land_lifecycle_tool_state
documents="$prefix_pfx/drive_c/users/steamuser/Documents"; log_file="$documents/My Games/Skyrim.INI/SKSE/GrassOracle.log"; activation_parent="$prefix_pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition"
proton_log_directory="$capture_directory/proton-logs"
proton_home="$runtime_root/home"; mkdir -m 700 -- "$proton_home" "$proton_log_directory"
bounded_xdg_runtime_dir=""
if [[ -n "${XDG_RUNTIME_DIR:-}" && "${XDG_RUNTIME_DIR}" == /* &&
    "$(realpath -e -- "${XDG_RUNTIME_DIR}" 2>/dev/null || true)" == "${XDG_RUNTIME_DIR}" &&
    -d "${XDG_RUNTIME_DIR}" && ! -L "${XDG_RUNTIME_DIR}" ]]; then
    xdg_runtime_owner="$(stat -Lc '%u' "${XDG_RUNTIME_DIR}" 2>/dev/null || true)"
    xdg_runtime_mode="$(stat -Lc '%a' "${XDG_RUNTIME_DIR}" 2>/dev/null || true)"
    if [[ "${xdg_runtime_owner}" == "$(id -u)" && "${xdg_runtime_mode}" =~ ^[0-7]+$ &&
        $((8#${xdg_runtime_mode} & 18)) == 0 ]]; then
        bounded_xdg_runtime_dir="${XDG_RUNTIME_DIR}"
    fi
fi
proton_env=(env -i HOME="$proton_home" USER=steamuser LOGNAME=steamuser PATH="/usr/bin:/bin" LC_ALL=C LANG=C TERM=dumb SHELL=/bin/bash STEAM_COMPAT_DATA_PATH="$prefix_root" WINEPREFIX="$prefix_pfx" STEAM_COMPAT_CLIENT_INSTALL_PATH="/var/home/luke/.local/share/Steam" STEAM_COMPAT_APP_ID=489830 SteamAppId=489830 SteamGameId=489830 PROTON_LOG=1 PROTON_LOG_DIR="$proton_log_directory" OGC_SELECTED_PROTON_SCRIPT="$proton_bin" OGC_SELECTED_PROTON_WINESERVER="$wineserver_bin" OGC_SELECTED_PROTON_WINE64="$wine64_bin" OGC_SELECTED_PROTON_NTDLL_UNIX="$ntdll_unix_bin" OGC_SELECTED_PROTON_NTDLL_WINDOWS="$ntdll_windows_bin" OGC_SELECTED_PROTON_PROFILE_ID=ogc.selected-proton-10.0-5-input-v1 OGC_SELECTED_PROTON_PROFILE_SHA256=e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7 GRASS_ORACLE_MODE=land-texture-v3-provenance GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256=975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890 GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID=ogc-land-texture-selection-plugin-v3 GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256=587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2 GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE=120978 GRASS_ORACLE_LAND_TEXTURE_CONTRACT=ogc-land-texture-selection-staging-v3-provenance GRASS_ORACLE_LAND_TEXTURE_PLUGIN=OgcLandTextureSelectionFixtureV3.esp GRASS_ORACLE_LAND_TEXTURE_ROLE="$role" GRASS_ORACLE_LAND_TEXTURE_RUN_ID="$role")
[[ -z "$bounded_xdg_runtime_dir" ]] || proton_env+=(XDG_RUNTIME_DIR="$bounded_xdg_runtime_dir")

# Every cleanup/lifecycle variable and tool identity is initialized before the
# shared source installs EXIT/INT/TERM traps.  In particular this precedes the
# first profile/prefix process below.
for lifecycle_input in \
    "${project_root}/scripts/observer-collision-runner-lifecycle.sh" \
    "${project_root}/scripts/observer-collision-prelaunch-setup.sh"; do
    [[ -f "$lifecycle_input" && ! -L "$lifecycle_input" &&
    "$(realpath -e -- "$lifecycle_input")" == "$lifecycle_input" ]] || exit 1
done
OBSERVER_NATIVE_OUTCOME_ENABLED=1
source "${project_root}/scripts/observer-collision-runner-lifecycle.sh"
source "${project_root}/scripts/observer-collision-prelaunch-setup.sh"
observer_native_outcome_set_progress admission admission-failed

# Proton's regular `run` path loads lsteamclient through the private HOME.
# Stage the exact authenticated Steam client inputs before the first
# prefix/profile process.  Keeping `run` (rather than `runinprefix`) preserves
# CompatData.setup_prefix() for this probe and for the later registry/game
# verbs.
if ! verify_pinned_steam_client "$steamclient64_source" "$steamclient64_sha256" "$steamclient64_size" steamclient64-source ||
   ! verify_pinned_steam_client "$steamclient32_source" "$steamclient32_sha256" "$steamclient32_size" steamclient32-source ||
   ! run_python --stage-steam-client --destination "$proton_home" \
       --steamclient64 "$steamclient64_source" --steamclient64-sha256 "$steamclient64_sha256" \
       --steamclient64-size "$steamclient64_size" \
       --steamclient32 "$steamclient32_source" --steamclient32-sha256 "$steamclient32_sha256" \
       --steamclient32-size "$steamclient32_size" >/dev/null ||
   ! run_python --validate-steam-client --destination "$proton_home" \
       --steamclient64-sha256 "$steamclient64_sha256" --steamclient64-size "$steamclient64_size" \
       --steamclient32-sha256 "$steamclient32_sha256" --steamclient32-size "$steamclient32_size" >/dev/null; then
    observer_native_outcome_set_progress admission staging-failed || true
    exit 1
fi
private_roots_still_held || { echo "private root identity changed during Steam-client staging" >&2; exit 1; }

prefix_setup_status=0; observer_collision_prelaunch_prefix_init || prefix_setup_status="$?"; [[ "$prefix_setup_status" == 0 && -d "$prefix_pfx" && ! -L "$prefix_pfx" ]] || exit 1
OBSERVER_PREFIX_INITIALIZED=1; exec {prefix_directory_fd}<"$prefix_pfx"; observer_register_sensitive_fd "$prefix_directory_fd" || exit 1
prefix_directory_device="$(stat -Lc '%d' "/proc/self/fd/$prefix_directory_fd")"; prefix_directory_inode="$(stat -Lc '%i' "/proc/self/fd/$prefix_directory_fd")"
observer_prefix_scope_is_safe "$runtime_root" "$prefix_root" "$prefix_pfx" || exit 1
steam_prefix="$(realpath -m -- /var/home/luke/.local/share/Steam/steamapps/compatdata/489830)"; prefix_pfx_canonical="$(realpath -e -- "$prefix_pfx")"
[[ "$prefix_pfx_canonical" == "$runtime_root/"* && "$runtime_root" != "$steam_prefix" && "$runtime_root" != "$steam_prefix/"* && "$steam_prefix" != "$runtime_root/"* ]] || exit 1
mkdir -m 700 -- "$capture_directory/proton-logs" 2>/dev/null || true
mkdir -m 700 -p -- "$prefix_pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition"
for private_path in "$prefix_pfx" "$prefix_pfx/drive_c" "$prefix_pfx/drive_c/users" "$prefix_pfx/drive_c/users/steamuser" "$prefix_pfx/drive_c/users/steamuser/AppData" "$prefix_pfx/drive_c/users/steamuser/AppData/Local" "$activation_parent"; do
    [[ -d "$private_path" && ! -L "$private_path" && "$(realpath -e -- "$private_path")" == "$private_path" ]] || exit 1
done
# The registry add/query phase is another Proton-backed boundary. Recheck
# both canonical sources and the private HOME surface immediately before it;
# a successful prefix init does not authorize a later pathname replacement.
if ! verify_pinned_steam_client "$steamclient64_source" "$steamclient64_sha256" "$steamclient64_size" steamclient64-source ||
   ! verify_pinned_steam_client "$steamclient32_source" "$steamclient32_sha256" "$steamclient32_size" steamclient32-source ||
   ! run_python --validate-steam-client --destination "$proton_home" \
       --steamclient64-sha256 "$steamclient64_sha256" --steamclient64-size "$steamclient64_size" \
       --steamclient32-sha256 "$steamclient32_sha256" --steamclient32-size "$steamclient32_size" >/dev/null; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
observer_collision_prelaunch_registry_and_stage || exit 1
if ! run_python --fixture-only --destination "$overlay_game" >/dev/null; then
    observer_native_outcome_set_progress admission staging-failed || true; exit 1
fi
activation_path="$prefix_pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
if ! run_python --activation-only --activation-file "$activation_path" >/dev/null; then
    observer_native_outcome_set_progress admission staging-failed || true; exit 1
fi
[[ "$(sha256sum "$overlay_game/Data/OgcLandTextureSelectionFixtureV3.esp" | awk '{print $1}')" == "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2" ]] || { observer_native_outcome_set_progress admission staging-failed || true; exit 1; }
# Revalidate all held source identities after prefix/overlay staging and just
# before the first runtime process could be started.
if ! run_python --preflight --game-root "$source_game" \
    --game-exe-sha256 "$exe_sha256" --skse-loader-sha256 "$loader_sha256" \
    --dll "$dll_source" --dll-sha256 "$dll_sha256" \
    --address-library "$address_library_source" --address-library-sha256 "$address_sha256" \
    >/dev/null; then
    observer_native_outcome_set_progress admission staging-failed || true
    exit 1
fi
if ! verify_pinned_steam_client "$steamclient64_source" "$steamclient64_sha256" "$steamclient64_size" steamclient64-source ||
   ! verify_pinned_steam_client "$steamclient32_source" "$steamclient32_sha256" "$steamclient32_size" steamclient32-source ||
   ! run_python --validate-steam-client --destination "$proton_home" \
       --steamclient64-sha256 "$steamclient64_sha256" --steamclient64-size "$steamclient64_size" \
       --steamclient32-sha256 "$steamclient32_sha256" --steamclient32-size "$steamclient32_size" >/dev/null; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
verify_pinned_file "$proton_bin" "$expected_proton_sha256" proton-script
verify_pinned_file "$wineserver_bin" "$expected_wineserver_sha256" wineserver
verify_pinned_file "$wine64_bin" "$expected_wine64_sha256" wine64
verify_pinned_file "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" ntdll-unix
verify_pinned_file "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" ntdll-windows
if ! run_python --validate-staged-overlay --overlay "$overlay_game" \
    --game-root "$source_game" --prefix "$prefix_pfx" --activation-file "$activation_path" \
    --staged-game-exe-sha256 "$exe_sha256" --staged-loader-sha256 "$loader_sha256" \
    --staged-plugin-sha256 "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2" \
    --staged-dll-sha256 "$dll_sha256" --staged-address-library-sha256 "$address_sha256" \
    --profile-attestor "$profile_attestor" --profile-attestor-sha256 "$expected_profile_attestor_sha256" \
    --headless-launcher "$headless_launcher" --headless-launcher-sha256 "$expected_headless_launcher_sha256" \
    --gamescope "$gamescope_bin" --gamescope-sha256 "$expected_gamescope_sha256" >/dev/null; then
    observer_native_outcome_set_progress admission staging-failed || true
    exit 1
fi
observer_native_outcome_set_progress launch launch-failed
# Keep one hermetic allowlist at the Gamescope boundary.  It is the same
# authenticated Proton/profile/LAND environment used by the child; Gamescope
# may append its own display/session variables after `--`.  Do not put a second
# env -i in the child argv, or those generated variables are discarded.
gamescope_env=("${proton_env[@]}")
( cd "$overlay_game"; observer_exec_without_sensitive_fds "${gamescope_env[@]}" "$gamescope_bin" --backend headless --output-width 854 --output-height 480 --nested-width 854 --nested-height 480 --nested-refresh 30 -- /usr/bin/bash "$headless_launcher" "$profile_attestor" "$expected_profile_attestor_sha256" "$overlay_game" "$log_file" ) >"$capture_directory/gamescope.log" 2>&1 & launcher_pid="$!"
launcher_starttime="$(observer_process_starttime "$launcher_pid" || true)"; [[ "$launcher_starttime" =~ ^[0-9]+$ ]] || exit 1; observer_native_outcome_set_progress native-log native-log-missing
terminal_seen=0; for _ in $(seq 1 180); do if [[ -f "$log_file" ]] && grep -q land-texture-observation-terminal-v3-provenance "$log_file"; then terminal_seen=1; break; fi; observer_child_reaped_or_gone "$launcher_pid" && break; sleep 1; done
if [[ "$terminal_seen" != 1 ]]; then
    observer_native_outcome_set_progress native-log native-log-missing || true
    exit 1
fi
raw_log="$capture_directory/GrassOracle.raw.log"
if ! run_python --hold-log --source "$log_file" --destination "$raw_log" >/dev/null; then
    observer_native_outcome_set_progress native-log native-log-unreadable || true
    exit 1
fi
observer_runner_cleanup 0 || exit 1; observer_finalize_collision_retention_once || exit 1
# Input identity is checked once more after exact-prefix cleanup and before
# accepting/normalizing the held terminal output.
if ! run_python --preflight --game-root "$source_game" \
    --game-exe-sha256 "$exe_sha256" --skse-loader-sha256 "$loader_sha256" \
    --dll "$dll_source" --dll-sha256 "$dll_sha256" \
    --address-library "$address_library_source" --address-library-sha256 "$address_sha256" \
    >/dev/null; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_steam_client "$steamclient64_source" "$steamclient64_sha256" "$steamclient64_size" steamclient64-source ||
   ! verify_pinned_steam_client "$steamclient32_source" "$steamclient32_sha256" "$steamclient32_size" steamclient32-source ||
   ! run_python --validate-steam-client --destination "$proton_home" \
       --steamclient64-sha256 "$steamclient64_sha256" --steamclient64-size "$steamclient64_size" \
       --steamclient32-sha256 "$steamclient32_sha256" --steamclient32-size "$steamclient32_size" >/dev/null; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_file "$proton_bin" "$expected_proton_sha256" proton-script; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_file "$wineserver_bin" "$expected_wineserver_sha256" wineserver; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_file "$wine64_bin" "$expected_wine64_sha256" wine64; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_file "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" ntdll-unix; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! verify_pinned_file "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" ntdll-windows; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
if ! run_python --validate-staged-overlay --overlay "$overlay_game" \
    --game-root "$source_game" --prefix "$prefix_pfx" --activation-file "$activation_path" \
    --staged-game-exe-sha256 "$exe_sha256" --staged-loader-sha256 "$loader_sha256" \
    --staged-plugin-sha256 "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2" \
    --staged-dll-sha256 "$dll_sha256" --staged-address-library-sha256 "$address_sha256" \
    --profile-attestor "$profile_attestor" --profile-attestor-sha256 "$expected_profile_attestor_sha256" \
    --headless-launcher "$headless_launcher" --headless-launcher-sha256 "$expected_headless_launcher_sha256" \
    --gamescope "$gamescope_bin" --gamescope-sha256 "$expected_gamescope_sha256" >/dev/null; then
    observer_native_outcome_set_progress admission staged-surface-failed || true
    exit 1
fi
terminal_json="$capture_directory/LandTerminal.json"
if ! terminal_payload="$(python3 -I "$normalizer" --terminal --input "$raw_log" --expected-run "$role" --validate-only)"; then
    observer_native_outcome_set_progress native-log native-log-refused || true
    exit 1
fi
if ! terminal_status="$(printf '%s\n' "$terminal_payload" | python3 -c 'import json,sys; print(json.load(sys.stdin)["status"])')"; then
    observer_native_outcome_set_progress native-log native-log-refused || true
    exit 1
fi
if [[ "$terminal_status" != complete ]]; then
    observer_native_outcome_set_progress native-log native-log-refused || true
    echo "LAND probe ended in typed refusal; no observations promoted" >&2
    exit 1
fi
if ! printf '%s\n' "$terminal_payload" | python3 -I "$normalizer" --publish-validated --output "$terminal_json"; then
    observer_native_outcome_set_progress publication publication-failed || true
    exit 1
fi
if ! envelope_payload="$(python3 -I "$normalizer" --input "$raw_log" --validate-only)"; then
    observer_native_outcome_set_progress native-log native-log-refused || true
    exit 1
fi
if ! printf '%s\n' "$envelope_payload" | python3 -I "$normalizer" --publish-validated --output "$capture_directory/LandEnvelope.json"; then
    observer_native_outcome_set_progress publication publication-failed || true
    exit 1
fi
runner_final_success=1; echo "LAND texture v3 provenance native run completed: $capture_directory"
