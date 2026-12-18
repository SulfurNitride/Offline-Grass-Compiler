#!/usr/bin/bash -p
set -euo pipefail

# This file is only a convenience adapter around the authenticated owner
# boundary. Privileged Bash suppresses imported functions/startup files; the
# explicit clean environment also prevents hostile caller state from
# reaching the descriptor-authenticated lifecycle.
unset BASH_ENV ENV CDPATH
export PATH=/usr/bin:/bin

# The reviewed admission entry is the native ELF, selected and verified
# out-of-band.  This shell file is deliberately *not* an authority for the
# public actions: it must not probe a candidate ELF, resolve a project root,
# source a lifecycle, or fall back to the old mutable path.  Keeping this
# refusal before any path operation also makes the wrapper safe when its
# public name is replaced or copied into an untrusted fixture.
f284b_wrapper_public_refusal() {
    echo "f284b-wrapper-refused: native ELF is the sole reviewed F-284B admission entry; invoke build/offline/ogc_f284b_bootstrap directly" >&2
}
case "${1:-}" in
    --preflight|--print-command)
        f284b_wrapper_public_refusal
        exit 2
        ;;
    --launch)
        f284b_wrapper_public_refusal
        exit 3
        ;;
    --fake-child|--fixture-lifecycle)
        # Explicit synthetic fixtures are the only legacy convenience modes.
        ;;
    *)
        echo "f284b-wrapper-refused: only explicit fake-child/fixture-lifecycle fixtures are supported" >&2
        exit 2
        ;;
esac
project_root="$(/usr/bin/realpath -e -- "$(/usr/bin/dirname -- "${BASH_SOURCE[0]}")/..")"
packet_tool="${project_root}/tools/loaded_code_attestation_launch_packet_f284b.py"
runner_tool="${project_root}/tools/run_loaded_code_attestation_v8.py"
manifest_validator="${project_root}/tools/loaded_code_attestation_launch_packet_f284b.py"
f284b_lifecycle="${project_root}/scripts/observer-loaded-code-attestation-f284b-lifecycle.sh"
export F284B_RUNNER_PATH="${project_root}/scripts/run-oracle-loaded-code-attestation-isolated.sh"
# The public runner supplies the non-recursive identity for the source-only
# lifecycle.  It is checked by the inner descriptor broker before Bash reads
# that library; the library cannot authenticate its own bytes recursively.
export F284B_LIFECYCLE_SHA256=aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be
export F284B_LIFECYCLE_SIZE=141264
# This value is intentionally a literal, readonly launch gate.  No CLI or
# environment input can enable the future cgroup/Proton branch in F-284B.
readonly F284B_REAL_LAUNCH_GATE=0

require_boundary_files() {
    local path
    for path in "$packet_tool" "$runner_tool" "$f284b_lifecycle" \
        "${project_root}/scripts/observer-cgroup-scope.sh" \
        "${project_root}/scripts/observer-cgroup-scope.py" \
        "${project_root}/scripts/observer-process-lifecycle.sh" \
        "${project_root}/scripts/observer-prefix-process-scan.py"; do
        [[ -f "$path" && ! -L "$path" && "$(/usr/bin/realpath -e -- "$path")" == "$path" ]] || {
            echo "f284b-boundary-file-refused" >&2
            return 1
        }
    done
}

require_boundary_files
# Hold the source-only lifecycle before Bash interprets it. The path is used
# only for the initial no-follow open and identity comparison; all subsequent
# definitions come from the retained descriptor.
exec {f284b_lifecycle_fd}<"$f284b_lifecycle"
lifecycle_identity="$(/usr/bin/stat -Lc '%s:%u:%a:%d:%i' "/proc/self/fd/${f284b_lifecycle_fd}" 2>/dev/null || true)"
lifecycle_path_identity="$(/usr/bin/stat -Lc '%s:%u:%a:%d:%i' "$f284b_lifecycle" 2>/dev/null || true)"
lifecycle_hash="$(/usr/bin/sha256sum "/proc/self/fd/${f284b_lifecycle_fd}" 2>/dev/null | /usr/bin/awk '{print $1}')"
[[ "${lifecycle_identity}" == "${lifecycle_path_identity}" &&
    "${lifecycle_hash}" == "${F284B_LIFECYCLE_SHA256}" &&
    "${lifecycle_identity}" == "${F284B_LIFECYCLE_SIZE}:$(/usr/bin/id -u):644:"* ]] || {
    echo "f284b-lifecycle-authentication-refused" >&2
    exit 1
}
source "/proc/self/fd/${f284b_lifecycle_fd}"

case "${1:-}" in
    --fake-child)
        # The Python runner is used only as a project-owned fake-child test
        # harness.  Its production-shaped native path remains unreachable;
        # all fake output is rejected by the schema-8 normalizer.
        f284b_run_fake_runner "$project_root" "$@"
        exit $?
        ;;
    --fixture-lifecycle)
        [[ $# == 1 ]] || { echo "fixture-lifecycle accepts no overrides" >&2; exit 2; }
        # The fixture stubs only host-only cgroup/scanner calls; it cannot
        # invoke an external child, create a root, or reach the real gate.
        exec /usr/bin/bash --noprofile --norc -p -c 'set -euo pipefail; source "$1"; f284b_fixture_lifecycle "$2"' \
            -- "$f284b_lifecycle" "$project_root"
        ;;
    *)
        echo "usage: $0 (--fake-child ...|--fixture-lifecycle)" >&2
        exit 2
        ;;
esac
