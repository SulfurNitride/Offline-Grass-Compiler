#!/usr/bin/env bash
set -euo pipefail

# v7 is the final bounded content discriminator. This runner owns one future
# controlled lifecycle but remains review-gated: --fake-child exercises the
# complete shell/normalizer boundary offline; a real child requires the
# explicit --review-approved token and is never started by repository tests.

usage() {
    echo "usage: $0 ROLE CAPTURE-DIRECTORY (--preflight|--stage-only|--finalize|--launch) [options]" >&2
    exit 2
}
[[ $# -ge 3 ]] || usage
role="$1"; capture_directory="$2"; shift 2
[[ "$role" =~ ^run-0[1-3]$ ]] || { echo "role must be run-01, run-02, or run-03" >&2; exit 2; }
project_root="$(realpath -e -- "$(dirname "${BASH_SOURCE[0]}")/..")"
runner_tool="${project_root}/tools/run_land_texture_selection_v7.py"
normalizer="${project_root}/tools/normalize_land_texture_selection_v7.py"
asset_generator="${project_root}/tools/generate_land_texture_selection_assets_v7.py"
overlay_tool="${project_root}/tools/stage_land_texture_selection_v7_overlay.py"
fake_child="${project_root}/tools/fake_land_texture_selection_v7_child.py"
lifecycle_writer="${project_root}/tools/write_land_texture_selection_v7_lifecycle.py"
runner_outcome_writer="${project_root}/tools/write_land_texture_selection_v7_runner_outcome.py"
finalizer="${project_root}/scripts/observer-land-v7-finalization.sh"
root_helper="${project_root}/tools/hold_land_texture_root.py"
source_game="${project_root}/Skyrim Special Edition"
dll_source="${project_root}/build/validation-win-land-v7/GrassOracle.dll"
package_source="${project_root}/build/validation-win-land-v7/dist/GrassOracle-0.3.76.zip"
address_library_source="/var/home/luke/Games/Skyrim Modded/mods/Address Library for SKSE Plugins/SKSE/Plugins/versionlib-1-6-1170-0.bin"
mode=""; destination=""; runtime_root=""; raw_log=""; fake_child_mode=""; fake_descendant_mode="none"; fake_hang_seconds="0"; review_approved=0; admission_test=0; identity_override=0
test_outcome_writer=""; test_lifecycle_writer=""; test_root_replacement=""; test_root_swap=""
runtime_root_public=""; capture_directory_public=""; runtime_root_descriptor=""; capture_directory_descriptor=""
dll_sha256="e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360"; dll_size=1516032
package_sha256="d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b"; package_size=518116
address_sha256="c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"; address_size=795129
exe_sha256="c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
loader_sha256="730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc"
artifact_sha256="833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953"; artifact_size=121344
fixture_name="OgcLandTextureSelectionFixtureV7.esp"
manifest_sha256="7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57"
proton_bin="/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0/proton"
proton_sha256="f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"
steamclient64_source="/var/home/luke/.local/share/Steam/linux64/steamclient.so"
steamclient32_source="/var/home/luke/.local/share/Steam/linux32/steamclient.so"
steamclient64_sha256="abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7"; steamclient64_size=46520512
steamclient32_sha256="79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b"; steamclient32_size=48880896
expected_profile_attestor_sha256="d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
profile_attestor="${project_root}/tools/attest_selected_proton_profile.py"
expected_wineserver_sha256="e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149"
expected_wine64_sha256="0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35"
expected_ntdll_unix_sha256="fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3"
expected_ntdll_windows_sha256="99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f"
expected_headless_launcher_sha256="560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075"
proton_size=88099
profile_attestor_size=13413
headless_launcher_size=3284
gamescope_size=3396272
wineserver_size=729712
wine64_size=16904
ntdll_unix_size=725048
ntdll_windows_size=1121318
headless_launcher="${project_root}/scripts/launch-headless-fixture.sh"
gamescope_bin="/usr/bin/gamescope"
expected_gamescope_sha256="b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082"
wineserver_bin="$(dirname -- "$proton_bin")/files/bin/wineserver"
wine64_bin="$(dirname -- "$proton_bin")/files/bin/wine64"
ntdll_unix_bin="$(dirname -- "$proton_bin")/files/lib/wine/x86_64-unix/ntdll.so"
ntdll_windows_bin="$(dirname -- "$proton_bin")/files/lib/wine/x86_64-windows/ntdll.dll"
registry_query_validator="${project_root}/tools/validate_collision_registry_query.py"
registry_transport_tool="${project_root}/tools/run_collision_registry_transport.py"
expected_registry_validator_sha256="3967bc3af8685e90fbe12f9cd2a9572324ce24d532f46aa9a10bc6f844c0fca1"
expected_registry_transport_sha256="5e304114bd1b466b70e2696846cb0d5875efd82736d7a62ce5f36ccc8ebfddd0"
prelaunch_setup_writer="${project_root}/tools/write_collision_prelaunch_setup.py"
prelaunch_setup_writer_sha256="86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"
while [[ $# -gt 0 ]]; do
    case "$1" in
        --preflight|--stage-only|--finalize|--launch) [[ -z "$mode" ]] || usage; mode="${1#--}"; shift ;;
        --destination) [[ $# -ge 2 && -z "$destination" ]] || usage; destination="$2"; shift 2 ;;
        --runtime-root) [[ $# -ge 2 && -z "$runtime_root" ]] || usage; runtime_root="$2"; shift 2 ;;
        --raw-log) [[ $# -ge 2 && -z "$raw_log" ]] || usage; raw_log="$2"; shift 2 ;;
        --game-root) [[ $# -ge 2 ]] || usage; source_game="$2"; identity_override=1; shift 2 ;;
        --dll) [[ $# -ge 2 ]] || usage; dll_source="$2"; identity_override=1; shift 2 ;;
        --dll-sha256) [[ $# -ge 2 ]] || usage; dll_sha256="$2"; identity_override=1; shift 2 ;;
        --address-library) [[ $# -ge 2 ]] || usage; address_library_source="$2"; identity_override=1; shift 2 ;;
        --address-library-sha256) [[ $# -ge 2 ]] || usage; address_sha256="$2"; identity_override=1; shift 2 ;;
        --fake-child) [[ $# -ge 2 && -z "$fake_child_mode" && "$2" =~ ^(complete|refused|malformed|exit-before-log)$ ]] || usage; fake_child_mode="$2"; shift 2 ;;
        --fake-descendant) [[ $# -ge 2 && "$2" =~ ^(none|outlive|unrelated)$ ]] || usage; fake_descendant_mode="$2"; shift 2 ;;
        --fake-hang-seconds) [[ $# -ge 2 && "$2" =~ ^[0-9]+([.][0-9]+)?$ ]] || usage; fake_hang_seconds="$2"; shift 2 ;;
        --review-approved) [[ "$review_approved" == 0 ]] || usage; review_approved=1; shift ;;
        --admission-test) [[ "$admission_test" == 0 ]] || usage; admission_test=1; shift ;;
        --test-outcome-writer) [[ $# -ge 2 && -z "$test_outcome_writer" ]] || usage; test_outcome_writer="$2"; shift 2 ;;
        --test-lifecycle-writer) [[ $# -ge 2 && -z "$test_lifecycle_writer" ]] || usage; test_lifecycle_writer="$2"; shift 2 ;;
        --test-root-replacement) [[ $# -ge 2 && -z "$test_root_replacement" && "$2" =~ ^(runtime|capture)$ ]] || usage; test_root_replacement="$2"; shift 2 ;;
        --test-root-swap) [[ $# -ge 2 && -z "$test_root_swap" && "$2" =~ ^(runtime-staging|capture-staging|runtime-child|capture-child|capture-publication)$ ]] || usage; test_root_swap="$2"; shift 2 ;;
        *) usage ;;
    esac
done
[[ -n "$mode" ]] || usage
if [[ -n "$test_outcome_writer$test_lifecycle_writer$test_root_replacement$test_root_swap" && -z "$fake_child_mode" ]]; then
    echo "v7 test hooks require --fake-child" >&2
    exit 2
fi
[[ -z "$test_outcome_writer" ]] || runner_outcome_writer="$test_outcome_writer"
[[ -z "$test_lifecycle_writer" ]] || lifecycle_writer="$test_lifecycle_writer"
for tool_input in "$runner_tool" "$normalizer" "$asset_generator" "$overlay_tool" "$fake_child" "$lifecycle_writer" "$runner_outcome_writer" "$finalizer" "$root_helper" \
    "${project_root}/scripts/observer-collision-runner-lifecycle.sh" \
    "${project_root}/scripts/observer-collision-prelaunch-setup.sh"; do
    [[ -f "$tool_input" && ! -L "$tool_input" && "$(realpath -e -- "$tool_input")" == "$tool_input" ]] || { echo "v7 tool identity refused" >&2; exit 1; }
done
run_python() { python3 -I "$runner_tool" "$@"; }
verify_pinned_file() {
    local path="$1" expected="$2" size="$3" mode_value="$4" label="$5"
    run_python --validate-regular --source-path "$path" --expected-hash "$expected" \
        --expected-size "$size" --expected-mode "$mode_value" --identity-label "$label" >/dev/null || return 1
    [[ "$(stat -Lc '%a' "$path" 2>/dev/null || true)" == "$mode_value" ]]
}
verify_source_inputs() {
    verify_pinned_file "$dll_source" "$dll_sha256" "$dll_size" 755 dll
    verify_pinned_file "$package_source" "$package_sha256" "$package_size" 644 package
    verify_pinned_file "$address_library_source" "$address_sha256" "$address_size" 644 address-library
}
verify_pinned_dependency() {
    local path="$1" expected="$2" mode_value="$3" label="$4" size_value="$5" owner_uid="${6:-$(id -u)}"
    local validation_args=(--validate-regular --source-path "$path"
        --expected-hash "$expected" --identity-label "$label"
        --expected-size "$size_value" --expected-mode "$mode_value")
    [[ -z "$owner_uid" ]] || validation_args+=(--owner-uid "$owner_uid")
    run_python "${validation_args[@]}" >/dev/null || return 1
    [[ "$(stat -Lc '%a' "$path" 2>/dev/null || true)" == "$mode_value" ]]
}
validate_private_parent() {
    local parent="$1"
    [[ -d "$parent" && ! -L "$parent" && "$(realpath -e -- "$parent")" == "$parent" && "$(stat -Lc '%u:%a' "$parent")" == "$(id -u):700" ]]
}
root_leaf_valid() {
    local leaf="$(basename -- "$1")"
    [[ "$leaf" =~ ^land-v7-${role}-[A-Za-z0-9]([A-Za-z0-9_-]*[A-Za-z0-9])?$ ]]
}
root_path_valid() {
    local path="$1" parent="$2"
    [[ "$path" == /* && "$(realpath -m -- "$path")" == "$path" && "$(dirname -- "$path")" == "$parent" ]] || return 1
    root_leaf_valid "$path"
}
root_pair_valid() {
    root_path_valid "$runtime_root" "$private_root" || return 1
    root_path_valid "$capture_directory" "$captures_root" || return 1
    [[ "$(basename -- "$runtime_root")" == "$(basename -- "$capture_directory")" ]]
}
replace_held_root_for_test() {
    local kind="$1" path original
    case "$kind" in
        runtime) path="$runtime_root" ;;
        capture) path="$capture_directory" ;;
        *) return 2 ;;
    esac
    original="${path}.post-auth-original"
    [[ -d "$path" && ! -L "$path" && ! -e "$original" && ! -L "$original" ]] || return 1
    mv -- "$path" "$original" || return 1
    mkdir -m 700 -- "$path" || return 1
}
declare -A created_root_identities=()
create_fresh_root() {
    local path="$1" parent="$2" label="$3"
    validate_private_parent "$parent" || { echo "$label parent refused" >&2; return 1; }
    root_path_valid "$path" "$parent" || { echo "$label path must be canonical land-v7-*" >&2; return 1; }
    [[ ! -e "$path" && ! -L "$path" ]] || { echo "$label root must not pre-exist" >&2; return 1; }
    local parent_identity parent_fd_identity
    parent_identity="$(stat -Lc '%d:%i:%u:%a' "$parent")"
    local parent_device parent_inode
    IFS=: read -r parent_device parent_inode _ _ <<<"$parent_identity"
    exec {fresh_parent_fd}<"$parent"
    parent_fd_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$fresh_parent_fd")"
    [[ "$parent_identity" == "$parent_fd_identity" ]] || { exec {fresh_parent_fd}<&-; return 1; }
    local leaf="${path##*/}"
    local child_identity
    child_identity="$(python3 -I "$root_helper" --create --parent-fd "$fresh_parent_fd" \
        --parent-device "$parent_device" --parent-inode "$parent_inode" \
        --leaf "$leaf" 2>/dev/null || true)"
    [[ "$child_identity" =~ ^[0-9]+:[0-9]+:$(id -u):700$ ]] || { echo "$label fresh mkdir/hold refused" >&2; exec {fresh_parent_fd}<&-; return 1; }
    [[ "$(stat -Lc '%d:%i:%u:%a' "$parent")" == "$parent_identity" && "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$fresh_parent_fd")" == "$parent_identity" ]] || { exec {fresh_parent_fd}<&-; return 1; }
    [[ ! -L "$path" && ! -L "/proc/self/fd/$fresh_parent_fd/$leaf" ]] || { exec {fresh_parent_fd}<&-; return 1; }
    created_root_identities["$path"]="$child_identity"
    if [[ "$test_root_replacement" == "$label" ]]; then
        local original="${path}.created-original"
        mv -- "$path" "$original" || { exec {fresh_parent_fd}<&-; return 1; }
        mkdir -m 700 -- "/proc/self/fd/$fresh_parent_fd/$leaf" || { exec {fresh_parent_fd}<&-; return 1; }
    fi
    exec {fresh_parent_fd}<&-
    [[ -d "$path" && ! -L "$path" && "$(realpath -e -- "$path")" == "$path" && "$(stat -Lc '%u:%a' "$path")" == "$(id -u):700" ]] || return 1
    [[ -z "$(find "$path" -mindepth 1 -maxdepth 1 -print -quit)" ]] || { echo "$label root not empty" >&2; return 1; }
    return 0
}
root_identity=""
hold_root() {
    local path="$1" parent_fd="$2" expected="${created_root_identities[$1]:-}" leaf="${1##*/}"
    local parent_device parent_inode
    IFS=: read -r parent_device parent_inode _ _ <<<"$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$parent_fd" 2>/dev/null || true)"
    [[ -n "$expected" && ! -L "$path" ]] || return 1
    [[ "$expected" == "$(python3 -I "$root_helper" --verify "$expected" --parent-fd "$parent_fd" \
        --parent-device "$parent_device" --parent-inode "$parent_inode" --leaf "$leaf" 2>/dev/null || true)" ]] || return 1
    exec {opened_root_fd}<"/proc/self/fd/$parent_fd/$leaf"
    if [[ -L "$path" || -L "/proc/self/fd/$parent_fd/$leaf" ||
          "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$opened_root_fd" 2>/dev/null || true)" != "$expected" ||
          "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$parent_fd/$leaf" 2>/dev/null || true)" != "$expected" ]]; then
        exec {opened_root_fd}<&-
        return 1
    fi
    root_identity="$expected"
    root_fd="$opened_root_fd"
}
hold_capture_root() {
    local path="$1" parent_fd="$2" expected="${created_root_identities[$1]:-}" leaf="${1##*/}"
    local parent_device parent_inode
    IFS=: read -r parent_device parent_inode _ _ <<<"$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$parent_fd" 2>/dev/null || true)"
    [[ -n "$expected" && ! -L "$path" ]] || return 1
    [[ "$expected" == "$(python3 -I "$root_helper" --verify "$expected" --parent-fd "$parent_fd" \
        --parent-device "$parent_device" --parent-inode "$parent_inode" --leaf "$leaf" 2>/dev/null || true)" ]] || return 1
    exec {opened_capture_fd}<"/proc/self/fd/$parent_fd/$leaf"
    if [[ -L "$path" || -L "/proc/self/fd/$parent_fd/$leaf" ||
          "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$opened_capture_fd" 2>/dev/null || true)" != "$expected" ||
          "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$parent_fd/$leaf" 2>/dev/null || true)" != "$expected" ]]; then
        exec {opened_capture_fd}<&-
        return 1
    fi
    capture_identity="$expected"
    capture_fd="$opened_capture_fd"
    capture_directory_fd="$opened_capture_fd"
    capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/$opened_capture_fd")"
    capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/$opened_capture_fd")"
    capture_publication_boundary
}
root_still_held() {
    local path="$1" public_path="${runtime_root_public:-$1}"; [[ -d "$public_path" && ! -L "$public_path" && "$(realpath -e -- "$public_path" 2>/dev/null || true)" == "$public_path" &&
        "$(stat -Lc '%d:%i:%u:%a' "$public_path" 2>/dev/null || true)" == "$root_identity" &&
        "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$root_fd" 2>/dev/null || true)" == "$root_identity" ]]
}
capture_publication_boundary() {
    local public_capture="${capture_directory_public:-$capture_directory}"
    [[ "${capture_directory_fd:-}" =~ ^[1-9][0-9]*$ && -n "${capture_identity:-}" &&
       -n "${capture_directory_device:-}" && -n "${capture_directory_inode:-}" ]] || return 1
    [[ -d "$public_capture" && ! -L "$public_capture" &&
       "$(realpath -e -- "$public_capture" 2>/dev/null || true)" == "$public_capture" ]] || return 1
    local path_identity fd_identity
    path_identity="$(stat -Lc '%d:%i:%u:%a' "$public_capture" 2>/dev/null || true)"
    fd_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$capture_directory_fd" 2>/dev/null || true)"
    [[ "$path_identity" == "$capture_identity" && "$fd_identity" == "$capture_identity" &&
       "$(stat -Lc '%d' "/proc/self/fd/$capture_directory_fd" 2>/dev/null || true)" == "$capture_directory_device" &&
       "$(stat -Lc '%i' "/proc/self/fd/$capture_directory_fd" 2>/dev/null || true)" == "$capture_directory_inode" ]]
}
acquire_land_lock() {
    # This is the exact canonical lock boundary used by frozen v2/v6.  The
    # lock lives below runtime/private so every LAND version contends on one
    # inode; the project-root lock used by the interrupted v7 path was a
    # separate namespace and therefore did not serialize versions.
    local lock_path="$runtime_private_root/.land-v2-native.lock"
    observer_land_lock_is_safe "$lock_path" "$private_root_uid" || {
        echo "global LAND lock identity refused" >&2; return 1;
    }
    umask 077
    native_lock_before="$(stat -Lc '%d:%i:%f:%s:%u:%a' "$lock_path" 2>/dev/null || true)"
    if [[ -n "$native_lock_before" ]]; then
        IFS=: read -r native_lock_device native_lock_inode native_lock_type native_lock_size native_lock_uid native_lock_mode <<<"$native_lock_before"
        [[ "$native_lock_uid" == "$private_root_uid" && "$native_lock_mode" =~ ^[0-7]+$ &&
            $((8#$native_lock_mode & 18)) == 0 ]] || return 1
    fi
    exec {native_lock_fd}<>"$lock_path"
    native_lock_fd_identity="$(stat -Lc '%d:%i:%f:%s:%u:%a' "/proc/self/fd/$native_lock_fd" 2>/dev/null || true)"
    native_lock_path_identity="$(stat -Lc '%d:%i:%f:%s:%u:%a' "$lock_path" 2>/dev/null || true)"
    IFS=: read -r native_lock_device native_lock_inode native_lock_type native_lock_size native_lock_uid native_lock_mode <<<"$native_lock_fd_identity"
    [[ -f "$lock_path" && ! -L "$lock_path" && "$(realpath -e -- "$lock_path")" == "$lock_path" &&
        "$native_lock_fd_identity" == "$native_lock_path_identity" &&
        "$native_lock_uid" == "$private_root_uid" && "$native_lock_mode" =~ ^[0-7]+$ &&
        $((8#$native_lock_mode & 18)) == 0 &&
        ( -z "$native_lock_before" || "$native_lock_before" == "$native_lock_fd_identity" ) ]] || {
        echo "global LAND lock path changed during descriptor admission" >&2; return 1;
    }
    flock -n "$native_lock_fd" || { echo "global LAND lock is busy" >&2; return 1; }
    if declare -F observer_register_sensitive_fd >/dev/null 2>&1; then
        observer_register_sensitive_fd "$native_lock_fd" || return 1
    fi
    private_roots_still_held || {
        echo "private root identity changed during lock admission" >&2; return 1;
    }
}
validate_overlay() {
    run_python --validate-v7-overlay --overlay "${overlay_root:-$runtime_root}" --staged-dll-sha256 "$dll_sha256" --staged-address-library-sha256 "$address_sha256" >/dev/null
}
build_game_overlay() {
    python3 -I "$overlay_tool" --build --runtime-root "${runtime_root_descriptor:-$runtime_root}" --game-root "$source_game" \
        --activation-file "$activation_file"
}
validate_game_overlay() {
    python3 -I "$overlay_tool" --validate --runtime-root "${runtime_root_descriptor:-$runtime_root}" --game-root "$source_game" \
        --fixture-sha256 "$artifact_sha256" --dll-sha256 "$dll_sha256" \
        --address-library-sha256 "$address_sha256" --game-exe-sha256 "$exe_sha256" \
        --skse-loader-sha256 "$loader_sha256" --activation-file "$activation_file" >/dev/null
}
validate_authenticated_launch_surface() {
    validate_game_overlay || return 1
    [[ -z "$fake_child_mode" ]] || return 0
    verify_pinned_dependency "$proton_bin" "$proton_sha256" 755 proton-script "$proton_size" || return 1
    verify_pinned_dependency "$profile_attestor" "$expected_profile_attestor_sha256" 755 profile-attestor "$profile_attestor_size" || return 1
    verify_pinned_dependency "$headless_launcher" "$expected_headless_launcher_sha256" 644 headless-launcher "$headless_launcher_size" || return 1
    verify_pinned_dependency "$gamescope_bin" "$expected_gamescope_sha256" 755 gamescope "$gamescope_size" 0 || return 1
    verify_pinned_dependency "$wineserver_bin" "$expected_wineserver_sha256" 755 wineserver "$wineserver_size" || return 1
    verify_pinned_dependency "$wine64_bin" "$expected_wine64_sha256" 755 wine64 "$wine64_size" || return 1
    verify_pinned_dependency "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" 555 ntdll-unix "$ntdll_unix_size" || return 1
    verify_pinned_dependency "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" 555 ntdll-windows "$ntdll_windows_size" || return 1
    verify_pinned_file "$steamclient64_source" "$steamclient64_sha256" "$steamclient64_size" 755 steamclient64-source || return 1
    verify_pinned_file "$steamclient32_source" "$steamclient32_sha256" "$steamclient32_size" 755 steamclient32-source || return 1
    run_python --validate-steam-client --destination "${runtime_root_descriptor:-$runtime_root}/home" \
        --steamclient64-sha256 "$steamclient64_sha256" --steamclient64-size "$steamclient64_size" \
        --steamclient32-sha256 "$steamclient32_sha256" --steamclient32-size "$steamclient32_size" >/dev/null || return 1
    run_python --validate-staged-overlay --overlay "$overlay_root" \
        --game-root "$source_game" --prefix "$prefix_pfx" --activation-file "$activation_file" \
        --staged-game-exe-sha256 "$exe_sha256" --staged-loader-sha256 "$loader_sha256" \
        --staged-plugin-sha256 "$artifact_sha256" --staged-dll-sha256 "$dll_sha256" \
        --staged-address-library-sha256 "$address_sha256" \
        --profile-attestor "$profile_attestor" --profile-attestor-sha256 "$expected_profile_attestor_sha256" \
        --headless-launcher "$headless_launcher" --headless-launcher-sha256 "$expected_headless_launcher_sha256" \
        --gamescope "$gamescope_bin" --gamescope-sha256 "$expected_gamescope_sha256" >/dev/null
}
load_environment_contract() {
    local line key
    local -a expected_keys=(
        GRASS_ORACLE_MODE
        GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256
        GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID
        GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256
        GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE
        GRASS_ORACLE_LAND_TEXTURE_CONTRACT
        GRASS_ORACLE_LAND_TEXTURE_PLUGIN
        GRASS_ORACLE_LAND_TEXTURE_ROLE
        GRASS_ORACLE_LAND_TEXTURE_RUN_ID
    )
    local -A seen_keys=()
    land_contract_env=()
    while IFS= read -r line; do
        [[ "$line" =~ ^[A-Z0-9_]+=([^[:cntrl:]]*)$ ]] || return 1
        key="${line%%=*}"
        [[ -z "${seen_keys[$key]+present}" ]] || return 1
        seen_keys["$key"]=1
        land_contract_env+=("$line")
    done < <(run_python --environment-contract --run-id "$role")
    [[ "${#land_contract_env[@]}" == "${#expected_keys[@]}" ]] || return 1
    for key in "${expected_keys[@]}"; do
        [[ -n "${seen_keys[$key]+present}" ]] || return 1
    done
    return 0
}
publish_lifecycle() {
    local terminal_status="$1" child_status="$2" cleanup_status="$3" retention_status="$4" finalizer_status="$5" result_status="$6" survivor_count="$7"
    local public_capture="${capture_directory_public:-$capture_directory}"
    capture_publication_boundary || return 1
    python3 -I "$lifecycle_writer" --output "$public_capture/LandLifecycle.json" \
        --directory-fd "$capture_directory_fd" --directory-device "$capture_directory_device" --directory-inode "$capture_directory_inode" \
        --role "$role" --mode "$([[ -n "$fake_child_mode" ]] && echo fake || echo real)" \
        --terminal-status "$terminal_status" --child-status "$child_status" --cleanup-status "$cleanup_status" \
        --retention-status "$retention_status" --finalizer-status "$finalizer_status" \
        --assets-generation-verified --assets-staged-verified --assets-prelaunch-verified \
        --assets-after-child-verified --assets-after-cleanup-verified --roots-fresh --survivor-count "$survivor_count" --status "$result_status" \
        --launch-stage "$launch_stage" --child-exit-status "$child_exit_status" --no-retry || return 1
    capture_publication_boundary || return 1
}
publish_runner_outcome() {
    local failure="$1" stage="$2"
    local public_capture="${capture_directory_public:-$capture_directory}"
    local output_mode="real"
    [[ -z "$fake_child_mode" ]] || output_mode="fake"
    capture_publication_boundary || return 1
    local -a writer_args=(
        --terminal-output "$public_capture/LandTerminal.json"
        --envelope-output "$public_capture/LandEnvelope.json"
        --directory-fd "$capture_directory_fd"
        --directory-device "$capture_directory_device"
        --directory-inode "$capture_directory_inode"
        --role "$role" --mode "$output_mode"
        --status malformed --failure "$failure" --launch-stage "$stage"
        --child-status "$child_status" --child-exit-status "$child_exit_status"
        --cleanup-status "$cleanup_status" --retention-status "$retention_status"
        --finalizer-status "$finalizer_status" --survivor-count "$survivor_count"
        --no-retry
    )
    /usr/bin/python3 -I "$runner_outcome_writer" "${writer_args[@]}"
    local writer_rc=$?
    [[ "$writer_rc" == 0 ]] || return 1
    capture_publication_boundary || return 1
}
if [[ "$mode" == preflight ]]; then
    [[ -z "$destination$runtime_root$raw_log$fake_child_mode" && "$fake_descendant_mode" == none && "$fake_hang_seconds" == 0 ]] || usage
    verify_source_inputs
    run_python --preflight --game-root "$source_game" --game-exe-sha256 "$exe_sha256" --skse-loader-sha256 "$loader_sha256" \
        --dll "$dll_source" --dll-sha256 "$dll_sha256" --address-library "$address_library_source" --address-library-sha256 "$address_sha256"
    exit $?
fi
if [[ "$mode" == finalize ]]; then
    [[ -n "$raw_log" && -z "$destination$runtime_root$fake_child_mode" ]] || usage
    [[ -d "$capture_directory" && ! -L "$capture_directory" && "$(realpath -e -- "$capture_directory")" == "$capture_directory" && "$(stat -Lc '%u:%a' "$capture_directory")" == "$(id -u):700" ]] || exit 2
    [[ -f "$raw_log" && ! -L "$raw_log" && "$(realpath -e -- "$raw_log")" == "$raw_log" && "$(realpath -e -- "$(dirname -- "$raw_log")")" == "$capture_directory" && "$(stat -Lc '%a' "$raw_log")" == 600 ]] || exit 2
    capture_directory_public="$capture_directory"
    exec {capture_fd}<"$capture_directory"
    capture_directory_fd="$capture_fd"
    supervisor_pid="$$"
    capture_directory_descriptor="/proc/${supervisor_pid}/fd/${capture_fd}"
    [[ "$(stat -Lc '%d:%i:%u:%a' "$capture_directory_descriptor" 2>/dev/null || true)" == "$(stat -Lc '%d:%i:%u:%a' "$capture_directory")" ]] || exit 2
    capture_identity="$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$capture_fd")"
    capture_directory_device="$(stat -Lc '%d' "/proc/self/fd/$capture_fd")"
    capture_directory_inode="$(stat -Lc '%i' "/proc/self/fd/$capture_fd")"
    capture_publication_boundary || exit 2
    raw_log_public="$raw_log"
    raw_log="$capture_directory_descriptor/$(basename -- "$raw_log_public")"
    terminal_json="$capture_directory_descriptor/LandTerminal.json"; runner_final_success=0
    source "$finalizer"
    capture_publication_boundary || exit 2
    set +e
    observer_finalize_land_v7_terminal
    finalizer_rc=$?
    set -e
    if [[ "$finalizer_rc" == 0 ]]; then
        capture_publication_boundary || exit 1
        exit 0
    fi
    if [[ "$finalizer_rc" == 1 ]]; then
        # rc=1 is reserved for a fully durable, validated native refusal.
        capture_publication_boundary || exit 1
        exit 1
    fi
    # Invalid/missing-native content must still leave a durable, typed
    # terminal-first runner outcome.  It is not a native refusal and carries
    # no observations or native identity.
    if [[ ! -e "$capture_directory_descriptor/LandTerminal.json" &&
          ! -L "$capture_directory_descriptor/LandTerminal.json" ]]; then
        capture_publication_boundary || exit 1
        if ! python3 -I "$runner_outcome_writer" \
            --terminal-output "$capture_directory_public/LandTerminal.json" \
            --envelope-output "$capture_directory_public/LandEnvelope.json" \
            --directory-fd "$capture_directory_fd" --directory-device "$capture_directory_device" --directory-inode "$capture_directory_inode" \
            --role "$role" --mode real --status malformed --failure native-log-invalid \
            --launch-stage finalization --child-status not-started --child-exit-status null \
            --cleanup-status not-needed --retention-status retained-verified \
            --finalizer-status malformed --survivor-count 0 --no-retry; then
            # A failure to publish the runner's fallback terminal/envelope is
            # a separate publication-integrity result, never native refusal.
            exit 4
        fi
        capture_publication_boundary || exit 1
    fi
    # A terminal/envelope publication or validation failure is never a native
    # refusal and cannot produce lifecycle evidence.
    exit "$finalizer_rc"
fi
[[ "$mode" == stage-only || "$mode" == launch ]] || usage
[[ "$identity_override" == 0 ]] || { echo "v7 stage/launch rejects identity overrides" >&2; exit 2; }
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
if declare -F observer_register_sensitive_fd >/dev/null 2>&1; then
    observer_register_sensitive_fd "$captures_private_root_fd" || exit 1
    observer_register_sensitive_fd "$runtime_private_root_fd" || exit 1
fi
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
private_root="$runtime_private_root"
captures_root="$captures_private_root"
validate_private_parent "$private_root"; validate_private_parent "$captures_root"
verify_source_inputs
if [[ "$mode" == stage-only ]]; then
    [[ -n "$destination" && -z "$runtime_root$raw_log$fake_child_mode" && "$fake_descendant_mode" == none && "$fake_hang_seconds" == 0 ]] || usage
else
    [[ -n "$runtime_root" && -z "$destination$raw_log" ]] || { echo "launch requires --runtime-root and no stage-only paths" >&2; exit 2; }
    [[ -z "$fake_descendant_mode" || "$fake_descendant_mode" == none || -n "$fake_child_mode" ]] || usage
    [[ "$fake_hang_seconds" == 0 || -n "$fake_child_mode" ]] || usage
    if [[ "$admission_test" == 0 && -z "$fake_child_mode" && "$review_approved" != 1 ]]; then
        echo "land-texture-v7 launch-review-required-independent-approval" >&2
        exit 3
    fi
    root_pair_valid || { echo "runtime/capture roots must share the bound role name" >&2; exit 2; }
    if [[ -z "$fake_child_mode" ]]; then
        verify_pinned_dependency "$proton_bin" "$proton_sha256" 755 proton-script "$proton_size" || exit 1
        run_python --preflight --game-root "$source_game" --game-exe-sha256 "$exe_sha256" \
            --skse-loader-sha256 "$loader_sha256" --dll "$dll_source" --dll-sha256 "$dll_sha256" \
            --address-library "$address_library_source" --address-library-sha256 "$address_sha256" >/dev/null
        load_environment_contract || exit 1
    fi
fi
if [[ "$mode" == launch && "$admission_test" == 0 && -z "$fake_child_mode" ]]; then
    script_path="$(realpath -e -- "${BASH_SOURCE[0]}")"
    if [[ "${OBSERVER_SCOPE_INNER:-0}" != 1 ]]; then
        source "${project_root}/scripts/observer-cgroup-scope.sh"
        observer_scope_bootstrap "$script_path" "$role" "$capture_directory" --launch \
            --runtime-root "$runtime_root" --review-approved
        exit $?
    fi
    source "${project_root}/scripts/observer-cgroup-scope.sh"
    observer_scope_validate_and_hold || exit 1
    source "${project_root}/scripts/observer-process-lifecycle.sh"
    source "${project_root}/scripts/observer-collision-runner-lifecycle.sh"
    source "${project_root}/scripts/observer-collision-prelaunch-setup.sh"
    OBSERVER_NATIVE_OUTCOME_ENABLED=1
    observer_enable_cgroup_scope || exit 1
    OBSERVER_PREFIX_SCAN_TOOL="${project_root}/scripts/observer-prefix-process-scan.py"
    export OBSERVER_PREFIX_SCAN_TOOL
fi
[[ "$admission_test" == 0 || "$mode" == launch ]] || { echo "--admission-test requires --launch" >&2; exit 2; }
if [[ "$mode" == launch && "$admission_test" == 1 ]]; then
    run_python --preflight --dll "$dll_source" --dll-sha256 "$dll_sha256" >/dev/null
    umask 077
    acquire_land_lock || exit 1
    echo "launch-admission-ready-no-runtime"
    exit 0
fi
umask 077
acquire_land_lock || exit 1
validate_private_parent "$private_root"; validate_private_parent "$captures_root"
if [[ "$mode" == stage-only ]]; then
    create_fresh_root "$destination" "$private_root" stage || exit 2
    runtime_root="$destination"
    hold_root "$runtime_root" "$runtime_private_root_fd" || exit 1
    runtime_root_public="$runtime_root"
    supervisor_pid="$$"
    runtime_root_descriptor="/proc/${supervisor_pid}/fd/${root_fd}"
    [[ "$(stat -Lc '%d:%i:%u:%a' "$runtime_root_descriptor" 2>/dev/null || true)" == "$root_identity" ]] || exit 1
    overlay_root="$runtime_root_descriptor"
    run_python --stage-only --destination "$runtime_root_descriptor" --dll "$dll_source" --dll-sha256 "$dll_sha256" \
        --address-library "$address_library_source" --address-library-sha256 "$address_sha256" || exit 1
    validate_overlay || exit 1
    root_still_held "$runtime_root" || exit 1
    echo "land-texture-v7 staged-fresh-no-launch"
    exit 0
fi
root_pair_valid || { echo "runtime/capture roots must share the bound role name" >&2; exit 2; }
create_fresh_root "$runtime_root" "$private_root" runtime || exit 2
create_fresh_root "$capture_directory" "$captures_root" capture || exit 2
hold_root "$runtime_root" "$runtime_private_root_fd" || exit 1
hold_capture_root "$capture_directory" "$captures_private_root_fd" || exit 1
runtime_root_public="$runtime_root"
capture_directory_public="$capture_directory"
supervisor_pid="$$"
runtime_root_descriptor="/proc/${supervisor_pid}/fd/${root_fd}"
capture_directory_descriptor="/proc/${supervisor_pid}/fd/${capture_fd}"
[[ "$(stat -Lc '%d:%i:%u:%a' "$runtime_root_descriptor" 2>/dev/null || true)" == "$root_identity" &&
   "$(stat -Lc '%d:%i:%u:%a' "$capture_directory_descriptor" 2>/dev/null || true)" == "$capture_identity" ]] || exit 1
OBSERVER_DESCRIPTOR_BOUND_ROOTS=1
OBSERVER_DESCRIPTOR_SUPERVISOR_PID="$supervisor_pid"
OBSERVER_DESCRIPTOR_RUNTIME_FD="$root_fd"
OBSERVER_DESCRIPTOR_RUNTIME_DEVICE="$(stat -Lc '%d' "$runtime_root_descriptor")"
OBSERVER_DESCRIPTOR_RUNTIME_INODE="$(stat -Lc '%i' "$runtime_root_descriptor")"
OBSERVER_DESCRIPTOR_RUNTIME_ROOT="$runtime_root_descriptor"
OBSERVER_DESCRIPTOR_DATA_PATH="$runtime_root_descriptor/compatdata"
OBSERVER_DESCRIPTOR_PREFIX_PATH="$runtime_root_descriptor/compatdata/pfx"
OBSERVER_DESCRIPTOR_PUBLIC_RUNTIME_ROOT="$runtime_root_public"
OBSERVER_CAPTURE_DIRECTORY_DESCRIPTOR="$capture_directory_descriptor"
overlay_root="$runtime_root_descriptor/game-overlay"
prefix_root="$runtime_root_descriptor/compatdata"
prefix_pfx="$prefix_root/pfx"
activation_file="$prefix_pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
windows_overlay="Z:${overlay_root//\//\\}\\"
# Independent deterministic-generator checkpoint before any stage write.
run_python --preflight --dll "$dll_source" --dll-sha256 "$dll_sha256" >/dev/null
build_game_overlay || exit 1
if [[ "$test_root_swap" == runtime-staging ]]; then
    replace_held_root_for_test runtime || exit 1
elif [[ "$test_root_swap" == capture-staging ]]; then
    replace_held_root_for_test capture || exit 1
fi
root_still_held "$runtime_root" || exit 1
# The shared v6 setup bridge and every v7 publisher use this exact held
# capture descriptor.  No publication is allowed to reopen a pathname-only
# directory after this point.
capture_publication_boundary || exit 1
if declare -F observer_register_sensitive_fd >/dev/null 2>&1; then
    observer_register_sensitive_fd "$capture_directory_fd" || exit 1
fi
if [[ "${OBSERVER_SCOPE_INNER:-0}" == 1 || -n "$fake_child_mode" ]]; then
    if [[ "${OBSERVER_SCOPE_INNER:-0}" != 1 ]]; then
        source "${project_root}/scripts/observer-process-lifecycle.sh"
        OBSERVER_PREFIX_INITIALIZED=0
        OBSERVER_CGROUP_SCOPE_ENABLED=0
    fi
    observer_register_sensitive_fd "$root_fd" || exit 1
    observer_register_sensitive_fd "$capture_fd" || exit 1
    export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD="$root_fd"
    export OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE="$(stat -Lc '%d' "/proc/self/fd/$root_fd")"
    export OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE="$(stat -Lc '%i' "/proc/self/fd/$root_fd")"
fi
# The preflight rebuilds and independently parses the three deterministic DDS
# payloads before staging/child launch.
run_python --preflight --dll "$dll_source" --dll-sha256 "$dll_sha256" >/dev/null
verify_source_inputs
if [[ -z "$fake_child_mode" ]]; then
    verify_pinned_dependency "$proton_bin" "$proton_sha256" 755 proton-script "$proton_size" || exit 1
    verify_pinned_dependency "$profile_attestor" "$expected_profile_attestor_sha256" 755 profile-attestor "$profile_attestor_size" || exit 1
    verify_pinned_dependency "$headless_launcher" "$expected_headless_launcher_sha256" 644 headless-launcher "$headless_launcher_size" || exit 1
    verify_pinned_dependency "$gamescope_bin" "$expected_gamescope_sha256" 755 gamescope "$gamescope_size" 0 || exit 1
    verify_pinned_dependency "$wineserver_bin" "$expected_wineserver_sha256" 755 wineserver "$wineserver_size" || exit 1
    verify_pinned_dependency "$wine64_bin" "$expected_wine64_sha256" 755 wine64 "$wine64_size" || exit 1
    verify_pinned_dependency "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" 555 ntdll-unix "$ntdll_unix_size" || exit 1
    verify_pinned_dependency "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" 555 ntdll-windows "$ntdll_windows_size" || exit 1
    load_environment_contract || exit 1
    verify_pinned_file /var/home/luke/.local/share/Steam/linux64/steamclient.so \
        abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 46520512 755 steamclient64
    verify_pinned_file /var/home/luke/.local/share/Steam/linux32/steamclient.so \
        79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b 48880896 755 steamclient32
fi
raw_log="$capture_directory_descriptor/GrassOracle.raw.log"
child_status="not-started"; child_exit_status="null"; launch_stage="child-wait"
terminal_status="invalid"; finalizer_status="malformed"; result_status="failed"
cleanup_status="clean"; retention_status="retained-verified"
child_status_observed=0
unset OBSERVER_WAIT_STATUS 2>/dev/null || true
if [[ -z "$fake_child_mode" ]]; then
    [[ -f "$profile_attestor" && ! -L "$profile_attestor" && "$(realpath -e -- "$profile_attestor")" == "$profile_attestor" ]] || exit 1
    for dependency in "$wineserver_bin" "$wine64_bin" "$ntdll_unix_bin" "$ntdll_windows_bin" "$profile_attestor"; do
        [[ -f "$dependency" && ! -L "$dependency" && "$(realpath -e -- "$dependency")" == "$dependency" ]] || exit 1
    done
    verify_pinned_dependency "$wineserver_bin" "$expected_wineserver_sha256" 755 wineserver "$wineserver_size" || exit 1
    verify_pinned_dependency "$wine64_bin" "$expected_wine64_sha256" 755 wine64 "$wine64_size" || exit 1
    verify_pinned_dependency "$ntdll_unix_bin" "$expected_ntdll_unix_sha256" 555 ntdll-unix "$ntdll_unix_size" || exit 1
    verify_pinned_dependency "$ntdll_windows_bin" "$expected_ntdll_windows_sha256" 555 ntdll-windows "$ntdll_windows_size" || exit 1
    verify_pinned_dependency "$profile_attestor" "$expected_profile_attestor_sha256" 755 profile-attestor "$profile_attestor_size" || exit 1
    run_python --stage-steam-client --destination "$runtime_root_descriptor/home" \
        --steamclient64 "$steamclient64_source" --steamclient64-sha256 abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 \
        --steamclient64-size 46520512 --steamclient32 "$steamclient32_source" \
        --steamclient32-sha256 79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b --steamclient32-size 48880896 >/dev/null || exit 1
    run_python --validate-steam-client --destination "$runtime_root_descriptor/home" \
        --steamclient64-sha256 abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7 \
        --steamclient64-size 46520512 --steamclient32-sha256 79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b \
        --steamclient32-size 48880896 >/dev/null || exit 1
    proton_env=(env -i HOME="$runtime_root_descriptor/home" USER=steamuser LOGNAME=steamuser PATH=/usr/bin:/bin LC_ALL=C LANG=C TERM=dumb SHELL=/bin/bash \
        STEAM_COMPAT_DATA_PATH="$runtime_root_descriptor/compatdata" WINEPREFIX="$runtime_root_descriptor/compatdata/pfx" \
        STEAM_COMPAT_CLIENT_INSTALL_PATH="/var/home/luke/.local/share/Steam" STEAM_COMPAT_APP_ID=489830 \
        SteamAppId=489830 SteamGameId=489830 PROTON_LOG=1 PROTON_LOG_DIR="$capture_directory_descriptor/proton-logs" \
        OGC_SELECTED_PROTON_SCRIPT="$proton_bin" OGC_SELECTED_PROTON_WINESERVER="$wineserver_bin" \
        OGC_SELECTED_PROTON_WINE64="$wine64_bin" OGC_SELECTED_PROTON_NTDLL_UNIX="$ntdll_unix_bin" \
        OGC_SELECTED_PROTON_NTDLL_WINDOWS="$ntdll_windows_bin" OGC_SELECTED_PROTON_PROFILE_ID=ogc.selected-proton-10.0-5-input-v1 \
        OGC_SELECTED_PROTON_PROFILE_SHA256=e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7 \
        "${land_contract_env[@]}")
    # Match the frozen v2-v6 boundary: only an already canonical, owner-only
    # host runtime directory may cross the env -i Gamescope boundary.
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
    [[ -z "${bounded_xdg_runtime_dir}" ]] || proton_env+=(XDG_RUNTIME_DIR="${bounded_xdg_runtime_dir}")
    mkdir -m 700 -- "$capture_directory_descriptor/proton-logs"
    observer_collision_prelaunch_prefix_init || exit 1
    python3 -I "$overlay_tool" --prepare-prefix --runtime-root "$runtime_root_descriptor" --game-root "$source_game" || exit 1
    observer_collision_prelaunch_hold_prefix_fd || exit 1
    # Reuse v6's private-prefix registry add/readback boundary so the
    # authenticated overlay is also the Windows-installed game path. The
    # setup-only mode performs no shared overlay rewrite and returns before
    # any game/loader process can be started.
    prelaunch_setup_only=1
    observer_collision_prelaunch_registry_and_stage || exit 1
else
    python3 -I "$overlay_tool" --prepare-prefix --runtime-root "$runtime_root_descriptor" --game-root "$source_game" || exit 1
fi
run_python --stage-only --destination "$overlay_root" --dll "$dll_source" --dll-sha256 "$dll_sha256" \
    --address-library "$address_library_source" --address-library-sha256 "$address_sha256" \
    --activation-file "$activation_file" || exit 1
if [[ "${OBSERVER_SCOPE_INNER:-0}" == 1 ]]; then
    observer_collision_prelaunch_hold_prefix_fd || exit 1
fi
validate_authenticated_launch_surface || exit 1
capture_publication_boundary || exit 1
if [[ "$test_root_swap" == runtime-child ]]; then
    replace_held_root_for_test runtime || exit 1
elif [[ "$test_root_swap" == capture-child ]]; then
    replace_held_root_for_test capture || exit 1
fi
root_still_held "$runtime_root" || exit 1
capture_publication_boundary || exit 1
if [[ -z "$fake_child_mode" ]]; then
    # The exact contract is fetched again at the last process-free boundary;
    # the real child below consumes this same array, including the v7 artifact
    # identity (there is no second hand-maintained environment list).
    load_environment_contract || exit 1
    observer_collision_prelaunch_hold_prefix_fd || exit 1
    OBSERVER_PREFIX_INITIALIZED=1
fi
if [[ "${OBSERVER_SCOPE_INNER:-0}" == 1 || -n "$fake_child_mode" ]]; then
    OBSERVER_RUNNER_CLEANUP_DONE=0
    OBSERVER_RUNNER_CLEANUP_RUNNING=0
    OBSERVER_RUNNER_CLEANUP_STATUS=125
    trap 'status=$?; set +e; observer_runner_cleanup 1 >/dev/null 2>&1 || true; exit "$status"' EXIT INT TERM
fi
if [[ -n "$fake_child_mode" ]]; then
    fake_args=(python3 -I "$fake_child" --mode "$fake_child_mode" --role "$role" --output "$raw_log" \
        --descendant-mode "$fake_descendant_mode" --hang-seconds "$fake_hang_seconds")
    GRASS_ORACLE_V7_RUNTIME_ROOT="$runtime_root_descriptor" WINEPREFIX="$runtime_root_descriptor/compatdata/pfx" \
        STEAM_COMPAT_DATA_PATH="$runtime_root_descriptor/compatdata" "${fake_args[@]}" &
    child_pid=$!
    launcher_pid="$child_pid"
    launcher_starttime="$(observer_process_starttime "$child_pid" || true)"
    if [[ ! "$launcher_starttime" =~ ^[0-9]+$ ]]; then
        child_status="failed"
    elif observer_wait_process_exit_bounded "$child_pid" 50; then
        [[ "${OBSERVER_WAIT_STATUS:-125}" == 0 ]] && child_status="complete" || child_status="failed"
        [[ "${OBSERVER_WAIT_STATUS:-}" =~ ^[0-9]+$ ]] && child_exit_status="${OBSERVER_WAIT_STATUS}"
        child_status_observed=1
        launcher_pid=""
        launcher_starttime=""
    else
        # Leave the authenticated identity tracked; cleanup will signal only
        # the exact descendant through the shared prefix scanner.
        child_status="failed"
        [[ "${OBSERVER_WAIT_STATUS:-}" =~ ^[0-9]+$ ]] && child_exit_status="${OBSERVER_WAIT_STATUS}"
    fi
else
    [[ "$review_approved" == 1 ]] || exit 3
    real_child_env=(env -i HOME="$runtime_root_descriptor/home" USER=steamuser LOGNAME=steamuser PATH=/usr/bin:/bin LC_ALL=C LANG=C TERM=dumb SHELL=/bin/bash \
        WINEPREFIX="$runtime_root_descriptor/compatdata/pfx" STEAM_COMPAT_DATA_PATH="$runtime_root_descriptor/compatdata" \
        STEAM_COMPAT_CLIENT_INSTALL_PATH="/var/home/luke/.local/share/Steam" STEAM_COMPAT_APP_ID=489830 \
        SteamAppId=489830 SteamGameId=489830 PROTON_LOG=1 PROTON_LOG_DIR="$capture_directory_descriptor/proton-logs" \
        OGC_SELECTED_PROTON_SCRIPT="$proton_bin" OGC_SELECTED_PROTON_WINESERVER="$wineserver_bin" \
        OGC_SELECTED_PROTON_WINE64="$wine64_bin" OGC_SELECTED_PROTON_NTDLL_UNIX="$ntdll_unix_bin" \
        OGC_SELECTED_PROTON_NTDLL_WINDOWS="$ntdll_windows_bin" OGC_SELECTED_PROTON_PROFILE_ID=ogc.selected-proton-10.0-5-input-v1 \
        OGC_SELECTED_PROTON_PROFILE_SHA256=e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7 \
        "${land_contract_env[@]}")
    [[ -z "${bounded_xdg_runtime_dir}" ]] || real_child_env+=(XDG_RUNTIME_DIR="${bounded_xdg_runtime_dir}")
    documents="$prefix_pfx/drive_c/users/steamuser/Documents"
    log_file="$documents/My Games/Skyrim.INI/SKSE/GrassOracle.log"
    overlay_loader="$overlay_root/skse64_loader.exe"
    [[ -L "$overlay_loader" && "$(realpath -e -- "$overlay_loader")" == "$source_game/skse64_loader.exe" ]] || exit 1
    gamescope_env=("${real_child_env[@]}")
    ( cd "$overlay_root"; observer_exec_without_sensitive_fds \
        "${gamescope_env[@]}" "$gamescope_bin" --backend headless \
        --output-width 854 --output-height 480 --nested-width 854 \
        --nested-height 480 --nested-refresh 30 -- /usr/bin/bash \
        "$headless_launcher" "$profile_attestor" "$expected_profile_attestor_sha256" \
        "$overlay_root" "$log_file" ) >"$capture_directory_descriptor/gamescope.log" 2>&1 &
    child_pid=$!
    launcher_pid="$child_pid"
    launcher_starttime="$(observer_process_starttime "$child_pid" || true)"
    terminal_seen=0
    if [[ "$launcher_starttime" =~ ^[0-9]+$ ]]; then
        # The v6 boundary treats the authenticated terminal record as the
        # child completion point.  The launcher may still own a game process;
        # the shared cleanup state machine then reaps/signals that exact
        # prefix rather than waiting unboundedly for a GUI exit.
        for _ in $(seq 1 180); do
            if [[ -f "$log_file" ]] && grep -q 'land-texture-observation-terminal-v7' "$log_file"; then
                terminal_seen=1
                break
            fi
            if observer_child_reaped_or_gone "$child_pid"; then
                # A zombie or gone direct child is reaped through the
                # identity-aware helper; its wait boundary proves the exact
                # tracked child.  If that boundary cannot prove identity,
                # never reuse a stale wait variable.
                if observer_reap_child_if_safe "$child_pid" "$launcher_starttime" &&
                   [[ "${OBSERVER_WAIT_STATUS:-}" =~ ^[0-9]+$ ]]; then
                    child_exit_status="${OBSERVER_WAIT_STATUS}"
                    child_status_observed=1
                    launcher_pid=""
                    launcher_starttime=""
                else
                    child_exit_status="null"
                fi
                break
            fi
            sleep 1
        done
    fi
    if [[ "$terminal_seen" == 1 ]] && run_python --hold-log --source "$log_file" --destination "$raw_log" >/dev/null; then
        child_status="complete"
    else
        child_status="failed"
    fi
fi
if [[ "$test_root_swap" == capture-publication ]]; then
    replace_held_root_for_test capture || exit 1
fi
root_still_held "$runtime_root" || exit 1
capture_publication_boundary || exit 1
# For a real child, only the exact polling reap may populate this field.  The
# shared cleanup wait can signal/reap descendants, but it is not evidence of a
# safely attributable launcher exit status after the launcher identity has
# changed or disappeared.
if [[ -z "$fake_child_mode" && "$child_status_observed" != 1 ]]; then
    child_exit_status="null"
fi
if [[ "${OBSERVER_SCOPE_INNER:-0}" == 1 || -n "$fake_child_mode" ]]; then
    # observer_prefix_scan is executed by the shared observer_runner_cleanup
    # state machine; consume its final authenticated identity set below.
    cleanup_rc=0
    observer_runner_cleanup 0 || cleanup_rc=$?
    [[ "$cleanup_rc" == 0 ]] || cleanup_status="failed"
    if [[ "$cleanup_rc" == 0 ]]; then
        survivor_count="${#OBSERVER_PREFIX_IDENTITIES[@]}"
    else
        survivor_count=1
        cleanup_status="failed"
    fi
else
    # An unscoped child has no authenticated prefix census.  Do not synthesize
    # a zero survivor claim: this branch is an admission/lifecycle failure.
    survivor_count=1
    cleanup_status="failed"
fi
capture_publication_boundary || exit 1
[[ "$cleanup_status" == clean ]] || result_status="failed"
launch_stage="post-cleanup"
root_still_held "$runtime_root" || exit 1
if [[ ! -f "$raw_log" || -L "$raw_log" || "$(stat -Lc '%u:%a' "$raw_log" 2>/dev/null || true)" != "$(id -u):600" ]]; then
    outcome_failure="native-log-missing"
    [[ "$child_status" != complete ]] && outcome_failure="child-exit-before-native-log"
    [[ "$cleanup_status" != clean ]] && outcome_failure="cleanup-failed"
    [[ "${survivor_count:-1}" != 0 ]] && outcome_failure="survivors-present"
    retention_status="retained-verified"
    validate_authenticated_launch_surface || retention_status="failed"
    [[ "$retention_status" == retained-verified ]] || outcome_failure="retention-failed"
    publish_runner_outcome "$outcome_failure" "$launch_stage" || exit 1
    publish_lifecycle invalid "$child_status" "$cleanup_status" "$retention_status" malformed failed "${survivor_count:-1}" || exit 1
    exit 1
fi
verify_source_inputs
if [[ -z "$fake_child_mode" ]]; then
    verify_pinned_dependency "$proton_bin" "$proton_sha256" 755 proton-script "$proton_size" || exit 1
fi
validate_authenticated_launch_surface || exit 1
terminal_payload=""
if terminal_payload="$(python3 -I "$normalizer" --terminal --input "$raw_log" --expected-run "$role" --validate-only 2>/dev/null)"; then
    terminal_status="$(printf '%s\n' "$terminal_payload" | python3 -c 'import json,sys; print(json.load(sys.stdin)["status"])')"
fi
runner_final_success=0
terminal_json="$capture_directory_descriptor/LandTerminal.json"
source "$finalizer"
capture_publication_boundary || exit 1
set +e
observer_finalize_land_v7_terminal
finalizer_rc=$?
set -e
capture_publication_boundary || exit 1
if [[ "$finalizer_rc" =~ ^[2-9][0-9]*$ ]]; then
    # Only rc=1 means a fully durable native refusal. Every other finalizer
    # code is a validation/publication-integrity failure; suppress lifecycle.
    terminal_status="invalid"
    finalizer_status="malformed"
    result_status="failed"
    launch_stage="finalization"
    if [[ ! -e "$capture_directory_descriptor/LandTerminal.json" &&
          ! -L "$capture_directory_descriptor/LandTerminal.json" ]]; then
        set +e
        publish_runner_outcome native-log-invalid "$launch_stage"
        runner_outcome_rc=$?
        set -e
        [[ "$runner_outcome_rc" == 0 ]] || exit 4
    fi
    exit "$finalizer_rc"
fi
native_terminal_status="$terminal_status"
if [[ "$native_terminal_status" == complete && "$finalizer_rc" == 0 && "$child_status" == complete && "$cleanup_status" == clean && "$survivor_count" == 0 ]]; then finalizer_status="complete"; result_status="success";
elif [[ "$native_terminal_status" == refused && "$finalizer_rc" == 1 && "$child_status" == complete && "$cleanup_status" == clean && "$survivor_count" == 0 ]]; then finalizer_status="refused";
elif [[ "$finalizer_rc" == 0 && "$native_terminal_status" == complete ]]; then finalizer_status="complete";
elif [[ "$finalizer_rc" == 1 && "$native_terminal_status" == refused ]]; then finalizer_status="refused";
else terminal_status="invalid"; finalizer_status="malformed"; fi
# A raw file that is present but fails the native schema is a runner failure,
# not a plugin refusal.  Publish the bounded outcome before lifecycle status.
if [[ "$native_terminal_status" == invalid ||
      ("$finalizer_rc" != 0 && "$native_terminal_status" != refused) ]]; then
    launch_stage="finalization"
    retention_status="retained-verified"
    [[ "$cleanup_status" == clean && "$survivor_count" == 0 ]] || retention_status="failed"
    outcome_failure="native-log-invalid"
    [[ "$retention_status" == retained-verified ]] || outcome_failure="retention-failed"
    publish_runner_outcome "$outcome_failure" "$launch_stage" || exit 1
fi
# No retry. Roots are retained for independent inspection; held descriptors and
# authenticated overlay are checked at the exact post-cleanup/retention point.
root_still_held "$runtime_root" || exit 1
[[ "$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$capture_fd")" == "$capture_identity" ]] || exit 1
if [[ -z "$fake_child_mode" ]]; then
    verify_pinned_dependency "$proton_bin" "$proton_sha256" 755 proton-script "$proton_size" || exit 1
fi
validate_authenticated_launch_surface || exit 1
retention_status="retained-verified"
[[ "$cleanup_status" == clean && "$survivor_count" == 0 ]] || retention_status="failed"
launch_stage="post-cleanup"
publish_lifecycle "$terminal_status" "$child_status" "$cleanup_status" "$retention_status" "$finalizer_status" "$result_status" "$survivor_count" || exit 1
if [[ "$result_status" == success ]]; then exit 0; else exit 1; fi
