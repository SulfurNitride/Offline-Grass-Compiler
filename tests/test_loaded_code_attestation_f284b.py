#!/usr/bin/env python3
"""Process-free F-284B launch-readiness packet regressions."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
PACKET_PATH = ROOT / "tools" / "loaded_code_attestation_launch_packet_f284b.py"
MANIFEST_PATH = ROOT / "tools" / "loaded_code_attestation_launch_manifest_f284b.json"
RUNNER = ROOT / "scripts" / "run-oracle-loaded-code-attestation-isolated.sh"
NATIVE = Path(
    os.environ.get("OGC_F284B_TEST_NATIVE") or
    ROOT / "build" / "offline" / "ogc_f284b_bootstrap"
).resolve()
WRAPPER_REFUSAL = (
    "f284b-wrapper-refused: native ELF is the sole reviewed F-284B admission "
    "entry; invoke build/offline/ogc_f284b_bootstrap directly"
)
WRAPPER_UNSUPPORTED = (
    "f284b-wrapper-refused: only explicit fake-child/fixture-lifecycle "
    "fixtures are supported"
)


def load_packet():
    spec = importlib.util.spec_from_file_location("loaded_code_attestation_packet_f284b", PACKET_PATH)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


PACKET = load_packet()


class LoadedCodeAttestationF284BTests(unittest.TestCase):
    def test_packet_and_manifest_are_deterministic_and_process_free(self) -> None:
        first = subprocess.run(
            [sys.executable, "-I", str(PACKET_PATH), "--preflight"],
            capture_output=True, text=True, check=False,
        )
        second = subprocess.run(
            [sys.executable, "-I", str(PACKET_PATH), "--preflight"],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(first.returncode, 0, first.stderr)
        self.assertEqual(second.returncode, 0, second.stderr)
        self.assertEqual(first.stdout, second.stdout)
        value = json.loads(first.stdout)
        self.assertEqual(value["schema"], 2841)
        self.assertEqual(value["launch_boundary"], "closed-until-independent-review")
        self.assertFalse(value["real_launch_enabled"])
        self.assertFalse(value["roots_created"])
        self.assertFalse(value["runtime_launched"])
        self.assertFalse(value["production_integration"])
        self.assertFalse(value["retry_performed"])
        self.assertEqual(value["ownership_boundary"], "observer-cgroup-plus-exact-prefix-pidfd")
        self.assertEqual(value["manifest_component_count"], 20)
        self.assertEqual(value["manifest_input_count"], 11)
        self.assertEqual(json.loads(MANIFEST_PATH.read_text(encoding="ascii"))["launch"], "closed-until-independent-review")

    def test_print_command_is_a_closed_sanitized_future_plan(self) -> None:
        result = subprocess.run(
            [str(NATIVE), "--print-command", "--project-root", str(ROOT)],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        value = json.loads(result.stdout)
        self.assertEqual(value["command"], "future-reviewed-cgroup-prefix-launch")
        self.assertEqual(value["launch_boundary"], "closed-until-independent-review")
        self.assertEqual(value["ownership_boundary"], "observer-cgroup-plus-exact-prefix-pidfd")
        self.assertFalse(value["runtime_launched"])
        self.assertNotIn(str(ROOT), result.stdout)
        self.assertNotIn("systemd-run", result.stdout)

    def test_nominal_launch_refuses_before_any_root_or_runtime_child(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary)
            capture = parent / "capture-root"
            runtime = parent / "runtime-root"
            result = subprocess.run(
                [str(NATIVE), "--launch", "--project-root", str(ROOT)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 3)
            self.assertIn("f284b-native-launch-closed", result.stderr)
            self.assertFalse(capture.exists())
            self.assertFalse(runtime.exists())

    def test_public_actions_ignore_hostile_shell_environment(self) -> None:
        """Native and fixture-only wrapper boundaries ignore hostile startup state."""
        with tempfile.TemporaryDirectory() as temporary:
            marker = Path(temporary) / "hostile-marker"
            startup_marker = Path(temporary) / "hostile-startup-marker"
            function_marker = Path(temporary) / "hostile-function-marker"
            startup = Path(temporary) / "hostile-startup.sh"
            startup.write_text(
                f"printf hostile >'{startup_marker}'\nprintf hostile >'{marker}'\n",
                encoding="ascii",
            )
            startup.chmod(0o644)
            hostile = {
                **os.environ,
                "PATH": str(Path(temporary) / "no-such-bin"),
                "BASH_ENV": str(startup),
                "ENV": str(startup),
                "CDPATH": str(temporary),
                "SHELLOPTS": "xtrace:braceexpand",
                "BASHOPTS": "checkwinsize",
                "BASH_FUNC_f284b_hostile%%": f"() {{ printf hostile >'{function_marker}'; }}",
                "F284B_REAL_LAUNCH_GATE": "1",
            }
            for action, expected_status in (
                ("--preflight", 0),
                ("--print-command", 0),
                ("--launch", 3),
            ):
                with self.subTest(action=action):
                    result = subprocess.run(
                        [str(NATIVE), action, "--project-root", str(ROOT)], env=hostile,
                        capture_output=True, text=True, check=False,
                    )
                    self.assertEqual(result.returncode, expected_status, result.stderr)
                    self.assertFalse(marker.exists(), result.stderr)
                    self.assertFalse(startup_marker.exists(), result.stderr)
                    self.assertFalse(function_marker.exists(), result.stderr)
            for action, expected_status in (
                ("--preflight", 2), ("--print-command", 2), ("--launch", 3),
            ):
                with self.subTest(wrapper_action=action):
                    result = subprocess.run(
                        [str(RUNNER), action], env=hostile,
                        capture_output=True, text=True, check=False,
                    )
                    self.assertEqual(result.returncode, expected_status, result.stderr)
                    self.assertIn(WRAPPER_REFUSAL, result.stderr)
                    self.assertFalse(marker.exists(), result.stderr)
                    self.assertFalse(startup_marker.exists(), result.stderr)
                    self.assertFalse(function_marker.exists(), result.stderr)

            inner = subprocess.run(
                [str(RUNNER), "--internal-future", "wrong-token", *("x" for _ in range(34))],
                env={**hostile, "OBSERVER_SCOPE_INNER": "1"},
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(inner.returncode, 2)
            self.assertIn(WRAPPER_UNSUPPORTED, inner.stderr)
            self.assertFalse(marker.exists(), inner.stderr)

    def test_public_actions_require_one_canonical_native_artifact(self) -> None:
        """The convenience wrapper never probes an ELF or falls back."""
        source = RUNNER.read_text(encoding="ascii")
        self.assertNotIn('native_bootstrap=', source)
        self.assertNotIn("require_native_bootstrap", source)
        self.assertNotIn('exec "${native', source)
        self.assertNotIn('realpath -e -- "${native', source)
        with tempfile.TemporaryDirectory() as temporary:
            fixture = Path(temporary)
            runner = fixture / "scripts" / RUNNER.name
            runner.parent.mkdir(parents=True)
            shutil.copy2(RUNNER, runner)
            runner.chmod(0o755)
            marker = fixture / "legacy-marker"
            canonical = fixture / "build" / "offline" / "ogc_f284b_bootstrap"
            canonical.parent.mkdir(parents=True)
            states = ("missing", "symlink", "malicious", "replaced")
            for state in states:
                if canonical.exists() or canonical.is_symlink():
                    canonical.unlink()
                if state == "symlink":
                    canonical.symlink_to("/usr/bin/true")
                elif state in ("malicious", "replaced"):
                    canonical.write_text(
                        f"#!/usr/bin/bash\nprintf {state} >'{marker}'\nexit 7\n",
                        encoding="ascii",
                    )
                    canonical.chmod(0o755)
                for action, expected_status in (
                    ("--preflight", 2), ("--print-command", 2), ("--launch", 3),
                ):
                    with self.subTest(state=state, action=action):
                        result = subprocess.run(
                            [str(runner), action], capture_output=True, text=True, check=False,
                        )
                        self.assertEqual(result.returncode, expected_status)
                        self.assertIn(WRAPPER_REFUSAL, result.stderr)
                        self.assertFalse(marker.exists())

    def test_launch_surface_rejects_missing_or_partial_future_vector(self) -> None:
        source = RUNNER.read_text(encoding="ascii")
        self.assertIn("f284b_wrapper_public_refusal", source)
        self.assertNotIn("f284b_future_real_launch", source)
        self.assertNotIn('"" "" "" ""', source)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for values in ([], [str(ROOT), "loaded-code-01"]):
                result = subprocess.run(
                    [str(RUNNER), "--launch", "--review-approved", "--review-token",
                     "OGC-F284B-LOADED-CODE-REVIEW-01", "--future-inputs", *values],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 3)
                self.assertIn(WRAPPER_REFUSAL, result.stderr)
                self.assertFalse(any(root.rglob("land-loaded-code-*")))

    def test_manifest_binds_every_private_input_identity(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="ascii"))
        self.assertEqual(set(manifest["inputs"]), set(PACKET.INPUT_IDENTITIES))
        for label, (mode, size, digest) in PACKET.INPUT_IDENTITIES.items():
            self.assertEqual(
                (manifest["inputs"][label]["mode"], manifest["inputs"][label]["size"], manifest["inputs"][label]["sha256"]),
                (mode, size, digest),
            )

    def test_manifest_input_mutation_refuses_without_roots(self) -> None:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="ascii"))
        manifest["inputs"]["input-proton"]["sha256"] = "0" * 64
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "manifest.json"
            path.write_text(json.dumps(manifest, separators=(",", ":")), encoding="ascii")
            path.chmod(0o644)
            with mock.patch.object(PACKET, "MANIFEST", path):
                with self.assertRaises(PACKET.PacketError) as caught:
                    PACKET.validate_manifest()
            self.assertIn("input-proton-identity-refused", str(caught.exception))

    def test_manifest_unknown_and_component_mutations_refuse(self) -> None:
        original = json.loads(MANIFEST_PATH.read_text(encoding="ascii"))
        mutations = []
        unknown = copy.deepcopy(original)
        unknown["unexpected"] = False
        mutations.append((unknown, "manifest-fields-refused"))
        component = copy.deepcopy(original)
        component["components"]["project-runner"]["sha256"] = "0" * 64
        mutations.append((component, "project-runner-digest-refused"))
        for value, reason in mutations:
            with self.subTest(reason=reason), tempfile.TemporaryDirectory() as temporary:
                path = Path(temporary) / "manifest.json"
                path.write_text(json.dumps(value, separators=(",", ":")), encoding="ascii")
                path.chmod(0o644)
                with mock.patch.object(PACKET, "MANIFEST", path):
                    with self.assertRaises(PACKET.PacketError) as caught:
                        PACKET.validate_manifest()
                self.assertIn(reason, str(caught.exception))

    def test_lifecycle_packet_hold_rejects_same_inode_mutation_before_execution(self) -> None:
        """Packet execution uses lifecycle-pinned bytes, not a mutable leaf."""
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        packet = ROOT / "tools" / "loaded_code_attestation_launch_packet_f284b.py"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "scripts").mkdir(mode=0o700)
            (root / "tools").mkdir(mode=0o700)
            temp_lifecycle = root / "scripts" / lifecycle.name
            temp_packet = root / "tools" / packet.name
            temp_lifecycle.write_bytes(lifecycle.read_bytes())
            temp_packet.write_bytes(packet.read_bytes())
            temp_lifecycle.chmod(0o644)
            temp_packet.chmod(0o644)
            command = (
                "set -eu; source \"$1\"; f284b_hold_packet_tool \"$2\"; "
                "printf '%s' mutated >\"$2/tools/loaded_code_attestation_launch_packet_f284b.py\"; "
                "if f284b_run_packet_tool \"$2\" --preflight; then exit 9; fi"
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(temp_lifecycle), str(root)],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn("{\"schema\"", result.stdout)

    def test_held_manifest_digest_rejects_same_inode_mutation_before_packet(self) -> None:
        """The held packet cannot bless edited manifest bytes."""
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        packet = ROOT / "tools" / "loaded_code_attestation_launch_packet_f284b.py"
        manifest = ROOT / "tools" / "loaded_code_attestation_launch_manifest_f284b.json"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "scripts").mkdir(mode=0o700)
            (root / "tools").mkdir(mode=0o700)
            temp_lifecycle = root / "scripts" / lifecycle.name
            temp_packet = root / "tools" / packet.name
            temp_manifest = root / "tools" / manifest.name
            temp_lifecycle.write_bytes(lifecycle.read_bytes())
            temp_packet.write_bytes(packet.read_bytes())
            temp_manifest.write_bytes(manifest.read_bytes())
            temp_lifecycle.chmod(0o644)
            temp_packet.chmod(0o644)
            temp_manifest.chmod(0o644)
            command = (
                "set -eu; source \"$1\"; f284b_hold_packet_tool \"$2\"; "
                "printf '%s' mutated >\"$2/tools/loaded_code_attestation_launch_manifest_f284b.json\"; "
                "if F284B_MANIFEST_PATH=\"$F284B_MANIFEST_PATH\" "
                "F284B_MANIFEST_SHA256=\"$F284B_MANIFEST_SHA256\" "
                "python3 -I \"$F284B_PACKET_PATH\" --preflight; then exit 9; "
                "else status=$?; exit \"$status\"; fi"
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(temp_lifecycle), str(root)],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn("{\"schema\"", result.stdout)

    def test_shell_fixture_remains_convenience_only_without_legacy_launcher(self) -> None:
        source = RUNNER.read_text(encoding="ascii")
        for name in (
            "observer-cgroup-scope.sh", "observer-cgroup-scope.py",
            "observer-process-lifecycle.sh", "observer-prefix-process-scan.py",
        ):
            self.assertIn(name, source)
        self.assertIn("f284b-wrapper-refused", source)
        self.assertNotIn("f284b_future_real_launch", source)
        self.assertNotIn("exec systemd-run", source)
        self.assertNotIn("start_new_session", source)

    def test_shell_fixture_executes_owned_lifecycle_sequence_without_runtime(self) -> None:
        result = subprocess.run(
            [str(RUNNER), "--fixture-lifecycle"],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        value = json.loads(result.stdout)
        self.assertEqual(value["trace"], "bootstrap,hold,enable,fd,cleanup,scan,terminal-first")
        self.assertFalse(value["runtime_launched"])
        self.assertFalse(value["native_execution"])
        self.assertEqual(value["survivor_count"], 0)

    def test_shell_fixture_failures_are_measured_and_terminal_first(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        for failure in ("cleanup", "reparent", "publication"):
            with self.subTest(failure=failure):
                result = subprocess.run(
                    ["bash", "-c", "set +e; source \"$1\"; F284B_FIXTURE_FAILURE=\"$2\" f284b_fixture_lifecycle \"$3\"", "fixture", str(lifecycle), failure, str(ROOT)],
                    capture_output=True, text=True, check=False,
                )
                self.assertNotEqual(result.returncode, 0)
                value = json.loads(result.stdout)
                self.assertFalse(value["native_execution"])
                self.assertTrue(value["terminal_first"])
                if failure == "publication":
                    self.assertEqual(value["cleanup_status"], "clean")
                    self.assertEqual(value["publication_status"], "failed")
                else:
                    self.assertEqual(value["cleanup_status"], "failed")
                    self.assertEqual(value["survivor_count"], 1)

    def test_shell_future_boundary_contains_authenticated_staging_and_cleanup(self) -> None:
        source = (ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh").read_text(encoding="ascii")
        for token in (
            "observer_scope_bootstrap", "observer_scope_validate_and_hold",
            "observer_enable_cgroup_scope", "observer_prefix_scan",
            "observer_runner_cleanup", "observer_reap_child_if_safe",
            "f284b_open_fresh_root", "f284b_copy_authenticated_fd",
            "f284b_collect_bounded_log", "LoadedCodeTerminal.json",
            "LoadedCodeEnvelope.json", "f284b_publish_runner_and_lifecycle",
            "F284B_REAL_LAUNCH_GATE",
        ):
            self.assertIn(token, source)

    def test_future_scope_token_and_sources_are_bound_before_scope(self) -> None:
        lifecycle = (ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh").read_text(encoding="ascii")
        runner = RUNNER.read_text(encoding="ascii")
        self.assertIn('observer_scope_bootstrap "${runner_path}" --internal-future', lifecycle)
        self.assertIn('OGC-F284B-LOADED-CODE-REVIEW-01 "$@"', lifecycle)
        self.assertNotIn('OBSERVER_SCOPE_INNER', runner)
        self.assertNotIn('F284B_REVIEW_TOKEN', runner)
        self.assertNotIn('f284b_future_real_launch', runner)
        self.assertIn('f284b_validate_future_args "$@" || return 1', lifecycle)
        self.assertIn('"${root}/tools/hold_land_texture_root.py"', lifecycle)
        self.assertIn('"${root}/tools/write_loaded_code_attestation_runner_outcome.py"', lifecycle)
        self.assertIn('"${root}/tools/write_loaded_code_attestation_lifecycle.py"', lifecycle)
        self.assertIn('"${root}/tools/normalize_loaded_code_attestation_v8.py"', lifecycle)
        for _mode, _size, digest in PACKET.INPUT_IDENTITIES.values():
            self.assertIn(digest, lifecycle)
        self.assertIn('"${gamescope}" "${gamescope_sha}" 755 3396272 root', lifecycle)
        self.assertIn('"${proton}" "${proton_sha}" 755 88099', lifecycle)

        # The inner public boundary refuses a missing or wrong token before
        # any future vector is considered. This is an argv test, not a host
        # service/systemd invocation.
        result = subprocess.run(
            [str(RUNNER), "--internal-future", "wrong-token", *(["x"] * 34)],
            env={**os.environ, "OBSERVER_SCOPE_INNER": "1"},
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, 2)
        self.assertIn(WRAPPER_UNSUPPORTED, result.stderr)

    def test_descriptor_scope_bootstrap_uses_held_cgroup_validator_and_rejects_mutation(self) -> None:
        """The actual setup-only bootstrap admits only its held validator FD."""
        scope = ROOT / "scripts" / "observer-cgroup-scope.sh"
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            helper = directory / "scope-validator.py"
            helper.write_text("# project-owned validator fixture\n", encoding="ascii")
            helper.chmod(0o644)
            shell = r'''
set -eu
helper="$1"; scope="$2"
exec {fd}<"$helper"
identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$fd")
size=$(stat -Lc '%s' "/proc/self/fd/$fd")
sha=$(sha256sum "/proc/self/fd/$fd" | awk '{print $1}')
export F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="$fd" \
  F284B_HELD_FD_META="$fd|$identity|$size|$sha" \
  F284B_CGROUP_SCOPE_PY_FD="$fd" F284B_CGROUP_SCOPE_PY_IDENTITY="$identity" \
  OBSERVER_CGROUP_SCOPE_PY="/proc/self/fd/$fd" \
  OBSERVER_SCOPE_INNER=1 OBSERVER_SCOPE_UNIT=ogc-large-ref-merge-20260831T120918Z-100-200.service
source "$scope"
observer_scope_bootstrap ignored
printf 'accepted\n'
printf '# replacement\n' >"$helper"
if observer_scope_bootstrap ignored; then exit 9; fi
printf 'refused\n'
'''
            result = subprocess.run(
                ["bash", "-c", shell, "fixture", str(helper), str(scope)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "accepted\nrefused\n")

    def test_descriptor_root_and_io_functions_create_and_copy_through_held_helpers(self) -> None:
        """Root creation, mkdir, and copy use the held root/IO executables."""
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        scope = ROOT / "scripts" / "observer-cgroup-scope.sh"
        root_helper = ROOT / "tools" / "hold_land_texture_root.py"
        io_helper = ROOT / "tools" / "f284b_descriptor_io.py"
        payload = b"descriptor fixture payload\n"
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            parent = base / "parent"
            parent.mkdir(mode=0o700)
            source = base / "source.txt"
            source.write_bytes(payload)
            source.chmod(0o644)
            shell = r'''
set -eu
base="$1"; parent="$2"; source="$3"; lifecycle="$4"; root_helper="$5"; io_helper="$6"; expected_sha="$7"; expected_size="$8"; scope="$9"
source "$scope"
source "$lifecycle"
exec {parent_fd}<"$parent"
parent_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$parent_fd")
exec {root_fd}<"$root_helper"
root_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$root_fd")
exec {io_fd}<"$io_helper"
io_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$io_fd")
root_meta="$root_fd|$root_identity|$(stat -Lc '%s' /proc/self/fd/$root_fd)|$(sha256sum /proc/self/fd/$root_fd | awk '{print $1}')"
io_meta="$io_fd|$io_identity|$(stat -Lc '%s' /proc/self/fd/$io_fd)|$(sha256sum /proc/self/fd/$io_fd | awk '{print $1}')"
export F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="$root_fd $io_fd" F284B_HELD_FD_META="$root_meta $io_meta"
export F284B_ROOT_HELPER_FD=$root_fd F284B_ROOT_HELPER_IDENTITY=$root_identity F284B_DESCRIPTOR_IO_FD=$io_fd F284B_DESCRIPTOR_IO_IDENTITY=$io_identity F284B_DESCRIPTOR_IO_PATH=/proc/self/fd/$io_fd F284B_PROJECT_ROOT="$base"
parent_device="${parent_identity%%:*}"; parent_tail="${parent_identity#*:}"; parent_inode="${parent_tail%%:*}"
f284b_open_fresh_root "$parent_fd" "$parent_device" "$parent_inode" land-loaded-code-loaded-code-01-test "/proc/self/fd/$root_fd"
runtime_fd=$F284B_NEW_ROOT_FD
f284b_mkdir_descriptor "$runtime_fd" nested 700
f284b_copy_authenticated_fd "$source" "$runtime_fd" nested/source.txt "$expected_sha" "$expected_size" 644 644 user
test "$(cat /proc/self/fd/$runtime_fd/nested/source.txt)" = "descriptor fixture payload"
'''
            result = subprocess.run(
                ["bash", "-c", shell, "fixture", str(base), str(parent), str(source),
                 str(lifecycle), str(root_helper), str(io_helper), hashlib.sha256(payload).hexdigest(), str(len(payload)), str(scope)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_parent_tokens_rebind_both_roles_and_reject_post_bind_replacement(self) -> None:
        """Capture/runtime roles remain independently bound, even when equal."""
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        io_helper = ROOT / "tools" / "f284b_descriptor_io.py"
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            parent = base / "parent"
            parent.mkdir(mode=0o700)
            shell = r'''
set -eu
base="$1"; parent="$2"; lifecycle="$3"; io_helper="$4"
source "$lifecycle"
exec {io_fd}<"$io_helper"
io_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$io_fd")
io_size=$(stat -Lc '%s' "/proc/self/fd/$io_fd"); io_sha=$(sha256sum /proc/self/fd/$io_fd | awk '{print $1}')
export F284B_DESCRIPTOR_MODE=1 F284B_DESCRIPTOR_IO_FD=$io_fd F284B_DESCRIPTOR_IO_IDENTITY=$io_identity \
  F284B_DESCRIPTOR_IO_SIZE=$io_size F284B_DESCRIPTOR_IO_SHA256=$io_sha F284B_DESCRIPTOR_IO_PATH=/proc/self/fd/$io_fd \
  F284B_HELD_FDS=$io_fd F284B_HELD_FD_META="$io_fd|$io_identity|$io_size|$io_sha"
f284b_bind_parent_tokens "$parent" "$parent"
test -n "${F284B_CAPTURE_PARENT_INODE}"; test -n "${F284B_RUNTIME_PARENT_INODE}"
test "${F284B_CAPTURE_PARENT_INODE}" = "${F284B_RUNTIME_PARENT_INODE}"
replacement="$base/replacement"; mv "$parent" "$replacement"; mkdir -m 700 "$parent"
if f284b_bind_parent_tokens "$parent" "$parent"; then exit 9; fi
'''
            result = subprocess.run(
                ["bash", "-c", shell, "fixture", str(base), str(parent), str(lifecycle), str(io_helper)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_descriptor_prefix_scan_uses_primary_and_capture_helpers(self) -> None:
        """The shared scanner path uses both held tools on an inert root."""
        scope = ROOT / "scripts" / "observer-cgroup-scope.sh"
        lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
        scanner = ROOT / "scripts" / "observer-prefix-process-scan.py"
        capture_tool = ROOT / "tools" / "capture_observer_prefix_scan.py"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "runtime"
            (root / "compatdata" / "pfx").mkdir(parents=True, mode=0o700)
            shell = r'''
set -eu
root="$1"; scope="$2"; lifecycle="$3"; scanner="$4"; capture_tool="$5"
exec {runtime_fd}<"$root"
runtime_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$runtime_fd")
exec {scanner_fd}<"$scanner"; exec {capture_fd}<"$capture_tool"
scanner_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$scanner_fd")
capture_identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$capture_fd")
scanner_size=$(stat -Lc '%s' "/proc/self/fd/$scanner_fd"); scanner_sha=$(sha256sum /proc/self/fd/$scanner_fd | awk '{print $1}')
capture_size=$(stat -Lc '%s' "/proc/self/fd/$capture_fd"); capture_sha=$(sha256sum /proc/self/fd/$capture_fd | awk '{print $1}')
scanner_meta="$scanner_fd|$scanner_identity|$scanner_size|$scanner_sha"; capture_meta="$capture_fd|$capture_identity|$capture_size|$capture_sha"
export F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="$scanner_fd $capture_fd" F284B_HELD_FD_META="$scanner_meta $capture_meta"
export F284B_PREFIX_SCANNER_FD=$scanner_fd F284B_PREFIX_SCANNER_IDENTITY=$scanner_identity F284B_PREFIX_SCANNER_SIZE=$scanner_size F284B_PREFIX_SCANNER_SHA256=$scanner_sha
export F284B_PREFIX_SCAN_CAPTURE_FD=$capture_fd F284B_PREFIX_SCAN_CAPTURE_IDENTITY=$capture_identity F284B_PREFIX_SCAN_CAPTURE_SIZE=$capture_size F284B_PREFIX_SCAN_CAPTURE_SHA256=$capture_sha
export OBSERVER_DESCRIPTOR_BOUND_ROOTS=1 OBSERVER_DESCRIPTOR_SUPERVISOR_PID=$$ OBSERVER_DESCRIPTOR_RUNTIME_FD=$runtime_fd
export OBSERVER_DESCRIPTOR_RUNTIME_DEVICE=${runtime_identity%%:*}; runtime_tail=${runtime_identity#*:}; export OBSERVER_DESCRIPTOR_RUNTIME_INODE=${runtime_tail%%:*}
export OBSERVER_DESCRIPTOR_RUNTIME_ROOT=/proc/$$/fd/$runtime_fd OBSERVER_DESCRIPTOR_DATA_PATH=/proc/$$/fd/$runtime_fd/compatdata OBSERVER_DESCRIPTOR_PREFIX_PATH=/proc/$$/fd/$runtime_fd/compatdata/pfx
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=$runtime_fd OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_identity%%:*} OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_tail%%:*}
export OBSERVER_PREFIX_RUNTIME_ROOT=$OBSERVER_DESCRIPTOR_RUNTIME_ROOT OBSERVER_PREFIX_DATA_PATH=$OBSERVER_DESCRIPTOR_DATA_PATH OBSERVER_PREFIX_PATH=$OBSERVER_DESCRIPTOR_PREFIX_PATH
export OBSERVER_PROC_ROOT=/proc OBSERVER_CURRENT_UID=$(id -u) OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES=65536 OBSERVER_PREFIX_IDENTITIES=()
source "$scope"; source "$lifecycle"
observer_prefix_scope_is_safe "$OBSERVER_DESCRIPTOR_RUNTIME_ROOT" "$OBSERVER_DESCRIPTOR_DATA_PATH" "$OBSERVER_DESCRIPTOR_PREFIX_PATH"
observer_prefix_scan
test "${OBSERVER_PREFIX_SCAN_STATUS}" = 0
test "${#OBSERVER_PREFIX_IDENTITIES[@]}" = 0
printf 'scanned\n'
'''
            result = subprocess.run(
                ["bash", "-c", shell, "fixture", str(root), str(scope), str(lifecycle), str(scanner), str(capture_tool)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertEqual(result.stdout, "scanned\n")

    def test_publication_uses_held_capture_identity_not_public_path(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        outcome = ROOT / "tools" / "write_loaded_code_attestation_runner_outcome.py"
        lifecycle_writer = ROOT / "tools" / "write_loaded_code_attestation_lifecycle.py"
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary) / "capture"
            capture.mkdir(mode=0o700)
            command = (
                "source \"$1\"; exec {fd}<\"$2\"; "
                "identity=$(stat -Lc '%d:%i:%u:%a' /proc/self/fd/$fd); "
                "f284b_publish_runner_and_lifecycle \"$fd\" \"$identity\" \"$3\" \"$4\" complete 0 clean 0 none refused"
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle), str(capture),
                 str(outcome), str(lifecycle_writer)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_publication_preserves_complete_and_refused_terminal_status(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        outcome = ROOT / "tools" / "write_loaded_code_attestation_runner_outcome.py"
        lifecycle_writer = ROOT / "tools" / "write_loaded_code_attestation_lifecycle.py"
        for status in ("complete", "refused"):
            with self.subTest(status=status), tempfile.TemporaryDirectory() as temporary:
                capture = Path(temporary) / "capture"
                capture.mkdir(mode=0o700)
                command = (
                    "source \"$1\"; exec {fd}<\"$2\"; "
                    "identity=$(stat -Lc '%d:%i:%u:%a' /proc/self/fd/$fd); "
                    "f284b_publish_runner_and_lifecycle \"$fd\" \"$identity\" \"$3\" \"$4\" "
                    "complete 0 clean 0 none \"$5\""
                )
                result = subprocess.run(
                    ["bash", "-c", command, "fixture", str(lifecycle), str(capture),
                     str(outcome), str(lifecycle_writer), status],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(
                    json.loads((capture / "LoadedCodeLifecycle.json").read_text(encoding="ascii"))["terminal_status"],
                    status,
                )
                self.assertEqual(
                    json.loads((capture / "LoadedCodeRunnerTerminal.json").read_text(encoding="ascii"))["native_terminal_status"],
                    status,
                )

    def test_failed_cleanup_is_not_published_as_runner_complete(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        outcome = ROOT / "tools" / "write_loaded_code_attestation_runner_outcome.py"
        lifecycle_writer = ROOT / "tools" / "write_loaded_code_attestation_lifecycle.py"
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary) / "capture"
            capture.mkdir(mode=0o700)
            command = (
                "source \"$1\"; exec {fd}<\"$2\"; "
                "identity=$(stat -Lc '%d:%i:%u:%a' /proc/self/fd/$fd); "
                "f284b_publish_runner_and_lifecycle \"$fd\" \"$identity\" \"$3\" \"$4\" "
                "failed null failed 1 survivors-present refused"
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle), str(capture),
                 str(outcome), str(lifecycle_writer)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            runner = json.loads((capture / "LoadedCodeRunnerTerminal.json").read_text(encoding="ascii"))
            lifecycle_value = json.loads((capture / "LoadedCodeLifecycle.json").read_text(encoding="ascii"))
            self.assertEqual(runner["status"], "malformed")
            self.assertEqual(runner["failure"], "survivors-present")
            self.assertEqual(runner["native_terminal_status"], "refused")
            self.assertEqual(lifecycle_value["terminal_status"], "refused")
            self.assertEqual(lifecycle_value["child_status"], "failed")

    def test_post_capture_failure_finalizer_is_typed_and_does_not_fabricate_lifecycle(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        outcome = ROOT / "tools" / "write_loaded_code_attestation_runner_outcome.py"
        lifecycle_writer = ROOT / "tools" / "write_loaded_code_attestation_lifecycle.py"
        for failure in ("setup-refused", "native-log-missing", "native-log-invalid", "publication-failed"):
            with self.subTest(failure=failure), tempfile.TemporaryDirectory() as temporary:
                capture = Path(temporary) / "capture"
                capture.mkdir(mode=0o700)
                command = (
                    "source \"$1\"; exec {fd}<\"$2\"; "
                    "F284B_CAPTURE_FD=$fd; F284B_CAPTURE_IDENTITY=$(stat -Lc '%d:%i:%u:%a' /proc/self/fd/$fd); "
                    "F284B_OUTCOME_WRITER=\"$3\"; F284B_LIFECYCLE_WRITER=\"$4\"; "
                    "F284B_CHILD_STATUS=failed; F284B_CHILD_EXIT=null; F284B_CLEANUP_STATUS=clean; "
                    "F284B_SURVIVOR_COUNT=0; F284B_FAILURE_REASON=\"$5\"; "
                    "f284b_publish_failure_after_cleanup"
                )
                result = subprocess.run(
                    ["bash", "-c", command, "fixture", str(lifecycle), str(capture),
                     str(outcome), str(lifecycle_writer), failure],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                runner = json.loads((capture / "LoadedCodeRunnerTerminal.json").read_text(encoding="ascii"))
                lifecycle_value = json.loads((capture / "LoadedCodeLifecycle.json").read_text(encoding="ascii"))
                self.assertEqual(runner["status"], "malformed")
                self.assertEqual(runner["failure"], failure)
                self.assertEqual(runner["native_terminal_status"], "malformed")
                self.assertEqual(lifecycle_value["terminal_status"], "malformed")
            
        # Once a native terminal is durable, an envelope/publication failure
        # writes only the typed runner failure; it cannot create a coherent
        # lifecycle record or overwrite the native terminal.
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary) / "capture"
            capture.mkdir(mode=0o700)
            terminal = capture / "LoadedCodeTerminal.json"
            terminal.write_text('{"status":"refused"}\n', encoding="ascii")
            terminal.chmod(0o600)
            command = (
                "source \"$1\"; exec {fd}<\"$2\"; "
                "F284B_CAPTURE_FD=$fd; F284B_CAPTURE_IDENTITY=$(stat -Lc '%d:%i:%u:%a' /proc/self/fd/$fd); "
                "F284B_OUTCOME_WRITER=\"$3\"; F284B_LIFECYCLE_WRITER=\"$4\"; "
                "F284B_CHILD_STATUS=complete; F284B_CHILD_EXIT=0; F284B_CLEANUP_STATUS=clean; "
                "F284B_SURVIVOR_COUNT=0; F284B_FAILURE_REASON=publication-failed; "
                "f284b_publish_failure_after_cleanup"
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle), str(capture),
                 str(outcome), str(lifecycle_writer)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            runner = json.loads((capture / "LoadedCodeRunnerTerminal.json").read_text(encoding="ascii"))
            self.assertEqual(runner["failure"], "publication-failed")
            self.assertEqual(runner["native_terminal_status"], "refused")
            self.assertFalse((capture / "LoadedCodeLifecycle.json").exists())

    def test_authenticated_copy_binds_shell_modes_owner_hash_and_destination(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        payload = b"project-owned-copy-fixture\n"
        digest = hashlib.sha256(payload).hexdigest()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source.bin"
            destination = root / "destination"
            source.write_bytes(payload)
            source.chmod(0o644)
            destination.mkdir(mode=0o700)

            def invoke(expected_hash: str, expected_mode: str, target_name: str = "payload.bin") -> subprocess.CompletedProcess[str]:
                command = (
                    "source \"$1\"; exec {fd}<\"$3\"; "
                    "f284b_copy_authenticated_fd \"$2\" \"$fd\" \"$4\" \"$5\" "
                    f"{len(payload)} 644 600 user"
                )
                return subprocess.run(
                    ["bash", "-c", command, "fixture", str(lifecycle), str(source),
                     str(destination), target_name, expected_hash],
                    capture_output=True, text=True, check=False,
                )

            self.assertEqual(invoke(digest, "644").returncode, 0)
            self.assertEqual((destination / "payload.bin").read_bytes(), payload)
            self.assertEqual(stat.S_IMODE((destination / "payload.bin").stat().st_mode), 0o600)
            # A destination collision is never overwritten.
            self.assertNotEqual(invoke(digest, "644", "payload.bin").returncode, 0)
            self.assertNotEqual(invoke("0" * 64, "644", "other.bin").returncode, 0)
            source.chmod(0o600)
            self.assertNotEqual(invoke(digest, "644", "wrong-mode.bin").returncode, 0)
            (destination / "link.bin").symlink_to(source)
            self.assertNotEqual(invoke(digest, "644", "link.bin").returncode, 0)

    def test_real_closer_keeps_authenticated_runtime_executables_and_closes_sensitive_fd(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            keep_gamescope = root / "gamescope-fixture"
            keep_proton = root / "proton-fixture"
            drop = root / "sensitive-fixture"
            for path in (keep_gamescope, keep_proton, drop):
                path.write_text("#!/bin/sh\n", encoding="ascii")
                path.chmod(0o755)
            command = (
                "source \"$1\"; exec {gamescope}<\"$2\"; "
                "exec {proton}<\"$3\"; exec {drop}<\"$4\"; "
                "OBSERVER_SENSITIVE_FDS=\"$gamescope $proton $drop\"; "
                "export OBSERVER_SENSITIVE_FDS; "
                "observer_exec_without_sensitive_fds_except_many \"$gamescope $proton\" "
                "/usr/bin/bash -c 'test -r /proc/self/fd/$1 && test -x /proc/self/fd/$1; "
                "test -r /proc/self/fd/$2 && test -x /proc/self/fd/$2; "
                "! test -e /proc/self/fd/$3' child \"$gamescope\" \"$proton\" \"$drop\""
            )
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle),
                 str(keep_gamescope), str(keep_proton), str(drop)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_final_child_sources_held_lifecycle_after_public_replacement_and_closes_all_sensitive_fds(self) -> None:
        """The production-shaped env-i child uses held source bytes and a complete FD census."""
        lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            public_lifecycle = root / "observer-process-lifecycle.sh"
            public_lifecycle.write_bytes(lifecycle.read_bytes())
            public_lifecycle.chmod(0o644)
            keep_capture = root / "capture"
            keep_runtime = root / "runtime"
            keep_overlay = root / "overlay"
            for directory in (keep_capture, keep_runtime, keep_overlay):
                directory.mkdir(mode=0o700)
            keep_gamescope = root / "gamescope-fixture"
            keep_proton = root / "proton-fixture"
            keep_gamescope.write_text("#!/bin/sh\n", encoding="ascii")
            keep_proton.write_text("#!/bin/sh\n", encoding="ascii")
            keep_gamescope.chmod(0o755)
            keep_proton.chmod(0o755)
            dropped = []
            for index in range(5):
                path = root / f"held-helper-{index}"
                path.write_text(f"held-{index}\n", encoding="ascii")
                path.chmod(0o644)
                dropped.append(path)
            command = r'''
set -eu
public_lifecycle="$1"; capture="$2"; runtime="$3"; overlay="$4"; gamescope="$5"; proton="$6"
drop1="$7"; drop2="$8"; drop3="$9"; drop4="${10}"; drop5="${11}"
exec {lifecycle_fd}<"$public_lifecycle"
exec {capture_fd}<"$capture"
exec {runtime_fd}<"$runtime"
exec {overlay_fd}<"$overlay"
exec {gamescope_fd}<"$gamescope"
exec {proton_fd}<"$proton"
exec {drop1_fd}<"$drop1"
exec {drop2_fd}<"$drop2"
exec {drop3_fd}<"$drop3"
exec {drop4_fd}<"$drop4"
exec {drop5_fd}<"$drop5"
mv "$public_lifecycle" "$public_lifecycle.replaced"
printf '%s\n' 'observer_exec_without_sensitive_fds_except_many() { exit 99; }' >"$public_lifecycle"
sensitive="$lifecycle_fd $drop1_fd $drop2_fd $drop3_fd $drop4_fd $drop5_fd"
keep="$capture_fd $runtime_fd $overlay_fd $gamescope_fd $proton_fd"
nested='
test -r "/proc/self/fd/$1" && test -x "/proc/self/fd/$1"
test -r "/proc/self/fd/$2" && test -x "/proc/self/fd/$2"
test -d "/proc/self/fd/$3" && test -d "/proc/self/fd/$4" && test -d "/proc/self/fd/$5"
for fd in "$6" "$7" "$8" "$9" "${10}" "${11}"; do test ! -e "/proc/self/fd/$fd"; done
'
env -i PATH=/usr/bin:/bin OBSERVER_SENSITIVE_FDS="$sensitive" \
  /usr/bin/bash -c 'source "$1"; OBSERVER_SENSITIVE_FDS="$6"; export OBSERVER_SENSITIVE_FDS; cd "$2" || exit 125; observer_exec_without_sensitive_fds_except_many "$3" /usr/bin/bash -c "$7" child "$4" "$5" "$8" "$9" "${10}" "$11" "$12" "$13" "$14" "$15" "$16"' \
  child "/proc/self/fd/$lifecycle_fd" "/proc/self/fd/$overlay_fd" "$keep" \
  "$gamescope_fd" "$proton_fd" "$sensitive" "$nested" "$capture_fd" "$runtime_fd" "$overlay_fd" \
  "$lifecycle_fd" "$drop1_fd" "$drop2_fd" "$drop3_fd" "$drop4_fd" "$drop5_fd"
'''
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(public_lifecycle),
                 str(keep_capture), str(keep_runtime), str(keep_overlay),
                 str(keep_gamescope), str(keep_proton), *(str(path) for path in dropped)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_descriptor_broker_walks_nested_stage_without_following_symlinks(self) -> None:
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        payload = b"descriptor-stage-fixture\n"
        digest = hashlib.sha256(payload).hexdigest()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source"
            destination = root / "destination"
            source.write_bytes(payload)
            source.chmod(0o644)
            destination.mkdir(mode=0o700)

            # Exercise the actual descriptor CLI from a small project-owned
            # shell process so no destination pathname is supplied to it.
            def shell_copy(name: str) -> subprocess.CompletedProcess[str]:
                return subprocess.run(
                    ["bash", "-c",
                     "exec 3<\"$1\"; exec 4<\"$2\"; exec python3 -I \"$3\" copy "
                     "--source-fd 3 --destination-fd 4 --name \"$4\" --sha256 \"$5\" "
                     "--size \"$6\" --source-mode 644 --destination-mode 600 --uid \"$7\"",
                     "fixture", str(source), str(destination), str(helper), name,
                     digest, str(len(payload)), str(os.getuid())],
                    capture_output=True, text=True, check=False,
                )

            self.assertEqual(shell_copy("safe/leaf.bin").returncode, 1)
            # Intermediate directories are deliberately created by the
            # descriptor mkdir command, then copied with the same held FDs.
            mkdir = subprocess.run(
                ["bash", "-c",
                 "exec 3<\"$1\"; exec python3 -I \"$2\" mkdir --destination-fd 3 --name safe --mode 700",
                 "fixture", str(destination), str(helper)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(mkdir.returncode, 0, mkdir.stderr)
            self.assertEqual(shell_copy("safe/leaf.bin").returncode, 0)
            self.assertEqual((destination / "safe" / "leaf.bin").read_bytes(), payload)
            (destination / "safe" / "link.bin").symlink_to(source)
            self.assertNotEqual(shell_copy("safe/link.bin").returncode, 0)
            (destination / "intermediate").symlink_to(destination / "safe", target_is_directory=True)
            self.assertNotEqual(shell_copy("intermediate/other.bin").returncode, 0)
            self.assertNotEqual(shell_copy("safe/../escape.bin").returncode, 0)

            # Hold the destination directory, replace its public leaf, then
            # copy through the held FD. The replacement must remain empty;
            # the original held directory is the only write target.
            swapped = root / "swapped"
            swapped.mkdir(mode=0o700)
            swap_command = (
                "exec 3<\"$1\"; exec 4<\"$2\"; mv \"$2\" \"$2.old\"; "
                "mkdir -m 700 \"$2\"; exec python3 -I \"$3\" copy --source-fd 3 "
                "--destination-fd 4 --name held.bin --sha256 \"$4\" --size \"$5\" "
                "--source-mode 644 --destination-mode 600 --uid \"$6\""
            )
            swapped_result = subprocess.run(
                ["bash", "-c", swap_command, "fixture", str(source), str(swapped),
                 str(helper), digest, str(len(payload)), str(os.getuid())],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(swapped_result.returncode, 0, swapped_result.stderr)
            self.assertEqual((root / "swapped.old" / "held.bin").read_bytes(), payload)
            self.assertFalse((swapped / "held.bin").exists())

    def test_descriptor_broker_verifies_staged_files_from_held_root(self) -> None:
        """Point-of-use staged-surface checks reject mutation and symlinks."""
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        payload = b"verified staged payload\n"
        digest = hashlib.sha256(payload).hexdigest()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "runtime"
            nested = root / "overlay" / "Data"
            nested.mkdir(parents=True, mode=0o700)
            # ``mkdir(parents=True)`` applies the mode only to the leaf on
            # systems honoring the process umask.  The descriptor contract
            # requires every staged root/overlay directory to be owner-only.
            root.chmod(0o700)
            (root / "overlay").chmod(0o700)
            leaf = nested / "GrassOracle.dll"
            leaf.write_bytes(payload)
            leaf.chmod(0o600)
            root_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                def verify(name: str, kind: str = "file") -> subprocess.CompletedProcess[str]:
                    args = [
                        sys.executable, "-I", str(helper), "verify", "--root-fd", str(root_fd),
                        "--name", name, "--kind", kind, "--uid", str(os.getuid()), "--mode",
                        "600" if kind == "file" else "700",
                    ]
                    if kind == "file":
                        args.extend(["--size", str(len(payload)), "--sha256", digest])
                    return subprocess.run(args, pass_fds=(root_fd,), capture_output=True, text=True, check=False)

                self.assertEqual(verify("overlay", "directory").returncode, 0)
                self.assertEqual(verify("overlay/Data/GrassOracle.dll").returncode, 0)
                leaf.write_bytes(b"mutated staged payload\n")
                self.assertNotEqual(verify("overlay/Data/GrassOracle.dll").returncode, 0)
                leaf.write_bytes(payload)
                (nested / "link.dll").symlink_to(leaf)
                self.assertNotEqual(verify("overlay/Data/link.dll").returncode, 0)
            finally:
                os.close(root_fd)

    def test_descriptor_lock_helper_rejects_symlink_and_contends_on_existing_inode(self) -> None:
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary) / "private"
            parent.mkdir(mode=0o700)
            first = subprocess.Popen(
                [sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent),
                 "--leaf", ".land-v2-native.lock", "--", "/usr/bin/sh", "-c", "sleep 2"],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                time.sleep(0.2)
                second = subprocess.run(
                    [sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent),
                     "--leaf", ".land-v2-native.lock", "--", "/usr/bin/true"],
                    capture_output=True, text=True, check=False,
                )
                self.assertNotEqual(second.returncode, 0)
            finally:
                first.wait(timeout=5)
                if first.stdout is not None:
                    first.stdout.close()
                if first.stderr is not None:
                    first.stderr.close()
            target = parent / "target"
            target.write_text("lock-target\n", encoding="ascii")
            (parent / ".land-v2-native.lock").unlink()
            (parent / ".land-v2-native.lock").symlink_to(target)
            refused = subprocess.run(
                [sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent),
                 "--leaf", ".land-v2-native.lock", "--", "/usr/bin/true"],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(refused.returncode, 0)

    def test_descriptor_policy_accepts_fd_ten_and_rejects_in_place_mutation(self) -> None:
        """High-numbered held FDs require the bound size and digest too."""
        observer = ROOT / "scripts" / "observer-process-lifecycle.sh"
        cgroup = ROOT / "scripts" / "observer-cgroup-scope.sh"
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "held.py"
            source.write_text("held-source\n", encoding="ascii")
            source.chmod(0o644)
            command = r'''
set -eu
source="$1"
exec {held}<"$source"
while [ "$held" -lt 10 ]; do exec {padding}<"$source"; done
identity=$(stat -Lc '%d:%i:%u:%a' "/proc/self/fd/$held")
size=$(stat -Lc '%s' "/proc/self/fd/$held")
digest=$(sha256sum "/proc/self/fd/$held" | awk '{print $1}')
export F284B_DESCRIPTOR_MODE=1 F284B_HELD_FDS="$held" \
  F284B_HELD_FD_META="$held|$identity|$size|$digest"
source "$2"
source "$3"
observer_f284b_held_fd_path_is_safe "/proc/self/fd/$held" "$held" "$identity"
printf 'changed-source\n' >"$source"
if observer_f284b_held_fd_path_is_safe "/proc/self/fd/$held" "$held" "$identity"; then
  exit 9
fi
if observer_f284b_admit_cgroup_helper "/proc/self/fd/$held"; then
  exit 10
fi
'''
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(source), str(observer), str(cgroup)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_descriptor_parent_identity_walk_rejects_intermediate_symlink(self) -> None:
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            real = base / "real"
            real.mkdir(mode=0o700)
            identity = subprocess.run(
                [sys.executable, "-I", str(helper), "directory-identity", "--path", str(real),
                 "--uid", str(os.getuid()), "--mode", "700"],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(identity.returncode, 0, identity.stderr)
            link_parent = base / "link-parent"
            link_parent.symlink_to(real, target_is_directory=True)
            refused = subprocess.run(
                [sys.executable, "-I", str(helper), "directory-identity", "--path", str(link_parent),
                 "--uid", str(os.getuid()), "--mode", "700"],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(refused.returncode, 0)

    def test_lock_broker_closes_unallowlisted_inherited_descriptor(self) -> None:
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary) / "private"
            parent.mkdir(mode=0o700)
            extra = parent / "extra"
            extra.write_text("not-for-child\n", encoding="ascii")
            extra_fd = os.open(extra, os.O_RDONLY)
            try:
                result = subprocess.run(
                    [sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent), "--",
                     "/usr/bin/sh", "-c", "test ! -e /proc/self/fd/9"],
                    pass_fds=(extra_fd,), capture_output=True, text=True, check=False,
                )
            finally:
                os.close(extra_fd)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_lock_reexec_retains_authenticated_continuation_descriptors(self) -> None:
        """The lock owner keeps its parent/lock FDs across the held-source exec."""
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary) / "private"
            parent.mkdir(mode=0o700)
            script = parent / "held-continuation.sh"
            script.write_text(
                "#!/usr/bin/env bash\n"
                "set -eu\n"
                "test \"${F284B_LOCK_HELD}\" = 1\n"
                "test -r \"/proc/self/fd/${F284B_PARENT_FD}\"\n"
                "test -r \"/proc/self/fd/${F284B_LOCK_FD}\"\n"
                "printf '%s\\n' retained\n",
                encoding="ascii",
            )
            script.chmod(0o644)
            digest = hashlib.sha256(script.read_bytes()).hexdigest()
            result = subprocess.run(
                [
                    sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent),
                    "--", sys.executable, "-I", str(helper), "hold-exec", "--path", str(script),
                    "--sha256", digest, "--size", str(script.stat().st_size), "--mode", "644",
                    "--uid", str(os.getuid()), "--real-gate", "--", "marker",
                ],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "retained\n")

    def test_lock_reexec_retains_registered_descriptor_io_and_closes_transient(self) -> None:
        """The production broker keeps registered IO for its continuation.

        This follows the real inner boundary: descriptor IO is opened and
        registered before ``lock-exec``, the broker sanitizes inherited FDs,
        and the continuation executes a command through that same held IO
        descriptor.  An unrelated inherited descriptor must not cross the
        boundary.  Before the F-284B fix the continuation's interpreter path
        pointed at a descriptor that the broker had closed.
        """
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        lifecycle_source = lifecycle.read_text(encoding="ascii")
        self.assertIn('local io_fd="${F284B_DESCRIPTOR_IO_FD:-}"', lifecycle_source)
        self.assertNotIn('f284b_hold_authenticated_source "${io_tool}"', lifecycle_source)
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            parent = base / "private"
            parent.mkdir(mode=0o700)
            extra_path = base / "transient"
            extra_path.write_text("not retained\n", encoding="ascii")
            io_fd = os.open(helper, os.O_RDONLY)
            duplicate_io_fd = os.open(helper, os.O_RDONLY)
            extra_fd = os.open(extra_path, os.O_RDONLY)
            try:
                io_stat = os.fstat(io_fd)
                io_identity = f"{io_stat.st_dev}:{io_stat.st_ino}:{io_stat.st_uid}:{stat.S_IMODE(io_stat.st_mode):o}"
                io_size = io_stat.st_size
                io_sha = hashlib.sha256(helper.read_bytes()).hexdigest()
                environment = {
                    "F284B_DESCRIPTOR_MODE": "1",
                    "F284B_HELD_FDS": str(io_fd),
                    "F284B_HELD_FD_META": f"{io_fd}|{io_identity}|{io_size}|{io_sha}",
                    "F284B_DESCRIPTOR_IO_FD": str(io_fd),
                    "F284B_DESCRIPTOR_IO_IDENTITY": io_identity,
                    "F284B_DESCRIPTOR_IO_SIZE": str(io_size),
                    "F284B_DESCRIPTOR_IO_SHA256": io_sha,
                    "F284B_DESCRIPTOR_IO_PATH": f"/proc/self/fd/{io_fd}",
                }
                # A direct re-hold (the pre-fix inner path) is deliberately
                # represented by a second descriptor that is not registered.
                # The broker must close it, so a continuation attempting to
                # interpret it cannot accidentally execute replacement bytes.
                unregistered = subprocess.run(
                    [
                        sys.executable, "-I", str(helper), "lock-exec",
                        "--parent", str(parent), "--",
                        sys.executable, "-I", f"/proc/self/fd/{duplicate_io_fd}",
                        "directory-identity", "--path", str(parent),
                        "--uid", str(os.getuid()), "--mode", "700",
                    ],
                    env=environment, pass_fds=(io_fd, duplicate_io_fd, extra_fd),
                    capture_output=True, text=True, check=False,
                )
                self.assertNotEqual(unregistered.returncode, 0)
                continuation = (
                    "set -eu\n"
                    "io=\"$1\"\n"
                    "transient=\"$2\"\n"
                    "parent=\"$3\"\n"
                    "test -r \"/proc/self/fd/$io\"\n"
                    "test ! -e \"/proc/self/fd/$transient\"\n"
                    "exec /usr/bin/python3 -I \"/proc/self/fd/$io\" directory-identity "
                    "--path \"$parent\" --uid \"$(id -u)\" --mode 700\n"
                )
                result = subprocess.run(
                    [
                        sys.executable, "-I", str(helper), "lock-exec",
                        "--parent", str(parent), "--",
                        "/usr/bin/bash", "-c", continuation, "continuation",
                        str(io_fd), str(extra_fd), str(parent),
                    ],
                    env=environment, pass_fds=(io_fd, duplicate_io_fd, extra_fd),
                    capture_output=True, text=True, check=False,
                )
            finally:
                os.close(io_fd)
                os.close(duplicate_io_fd)
                os.close(extra_fd)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertRegex(result.stdout, rf"^[0-9]+:[0-9]+:{os.getuid()}:700\n$")

    def test_lock_reexec_closes_old_helpers_and_continuation_source(self) -> None:
        """Re-hold must not leak the pre-lock helper set or source stream."""
        helper = ROOT / "tools" / "f284b_descriptor_io.py"
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary) / "private"
            parent.mkdir(mode=0o700)
            script = parent / "held-continuation.sh"
            script.write_text(
                "#!/usr/bin/env bash\n"
                "set -eu\n"
                "source \"$2\"\n"
                "old=\"$3\"\n"
                "continuation=\"${F284B_CONTINUATION_SOURCE_FD}\"\n"
                "test -r \"/proc/self/fd/$continuation\"\n"
                "test -r \"/proc/self/fd/$old\"\n"
                "f284b_close_registered_helper_fds \"$old\"\n"
                "f284b_close_continuation_source\n"
                "test ! -e \"/proc/self/fd/$old\"\n"
                "test ! -e \"/proc/self/fd/$continuation\"\n"
                "test -r \"/proc/self/fd/${F284B_PARENT_FD}\"\n"
                "test -r \"/proc/self/fd/${F284B_LOCK_FD}\"\n"
                "printf '%s\n' closed\n",
                encoding="ascii",
            )
            script.chmod(0o644)
            old_path = parent / "old-helper"
            old_path.write_text("old helper\n", encoding="ascii")
            old_fd = os.open(old_path, os.O_RDONLY)
            try:
                environment = os.environ.copy()
                environment["F284B_HELD_FDS"] = str(old_fd)
                result = subprocess.run(
                    [
                        sys.executable, "-I", str(helper), "lock-exec", "--parent", str(parent),
                        "--", sys.executable, "-I", str(helper), "hold-exec", "--path", str(script),
                        "--sha256", hashlib.sha256(script.read_bytes()).hexdigest(),
                        "--size", str(script.stat().st_size), "--mode", "644",
                        "--uid", str(os.getuid()), "--", "marker", str(lifecycle), str(old_fd),
                    ],
                    env=environment, pass_fds=(old_fd,),
                    capture_output=True, text=True, check=False,
                )
            finally:
                os.close(old_fd)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "closed\n")

    def test_shared_descriptor_scope_and_real_prefix_scanner_accept_held_proc_fd(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
        scanner = ROOT / "scripts" / "observer-prefix-process-scan.py"
        with tempfile.TemporaryDirectory() as temporary:
            runtime = Path(temporary) / "runtime"
            runtime.mkdir(mode=0o700)
            shell = r'''
set -e
root="$1"
mkdir -m 700 "$root/compatdata" "$root/compatdata/pfx"
exec {runtime_fd}<"$root"
runtime_identity=$(stat -Lc '%d:%i' "/proc/self/fd/$runtime_fd")
IFS=: read -r runtime_device runtime_inode <<<"$runtime_identity"
source "$2"
export OBSERVER_DESCRIPTOR_BOUND_ROOTS=1
export OBSERVER_DESCRIPTOR_SUPERVISOR_PID=$$
export OBSERVER_DESCRIPTOR_RUNTIME_FD=$runtime_fd
export OBSERVER_DESCRIPTOR_RUNTIME_DEVICE=$runtime_device
export OBSERVER_DESCRIPTOR_RUNTIME_INODE=$runtime_inode
export OBSERVER_DESCRIPTOR_RUNTIME_ROOT="/proc/$$/fd/$runtime_fd"
export OBSERVER_DESCRIPTOR_DATA_PATH="/proc/$$/fd/$runtime_fd/compatdata"
export OBSERVER_DESCRIPTOR_PREFIX_PATH="/proc/$$/fd/$runtime_fd/compatdata/pfx"
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=$runtime_fd
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=$runtime_device
export OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=$runtime_inode
export OBSERVER_PREFIX_RUNTIME_ROOT="$OBSERVER_DESCRIPTOR_RUNTIME_ROOT"
export OBSERVER_PREFIX_DATA_PATH="$OBSERVER_DESCRIPTOR_DATA_PATH"
export OBSERVER_PREFIX_PATH="$OBSERVER_DESCRIPTOR_PREFIX_PATH"
export OBSERVER_PREFIX_SCAN_TOOL="$3"
observer_prefix_scope_is_safe "$OBSERVER_DESCRIPTOR_RUNTIME_ROOT" "$OBSERVER_DESCRIPTOR_DATA_PATH" "$OBSERVER_DESCRIPTOR_PREFIX_PATH"
observer_prefix_scan
test "$OBSERVER_PREFIX_SCAN_STATUS" = 0
test "${#OBSERVER_PREFIX_IDENTITIES[@]}" = 0
bad_inode=$((runtime_inode + 1))
OBSERVER_DESCRIPTOR_RUNTIME_INODE=$bad_inode
if observer_prefix_scope_is_safe "$OBSERVER_DESCRIPTOR_RUNTIME_ROOT" "$OBSERVER_DESCRIPTOR_DATA_PATH" "$OBSERVER_DESCRIPTOR_PREFIX_PATH"; then
  exit 9
fi
'''
            result = subprocess.run(
                ["bash", "-c", shell, "fixture", str(runtime),
                 str(lifecycle), str(scanner)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_observer_source_boundary_requires_held_files_and_ignores_replaced_leaves(self) -> None:
        """Observer source is descriptor-held, never a mutable project leaf."""
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            cgroup = root / "cgroup.sh"
            observer = root / "observer.sh"
            scanner = root / "scanner.py"
            cgroup.write_text("HELD_CGROUP=1\n", encoding="ascii")
            observer.write_text("HELD_OBSERVER=1\n", encoding="ascii")
            scanner.write_text("# held scanner\n", encoding="ascii")
            for path in (cgroup, observer, scanner):
                path.chmod(0o644)
            command = r'''
source "$1"
exec {cfd}<"$2"
exec {ofd}<"$3"
exec {sfd}<"$4"
mv "$2" "$2.replaced"
printf 'replacement\n' >"$2"
mv "$3" "$3.replaced"
printf 'replacement\n' >"$3"
F284B_CGROUP_SCOPE_FD=$cfd F284B_OBSERVER_LIFECYCLE_FD=$ofd F284B_PREFIX_SCANNER_FD=$sfd \
  f284b_source_reviewed_observers "$5" || exit 1
[[ "${HELD_CGROUP:-}" == 1 && "${HELD_OBSERVER:-}" == 1 ]] || exit 1
[[ "${OBSERVER_PREFIX_SCAN_TOOL:-}" == /proc/self/fd/* ]] || exit 1
unset F284B_CGROUP_SCOPE_FD F284B_OBSERVER_LIFECYCLE_FD F284B_PREFIX_SCANNER_FD
! f284b_source_reviewed_observers "$5"
'''
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle), str(cgroup),
                 str(observer), str(scanner), str(root)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual((root / "cgroup.sh").read_text(encoding="ascii"), "replacement\n")
            self.assertEqual((root / "observer.sh").read_text(encoding="ascii"), "replacement\n")

    def test_post_preflight_runner_replacement_is_refused_by_held_packet_binding(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh"
        runner_bytes = RUNNER.read_bytes()
        runner_digest = hashlib.sha256(runner_bytes).hexdigest()
        with tempfile.TemporaryDirectory() as temporary:
            replacement = Path(temporary) / "runner-replacement.sh"
            mutated = bytearray(runner_bytes)
            mutated[-1] = ord("\n") if mutated[-1] != ord("\n") else ord(" ")
            replacement.write_bytes(mutated)
            replacement.chmod(0o755)
            command = r'''
source "$1"
F284B_RUNNER_PATH="$2" F284B_RUNNER_SIZE="$3" F284B_RUNNER_SHA256="$4" \
  f284b_hold_project_helpers "$5"
'''
            result = subprocess.run(
                ["bash", "-c", command, "fixture", str(lifecycle), str(replacement),
                 str(len(runner_bytes)), runner_digest, str(ROOT)],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(replacement.read_bytes(), bytes(mutated))


if __name__ == "__main__":
    unittest.main()
