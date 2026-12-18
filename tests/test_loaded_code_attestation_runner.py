#!/usr/bin/env python3
"""Offline admission and fake lifecycle tests for schema-8 runner."""

from __future__ import annotations

import fcntl
import importlib.util
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
RUNNER = ROOT / "scripts" / "run-oracle-loaded-code-attestation-isolated.sh"
NATIVE = Path(
    os.environ.get("OGC_F284B_TEST_NATIVE") or
    ROOT / "build" / "offline" / "ogc_f284b_bootstrap"
).resolve()
WRAPPER_REFUSAL = (
    "f284b-wrapper-refused: native ELF is the sole reviewed F-284B admission "
    "entry; invoke build/offline/ogc_f284b_bootstrap directly"
)
TOOLS = ROOT / "tools"
spec = importlib.util.spec_from_file_location("loaded_code_attestation_runner_module", TOOLS / "run_loaded_code_attestation_v8.py")
assert spec and spec.loader
RUNNER_MODULE = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = RUNNER_MODULE
spec.loader.exec_module(RUNNER_MODULE)


class LoadedCodeAttestationRunnerTests(unittest.TestCase):
    def test_real_child_environment_is_exact_allowlist(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            root.chmod(0o700)
            runtime_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            capture_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                values = RUNNER_MODULE.environment_contract(runtime_fd, capture_fd)
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
        self.assertEqual(set(values), {
            "GRASS_ORACLE_MODE", "GRASS_ORACLE_LOADED_CODE_CONTRACT",
            "GRASS_ORACLE_LOADED_CODE_ARTIFACT_ID", "GRASS_ORACLE_LOADED_CODE_ARTIFACT_CONTRACT_SHA256",
            "GRASS_ORACLE_LOADED_CODE_MANIFEST_SHA256", "GRASS_ORACLE_LOADED_CODE_ROLE",
            "GRASS_ORACLE_LOADED_CODE_RUN_ID", "GRASS_ORACLE_LOADED_CODE_REPETITION",
            "GRASS_ORACLE_RUNTIME", "GRASS_ORACLE_TARGET_RVA", "GRASS_ORACLE_TARGET_SIZE",
            "GRASS_ORACLE_EXPECTED_DISK_SHA256", "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_ID",
            "GRASS_ORACLE_LOADED_CODE_ADJACENT_ID", "GRASS_ORACLE_LOADED_CODE_TARGET_RVA",
            "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SHA256",
            "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SIZE",
            "GRASS_ORACLE_LOADED_CODE_ADJACENT_RVA", "GRASS_ORACLE_LOADED_CODE_TARGET_SIZE",
            "GRASS_ORACLE_LOADED_CODE_EXPECTED_DISK_SHA256", "GRASS_ORACLE_RUNTIME_ROOT",
            "GRASS_ORACLE_LOADED_CODE_IMAGE_SHA256",
            "GRASS_ORACLE_CAPTURE_ROOT", "HOME", "WINEPREFIX", "STEAM_COMPAT_DATA_PATH",
            "STEAM_COMPAT_CLIENT_INSTALL_PATH", "STEAM_COMPAT_APP_ID", "SteamAppId", "SteamGameId",
            "PROTON_LOG", "PROTON_LOG_DIR", "LC_ALL", "LANG", "TERM",
            "PYTHONNOUSERSITE", "PATH",
        })
        self.assertEqual(values["GRASS_ORACLE_MODE"], "loaded-code-attestation-v8")
        self.assertEqual(values["GRASS_ORACLE_LOADED_CODE_ROLE"], "loaded-code-01")
        self.assertEqual(values["GRASS_ORACLE_LOADED_CODE_REPETITION"], "1")
        self.assertEqual(values["GRASS_ORACLE_TARGET_SIZE"], "349")
        self.assertEqual(values["GRASS_ORACLE_LOADED_CODE_IMAGE_SHA256"], RUNNER_MODULE.contract.IMAGE_SHA256)
        self.assertEqual(values["GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SHA256"], RUNNER_MODULE.contract.ADDRESS_LIBRARY_SHA256)

    def test_preflight_and_command_are_process_free_and_create_no_roots(self) -> None:
        preflight = subprocess.run(
            [str(NATIVE), "--preflight", "--project-root", str(ROOT)],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(preflight.returncode, 0, preflight.stderr)
        value = json.loads(preflight.stdout)
        self.assertEqual(value["artifact_id"], "ogc-loaded-code-attestation-probe-v1")
        self.assertEqual(value["artifact_contract_sha256"], RUNNER_MODULE.contract.ARTIFACT_CONTRACT_SHA256)
        self.assertEqual(value["target_size"], 349)
        self.assertEqual(value["image_sha256"], RUNNER_MODULE.contract.IMAGE_SHA256)
        self.assertEqual(value["address_library_sha256"], RUNNER_MODULE.contract.ADDRESS_LIBRARY_SHA256)
        self.assertEqual(value["address_library_size"], RUNNER_MODULE.contract.ADDRESS_LIBRARY_SIZE)
        self.assertFalse(value["real_launch_enabled"])
        self.assertEqual(value["launch"], "disabled-until-cgroup-prefix-boundary")
        self.assertFalse(value["roots_created"])
        self.assertFalse(value["runtime_launched"])
        printed = subprocess.run(
            [str(NATIVE), "--print-command", "--project-root", str(ROOT)],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(printed.returncode, 0, printed.stderr)
        self.assertEqual(json.loads(printed.stdout)["runtime_launched"], False)
        self.assertFalse(json.loads(printed.stdout)["real_launch_enabled"])

    def test_fresh_role_bound_roots_and_fake_modes_never_publish_native_names(self) -> None:
        for mode in ("match", "mismatch", "refused", "malformed", "missing"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as temporary:
                parent = Path(temporary)
                capture_parent = parent / "captures" / "private"
                runtime_parent = parent / "runtime" / "private"
                capture_parent.mkdir(parents=True, mode=0o700)
                runtime_parent.mkdir(parents=True, mode=0o700)
                name = f"land-loaded-code-loaded-code-01-test-{mode}"
                result = subprocess.run([str(RUNNER), "--fake-child", mode, "--capture-root", str(capture_parent / name), "--runtime-root", str(runtime_parent / name)], capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, 0, result.stderr)
                capture = capture_parent / name
                self.assertEqual(stat.S_IMODE(capture.stat().st_mode), 0o700)
                self.assertFalse((capture / "LoadedCodeTerminal.json").exists())
                self.assertFalse((capture / "LoadedCodeEnvelope.json").exists())
                self.assertFalse((capture / "GrassOracle.raw.log").exists())
                runner_terminal = json.loads((capture / "LoadedCodeRunnerTerminal.json").read_text())
                self.assertFalse(runner_terminal["native_execution"])
                self.assertFalse(json.loads((capture / "LoadedCodeLifecycle.json").read_text())["retry_performed"])

    def test_every_fake_artifact_is_rejected_by_production_normalizer_and_publisher(self) -> None:
        """Every full fake run artifact is rejected by production tooling."""
        normalizer = TOOLS / "normalize_loaded_code_attestation_v8.py"
        fake_child = TOOLS / "fake_loaded_code_attestation_v8_child.py"
        fake_source = fake_child.read_text(encoding="utf-8")
        self.assertNotIn("validate_record", fake_source)
        self.assertNotIn("TERMINAL_EVENT", fake_source)
        for mode in ("match", "mismatch", "refused", "malformed", "missing"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as temporary:
                parent = Path(temporary)
                capture_parent = parent / "captures" / "private"
                runtime_parent = parent / "runtime" / "private"
                capture_parent.mkdir(parents=True, mode=0o700)
                runtime_parent.mkdir(parents=True, mode=0o700)
                for directory in (capture_parent, runtime_parent):
                    directory.chmod(0o700)
                name = f"land-loaded-code-loaded-code-01-full-{mode}"
                root = capture_parent / name
                runtime = runtime_parent / name
                result = subprocess.run(
                    [str(RUNNER), "--fake-child", mode, "--capture-root", str(root),
                     "--runtime-root", str(runtime)],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                produced = sorted(
                    path for path in root.rglob("*")
                    if stat.S_ISREG(os.lstat(path).st_mode)
                )
                self.assertTrue(produced)
                self.assertNotIn("LoadedCodeTerminal.json", {path.name for path in produced})
                self.assertNotIn("LoadedCodeEnvelope.json", {path.name for path in produced})
                if mode == "missing":
                    self.assertEqual([path.name for path in produced], [
                        "LoadedCodeLifecycle.json", "LoadedCodeRunnerTerminal.json",
                    ])
                else:
                    self.assertEqual(sorted(path.name for path in produced), [
                        "LoadedCodeFake.json", "LoadedCodeLifecycle.json",
                        "LoadedCodeRunnerTerminal.json",
                    ])
                publication = parent / "publication"
                publication.mkdir(mode=0o700)
                publication_output = publication / "LoadedCodeTerminal.json"
                for candidate in produced:
                    validate = subprocess.run(
                        [sys.executable, "-I", str(normalizer), "--terminal", "--input", str(candidate), "--validate-only"],
                        capture_output=True, text=True, check=False,
                    )
                    self.assertNotEqual(validate.returncode, 0)
                    native_output = root / "LoadedCodeTerminal.json"
                    publish = subprocess.run(
                        [sys.executable, "-I", str(normalizer), "--terminal", "--publish-validated",
                         "--input", str(candidate), "--output", str(publication_output)],
                        input=candidate.read_text(encoding="ascii"),
                        capture_output=True, text=True, check=False,
                    )
                    self.assertNotEqual(publish.returncode, 0)
                    self.assertFalse(native_output.exists())
                    self.assertFalse(publication_output.exists())
                    self.assertFalse((root / "LoadedCodeEnvelope.json").exists())

    def test_preexisting_generic_cross_role_and_mismatched_roots_refuse_before_staging(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary)
            cp = parent / "captures" / "private"
            rp = parent / "runtime" / "private"
            cp.mkdir(parents=True, mode=0o700)
            rp.mkdir(parents=True, mode=0o700)
            generic = cp / "land-v7-run-01-old"
            generic.mkdir(mode=0o700)
            result = subprocess.run([str(RUNNER), "--fake-child", "missing", "--capture-root", str(generic), "--runtime-root", str(rp / generic.name)], capture_output=True, text=True, check=False)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse((rp / generic.name).exists())
            invalid = subprocess.run([str(RUNNER), "--fake-child", "missing", "--capture-root", str(cp / "generic"), "--runtime-root", str(rp / "generic")], capture_output=True, text=True, check=False)
            self.assertNotEqual(invalid.returncode, 0)
            self.assertFalse((cp / "generic").exists())

    def test_shared_v2_v6_identity_lock_contention_prevents_root_creation(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary)
            cp = parent / "captures" / "private"
            rp = parent / "runtime" / "private"
            cp.mkdir(parents=True, mode=0o700)
            rp.mkdir(parents=True, mode=0o700)
            lock_path = rp / ".land-v2-native.lock"
            lock_fd = lock_path.open("w+")
            lock_path.chmod(0o600)
            fcntl.flock(lock_fd.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            try:
                name = "land-loaded-code-loaded-code-01-contention"
                result = subprocess.run([str(RUNNER), "--fake-child", "missing", "--capture-root", str(cp / name), "--runtime-root", str(rp / name)], capture_output=True, text=True, check=False)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse((cp / name).exists())
                self.assertFalse((rp / name).exists())
            finally:
                fcntl.flock(lock_fd.fileno(), fcntl.LOCK_UN)
                lock_fd.close()

    def test_real_launch_requires_all_review_fields_before_any_root(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary)
            cp = parent / "captures" / "private"
            rp = parent / "runtime" / "private"
            cp.mkdir(parents=True, mode=0o700)
            rp.mkdir(parents=True, mode=0o700)
            name = "land-loaded-code-loaded-code-01-review"
            result = subprocess.run([str(RUNNER), "--launch", "--review-approved", "--review-token", "wrong", "--capture-root", str(cp / name), "--runtime-root", str(rp / name)], capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 3)
            self.assertIn(WRAPPER_REFUSAL, result.stderr)
            self.assertFalse((cp / name).exists())
            self.assertFalse((rp / name).exists())

    def test_real_source_identities_are_bound_before_root_creation(self) -> None:
        # Python is deliberately fake/preflight-only.  There is no callable
        # direct-real function whose arguments could be patched around the
        # shell cgroup/prefix owner boundary.
        source = (TOOLS / "run_loaded_code_attestation_v8.py").read_text(encoding="ascii")
        self.assertFalse(hasattr(RUNNER_MODULE, "run_real"))
        self.assertNotIn("def run_real", source)
        self.assertNotIn("_launch_owned_process", source)
        self.assertNotIn("start_new_session", source)

    def test_python_entrypoint_has_no_real_launch_cli_or_process_group_draft(self) -> None:
        source = (TOOLS / "run_loaded_code_attestation_v8.py").read_text(encoding="ascii")
        self.assertNotIn("--launch", source)
        self.assertNotIn("--loader", source)
        self.assertNotIn("--game-exe", source)
        self.assertNotIn("--proton", source)
        self.assertNotIn("--gamescope", source)
        self.assertNotIn("--address-library", source)
        self.assertNotIn("--steamclient", source)
        self.assertNotIn("run_real", source)
        self.assertNotIn("_wait_owned_process", source)
        self.assertNotIn("_launch_owned_process", source)
        self.assertNotIn("start_new_session", source)

    def test_real_launch_is_closed_until_reviewed_cgroup_prefix_boundary(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            parent = Path(temporary)
            cp = parent / "captures" / "private"
            rp = parent / "runtime" / "private"
            cp.mkdir(parents=True, mode=0o700)
            rp.mkdir(parents=True, mode=0o700)
            name = "land-loaded-code-loaded-code-01-disabled"
            result = subprocess.run(
                [str(RUNNER), "--launch", "--review-approved",
                 "--review-token", RUNNER_MODULE.REVIEW_TOKEN,
                 "--capture-root", str(cp / name), "--runtime-root", str(rp / name)],
                capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 3)
            self.assertIn(WRAPPER_REFUSAL, result.stderr)
            self.assertFalse((cp / name).exists())
            self.assertFalse((rp / name).exists())

    def test_owned_process_timeout_cleans_descendant_group(self) -> None:
        process = subprocess.Popen(
            [sys.executable, "-c", "import subprocess,sys,time; subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(10)']); time.sleep(10)"],
            start_new_session=True,
        )
        exit_status, cleanup_status, survivor_count = RUNNER_MODULE._wait_fake_child_process(process, timeout_seconds=0.1)
        self.assertIsNone(exit_status)
        self.assertEqual(cleanup_status, "clean")
        self.assertEqual(survivor_count, 0)

    def test_real_layout_collects_private_log_and_uses_owned_boundary(self) -> None:
        source = (ROOT / "scripts" / "observer-loaded-code-attestation-f284b-lifecycle.sh").read_text(encoding="utf-8")
        self.assertIn('skse64_loader.exe', source)
        self.assertIn('versionlib-1-6-1170-0.bin', source)
        self.assertIn('GrassOracle.log', source)
        self.assertIn('observer_runner_cleanup', source)
        self.assertIn('observer_prefix_scan', source)
        self.assertNotIn('start_new_session', source)
        python_source = (TOOLS / "run_loaded_code_attestation_v8.py").read_text(encoding="utf-8")
        self.assertNotIn("_collect_native_log", python_source)
        self.assertNotIn("_subprocess_normalize", python_source)
        self.assertNotIn("_publish_native", python_source)
        self.assertIn('"cleanup_status": args.cleanup_status', (TOOLS / "write_loaded_code_attestation_runner_outcome.py").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
