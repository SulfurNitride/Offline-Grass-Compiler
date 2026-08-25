#!/usr/bin/env python3
"""Static and strict-contract tests for the synthetic mapped-image probe."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import stat
import tempfile
import unittest
from unittest import mock
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


validator = load("mapped_image_identity_validator", ROOT / "tools/validate_mapped_image_identity.py")
runner = load("mapped_image_identity_runner", ROOT / "tools/run_mapped_image_identity.py")


def sha(payload: bytes) -> str:
    return hashlib.sha256(payload).hexdigest()


def artifact(status: str = "confirmed-selected-proton") -> dict:
    a = b"project-owned-pe-A"
    b = b"project-owned-pe-B"
    runtime = {key: "0" * 64 for key in (
        "proton_script_sha256", "wineserver_sha256", "wine64_sha256",
        "ntdll_unix_sha256", "ntdll_windows_sha256",
    )}
    return {
        "artifact_schema": "ogc.mapped-image-identity",
        "artifact_version": 1,
        "operation_nonce": "0123456789abcdef0123456789abcdef",
        "status": status,
        "reason": "confirmed-controls" if status.startswith("confirmed") else "semantics-different",
        "runtime": runtime,
        "fixtures": {
            "a": {"sha256": sha(a), "size": len(a), "marker": "A"},
            "b": {"sha256": sha(b), "size": len(b), "marker": "B"},
        },
        "replacement": {
            "same_directory": True,
            "source_before_sha256": sha(b), "source_before_inode": 1010,
            "source_after_absent": True,
            "destination_before_sha256": sha(a), "destination_before_inode": 100,
            "destination_after_sha256": sha(b), "destination_after_inode": 1010,
            "inode_distinct": True,
        },
        "observations": {
            "module": {"mem_image": True, "mapped_filename_available": True},
            "current_file": {"sha256": sha(b), "size": len(b), "marker": "B"},
            "retained_a": {"sha256": sha(a), "size": len(a), "marker": "A"},
            "replacement_b": {"sha256": sha(b), "size": len(b), "marker": "B"},
        },
        "nt_are_mapped_files_the_same": {
            "export": "resolved",
            "module_vs_retained_a": {"return_code": "0x00000000", "classification": "same"},
            "module_vs_replacement_b": {"return_code": "0xc00000d4", "classification": "different"},
            "retained_a_vs_replacement_b": {"return_code": "0xc00000d4", "classification": "different"},
        },
        "controls": {
            "module_vs_retained_a": "same",
            "module_vs_replacement_b": "different",
            "retained_a_vs_replacement_b": "different",
        },
        "cleanup": {
            "unit": "ogc-mapped-image-identity-20260824T120000Z-100-200.service",
            "unit_state": "collected", "tagged_survivors": 0,
            "runtime_root_state": "removed",
        },
    }


class MappedImageIdentityTests(unittest.TestCase):
    def test_validator_accepts_exact_synthetic_contract(self) -> None:
        validator.validate_artifact(artifact(), expected_nonce="0123456789abcdef0123456789abcdef")

    def test_duplicate_keys_are_rejected_recursively(self) -> None:
        payload = b'{"artifact_schema":"ogc.mapped-image-identity","nested":{"x":1,"x":2}}'
        with self.assertRaises(validator.ValidationError):
            validator.parse_bytes(payload)

    def test_wrong_positive_control_is_rejected(self) -> None:
        value = artifact()
        value["controls"]["module_vs_retained_a"] = "different"
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)

    def test_wrong_negative_status_is_rejected(self) -> None:
        value = artifact()
        value["nt_are_mapped_files_the_same"]["module_vs_replacement_b"]["return_code"] = "0x00000000"
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)

    def test_unsupported_export_requires_not_called_controls(self) -> None:
        value = artifact("unsupported-selected-proton")
        value["reason"] = "export-absent"
        value["nt_are_mapped_files_the_same"]["export"] = "absent"
        for name in runner.PAIR_NAMES:
            value["nt_are_mapped_files_the_same"][name] = {
                "return_code": "not-called", "classification": "not-established",
            }
            value["controls"][name] = "not-established"
        validator.validate_artifact(value)

    def test_raw_paths_extra_fields_and_bool_integer_are_rejected(self) -> None:
        value = artifact()
        value["observations"]["module"]["path"] = "Z:\\secret"
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)
        value = artifact()
        value["observations"]["module"]["mem_image"] = 1
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)

    def _write_artifact_pair(self, directory: Path, value: dict | None = None) -> Path:
        path = directory / "MappedImageIdentity.json"
        payload = json.dumps(value or artifact(), sort_keys=True, separators=(",", ":")).encode() + b"\n"
        path.write_bytes(payload)
        os.chmod(path, 0o600)
        sidecar = path.with_name(path.name + ".sha256")
        sidecar.write_bytes(f"{sha(payload)}  {path.name}\n".encode())
        os.chmod(sidecar, 0o600)
        return path

    def test_output_permissions_and_sidecar_pair_are_bounded(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = self._write_artifact_pair(Path(temporary))
            self.assertEqual(stat.S_IMODE(path.stat().st_mode), 0o600)
            sidecar = path.with_name(path.name + ".sha256")
            self.assertEqual(stat.S_IMODE(sidecar.stat().st_mode), 0o600)
            validator.validate_pair_file(path)
            os.chmod(path, 0o644)
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)

    def test_sidecar_missing_malformed_wrong_digest_mode_and_symlink_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            path = self._write_artifact_pair(root)
            sidecar = path.with_name(path.name + ".sha256")
            sidecar.unlink()
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)
            sidecar.write_bytes(b"not a digest\n")
            os.chmod(sidecar, 0o600)
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)
            sidecar.write_bytes(b"0" * 64 + b"  MappedImageIdentity.json\n")
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)
            sidecar.write_bytes(f"{sha(path.read_bytes())}  {path.name}\n".encode())
            os.chmod(sidecar, 0o644)
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)
            os.chmod(sidecar, 0o600)
            replacement = root / "replacement.sha256"
            replacement.write_bytes(sidecar.read_bytes())
            os.chmod(replacement, 0o600)
            sidecar.unlink()
            sidecar.symlink_to(replacement)
            with self.assertRaises(validator.ValidationError):
                validator.validate_pair_file(path)

    def test_sidecar_replacement_between_held_and_namespace_stats_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            path = self._write_artifact_pair(root)
            sidecar = path.with_name(path.name + ".sha256")
            replacement = root / "replacement.sha256"
            replacement.write_bytes(sidecar.read_bytes())
            os.chmod(replacement, 0o600)
            original = validator._final_restat

            def replace_during_final(check_path, fd, expected, label):
                if label == "artifact sidecar":
                    os.replace(replacement, sidecar)
                return original(check_path, fd, expected, label)

            with mock.patch.object(validator, "_final_restat", side_effect=replace_during_final):
                with self.assertRaises(validator.ValidationError):
                    validator.validate_pair_file(path)

    def test_observation_sizes_must_cross_bind_to_fixture_sizes(self) -> None:
        value = artifact()
        value["observations"]["current_file"]["size"] += 1
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)
        value = artifact()
        value["observations"]["retained_a"]["size"] += 1
        with self.assertRaises(validator.ValidationError):
            validator.validate_artifact(value)

    def test_replacement_inode_and_hash_control_is_explicit(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            destination = root / "probe.exe"
            source = root / "probe-b.exe"
            destination.write_bytes(b"A")
            source.write_bytes(b"B")
            before = destination.stat().st_ino
            source_before = source.stat().st_ino
            os.replace(source, destination)
            self.assertFalse(source.exists())
            self.assertNotEqual(before, destination.stat().st_ino)
            self.assertNotEqual(source_before, before)

    def test_runner_is_fail_closed_for_fake_proton_and_timeout_bounds(self) -> None:
        self.assertGreater(runner.TIMEOUT_SECONDS, 0)
        self.assertEqual(runner.MAX_CHILD_OUTPUT, 64 * 1024)
        with self.assertRaises(runner.RunnerError):
            runner._canonical_runtime(Path("/definitely/not/a/Proton"))

    def test_fake_proton_symlink_and_noncanonical_inputs_are_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            real = root / "real"
            real.mkdir()
            link = root / "link"
            link.symlink_to(real, target_is_directory=True)
            with self.assertRaises(runner.RunnerError):
                runner._canonical_runtime(link)
            source = root / "source.exe"
            source.write_bytes(b"PE")
            alias = root / "alias.exe"
            alias.symlink_to(source)
            with self.assertRaises(runner.RunnerError):
                runner._canonical_regular(alias, "fake PE")

    def test_runner_contains_exact_replacement_timeout_and_cleanup_hooks(self) -> None:
        source = (ROOT / "tools/run_mapped_image_identity.py").read_text(encoding="utf-8")
        for fragment in (
            "os.replace(source, destination)", "TIMEOUT_SECONDS", "_hold_scope_cgroup",
            "validate_pair_file", "_remove_and_publish_removed", "escaped runtime/private",
            "runtime_root_state", "os.umask(0o077)",
        ):
            self.assertIn(fragment, source)
        self.assertNotIn("cmdline", source)
        self.assertNotIn('Path("/proc")', source)

    def test_outer_rejects_symlink_inputs_before_private_run_creation(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            proton = root / "proton"
            proton.mkdir()
            proton_link = root / "proton-link"
            proton_link.symlink_to(proton, target_is_directory=True)
            fixture_a = root / "a.exe"
            fixture_b = root / "b.exe"
            fixture_a.write_bytes(b"A")
            fixture_b.write_bytes(b"B")
            for fixture in (fixture_a, fixture_b):
                os.chmod(fixture, 0o600)
            args = runner.build_parser().parse_args([
                "--proton-root", str(proton_link), "--probe-a", str(fixture_a), "--probe-b", str(fixture_b),
            ])
            with mock.patch.object(runner.subprocess, "run") as run, \
                    mock.patch.object(runner, "_mkdir_new") as mkdir_new:
                with self.assertRaises(runner.RunnerError):
                    runner._outer(args)
                run.assert_not_called()
                mkdir_new.assert_not_called()
            probe_link = root / "a-link.exe"
            probe_link.symlink_to(fixture_a)
            args = runner.build_parser().parse_args([
                "--proton-root", str(proton), "--probe-a", str(probe_link), "--probe-b", str(fixture_b),
            ])
            with mock.patch.object(runner, "_mkdir_new") as mkdir_new:
                with self.assertRaises(runner.RunnerError):
                    runner._outer(args)
                mkdir_new.assert_not_called()

    def test_cleanup_deletion_failure_keeps_truthful_retained_state(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            capture = root / "capture"
            capture.mkdir(mode=0o700)
            path = self._write_artifact_pair(capture)
            value = artifact()
            value["cleanup"]["runtime_root_state"] = "retained"
            with mock.patch.object(runner, "_remove_exact_runtime_root",
                                   side_effect=runner.RunnerError("simulated deletion failure")):
                with self.assertRaises(runner.RunnerError):
                    runner._remove_and_publish_removed(capture, value, root / "mapped-image-identity-test",
                                                       root, value["operation_nonce"])
            self.assertEqual(value["cleanup"]["runtime_root_state"], "retained")

    def test_cleanup_publication_failure_does_not_rewrite_removed_claim(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            capture = root / "capture"
            capture.mkdir(mode=0o700)
            value = artifact()
            value["cleanup"]["runtime_root_state"] = "retained"
            path = self._write_artifact_pair(capture, value)
            runtime_root = root / "mapped-image-identity-test"
            runtime_root.mkdir(mode=0o700)
            with mock.patch.object(runner, "_rewrite_artifact",
                                   side_effect=runner.RunnerError("simulated publication failure")):
                with self.assertRaises(runner.CleanupPublicationError):
                    runner._remove_and_publish_removed(capture, value, runtime_root, root,
                                                       value["operation_nonce"])
            self.assertFalse(runtime_root.exists())
            self.assertEqual(validator.validate_pair_file(path)["cleanup"]["runtime_root_state"],
                             "retained")

    def test_child_partial_duplicate_and_race_like_outputs_are_rejected(self) -> None:
        with self.assertRaises(runner.RunnerError):
            runner._parse_child(b"OGC-MAPPED-IMAGE-IDENTITY-CHILD-V1\nmodule_mem_image=true\n")
        with self.assertRaises(runner.RunnerError):
            runner._parse_child(
                b"OGC-MAPPED-IMAGE-IDENTITY-CHILD-V1\nmodule_mem_image=true\nmodule_mem_image=false\n"
            )

    def test_project_contract_has_no_game_dependency_in_probe_or_runner(self) -> None:
        probe = (ROOT / "tests/mapped_image_identity_probe.cpp").read_text(encoding="utf-8")
        run = (ROOT / "tools/run_mapped_image_identity.py").read_text(encoding="utf-8")
        self.assertNotIn("SkyrimSE.exe", probe)
        self.assertNotIn("SkyrimSE.exe", run)
        self.assertNotIn("SKSE", probe)
        self.assertNotIn("489830", run)

    def test_sources_keep_a_and_b_distinct(self) -> None:
        source = (ROOT / "tests/mapped_image_identity_probe.cpp").read_text(encoding="utf-8")
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("OGC-MAPPED-IMAGE-FIXTURE-A-20260824", source)
        self.assertIn("OGC-MAPPED-IMAGE-FIXTURE-B-20260824", source)
        self.assertIn("SEC_IMAGE", source)
        self.assertIn("NtAreMappedFilesTheSame", source)
        self.assertIn("operation_nonce=%s", source)
        self.assertIn("BCRYPT_HASH_LENGTH", source)
        self.assertIn("object_result_size == sizeof(DWORD)", source)
        self.assertIn("hash_result_size == sizeof(DWORD)", source)
        self.assertIn("hash_length == 32", source)
        self.assertIn("object_size <= 1024 * 1024", source)
        self.assertIn("close_image(result);", source)
        self.assertIn("ogc_mapped_image_identity_probe_a", cmake)
        self.assertIn("ogc_mapped_image_identity_probe_b", cmake)


if __name__ == "__main__":
    unittest.main()
