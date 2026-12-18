from __future__ import annotations

import importlib.util
import json
import os
import pathlib
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


PUBLISHER = load_module(
    ROOT / "tools" / "write_collision_capture_manifest.py",
    "capture_validation_publisher",
)
VALIDATOR = load_module(
    ROOT / "tools" / "validate_collision_capture.py",
    "capture_log_validator",
)
EVIDENCE_FIXTURES = load_module(
    ROOT / "tests" / "test_collision_evidence_set.py",
    "capture_validation_evidence_fixtures",
)
SCHEMA25 = load_module(
    ROOT / "tools" / "summarize_collision_capture_schema25.py",
    "capture_validation_schema25",
)


class CollisionCaptureValidationTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temporary.name)
        self.runtime = self.root / "runtime"
        self.capture = self.root / "capture"
        self.runtime.mkdir(mode=0o700)
        self.capture.mkdir(mode=0o700)
        self.record = EVIDENCE_FIXTURES.experiment_record(pine04=True)
        self.record["model_path"] = VALIDATOR.CAPSULE_PINE04_FIXTURE
        log_payload = (
            b"[GrassOracle] "
            + json.dumps(self.record, separators=(",", ":")).encode("ascii")
            + b"\n"
            + b"Private motion SetRotation constant 0x0193B300: " + b"A" * 32 + b"\n"
            + b"Private motion SetRotation constant 0x0193AF40: " + b"B" * 32 + b"\n"
            + b"Private motion SetRotation constant 0x0193B310: " + b"C" * 32 + b"\n"
        )
        for name, components in PUBLISHER.SOURCE_SPECS:
            directory = self.runtime.joinpath(*components)
            directory.mkdir(mode=0o700, parents=True, exist_ok=True)
            source = directory / name
            source.write_bytes(log_payload if name == "GrassOracle.log" else b"ini\n")
            source.chmod(0o600)
        self.capture_fd = os.open(self.capture, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
        self.runtime_fd = os.open(self.runtime, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
        capture_info = os.fstat(self.capture_fd)
        runtime_info = os.fstat(self.runtime_fd)
        self.publisher_args = (
            self.capture_fd,
            capture_info.st_dev,
            capture_info.st_ino,
            self.runtime_fd,
            runtime_info.st_dev,
            runtime_info.st_ino,
        )

    def tearDown(self) -> None:
        os.close(self.capture_fd)
        os.close(self.runtime_fd)
        self.temporary.cleanup()

    def _publish(self, plugin_hash: str | None = None) -> tuple[int, int, int]:
        if plugin_hash is None:
            PUBLISHER.publish_manifest(*self.publisher_args)
        else:
            PUBLISHER.publish_manifest(
                *self.publisher_args,
                plugin_hash,
                plugin_hash,
                PUBLISHER.EXPECTED_ADDRESS_LIBRARY_SHA256,
            )
        info = os.fstat(self.capture_fd)
        return info.st_dev, info.st_ino, info.st_size

    def _rewrite_runtime_log(self, record: dict[str, object]) -> None:
        log = self.runtime.joinpath(*PUBLISHER.SOURCE_SPECS[0][1], "GrassOracle.log")
        log.write_bytes(
            b"[GrassOracle] "
            + json.dumps(record, separators=(",", ":")).encode("ascii")
            + b"\n"
            + b"Private motion SetRotation constant 0x0193B300: " + b"A" * 32 + b"\n"
            + b"Private motion SetRotation constant 0x0193AF40: " + b"B" * 32 + b"\n"
            + b"Private motion SetRotation constant 0x0193B310: " + b"C" * 32 + b"\n"
        )
        log.chmod(0o600)

    def _clear_published_capture(self) -> None:
        for name, _ in PUBLISHER.SOURCE_SPECS:
            path = self.capture / name
            if path.exists() or path.is_symlink():
                path.unlink()
        manifest = self.capture / "SHA256SUMS"
        if manifest.exists() or manifest.is_symlink():
            manifest.unlink()

    def _schema25_record(self, branch: str) -> dict[str, object]:
        if branch == "control":
            record = EVIDENCE_FIXTURES.experiment_record(pine04=False)
            record.update({
                "schema": 25,
                "model_path": SCHEMA25.FIXTURE,
                "production_integration": False,
                "native_rigid_motion_set_rotation_branch_triad_present": True,
                "native_rigid_motion_set_rotation_branch_triad_role": SCHEMA25.CONTROL_ROLE,
                "native_rigid_motion_set_rotation_branch_triad_branch": "",
                "native_rigid_motion_set_rotation_branch_triad_observation_kind": "",
                "native_rigid_motion_set_rotation_branch_triad_matrix_bits": [0] * 9,
                "native_rigid_motion_set_rotation_experiment_present": False,
                "native_rigid_motion_set_rotation_trace_discriminator_present": False,
                "native_rigid_motion_set_rotation_m00_discriminator_present": False,
                "native_rigid_motion_set_rotation_experiment_observation_kind": "",
                "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": "",
                "native_rigid_motion_set_rotation_m00_discriminator_observation_kind": "",
            })
            return record
        record = EVIDENCE_FIXTURES.experiment_record(pine04=True)
        record["native_capsule_ray_extra_info_bits"][6] = 2
        matrix = [int(word, 16) for word in SCHEMA25.MATRICES[branch]]
        record.update({
            "schema": 25,
            "model_path": SCHEMA25.FIXTURE,
            "production_integration": False,
            "collision_owner_world_rotation_bits": matrix,
            "native_rigid_motion_set_rotation_branch_triad_present": True,
            "native_rigid_motion_set_rotation_branch_triad_role": f"20260826-schema25-{branch}-run-01",
            "native_rigid_motion_set_rotation_branch_triad_branch": branch,
            "native_rigid_motion_set_rotation_branch_triad_observation_kind": SCHEMA25.MARKERS[branch],
            "native_rigid_motion_set_rotation_branch_triad_matrix_bits": matrix,
            "native_rigid_motion_set_rotation_trace_discriminator_present": False,
            "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": "",
            "native_rigid_motion_set_rotation_m00_discriminator_present": False,
            "native_rigid_motion_set_rotation_m00_discriminator_observation_kind": "",
        })
        return record

    def test_published_synthetic_capture_reaches_held_validation(self) -> None:
        device, inode, _ = self._publish()
        result = VALIDATOR.validate_capture(
            self.capture_fd,
            device,
            inode,
            VALIDATOR.CAPSULE_PINE04_FIXTURE,
            False,
            True,
        )
        self.assertEqual(result["status"], "ready")
        self.assertTrue(result["experiment"])

    def test_missing_or_bad_log_cannot_reach_success(self) -> None:
        info = os.fstat(self.capture_fd)
        with self.assertRaises(VALIDATOR.CaptureValidationError):
            VALIDATOR.validate_capture(
                self.capture_fd,
                info.st_dev,
                info.st_ino,
                VALIDATOR.CAPSULE_PINE04_FIXTURE,
                False,
                True,
            )
        log = self.runtime.joinpath(*PUBLISHER.SOURCE_SPECS[0][1], "GrassOracle.log")
        log.write_bytes(b"[GrassOracle] {bad\n")
        log.chmod(0o600)
        PUBLISHER.publish_manifest(*self.publisher_args)
        with self.assertRaises(VALIDATOR.CaptureValidationError):
            VALIDATOR.validate_capture(
                self.capture_fd,
                info.st_dev,
                info.st_ino,
                VALIDATOR.CAPSULE_PINE04_FIXTURE,
                False,
                True,
            )

    def test_populated_abi_observer_record_cannot_reach_experiment_success(self) -> None:
        record = dict(self.record)
        record["native_rigid_motion_set_rotation_abi_observer_present"] = True
        self._rewrite_runtime_log(record)
        device, inode, _ = self._publish()
        with self.assertRaises(VALIDATOR.CaptureValidationError) as refusal:
            VALIDATOR.validate_capture(
                self.capture_fd,
                device,
                inode,
                VALIDATOR.CAPSULE_PINE04_FIXTURE,
                False,
                True,
            )
        self.assertIn("native-log", str(refusal.exception))

    def test_every_normalized_abi_observer_field_is_explicitly_refused(self) -> None:
        for name in VALIDATOR.ABI_OBSERVER_FIELDS:
            normalized = {field: 0 for field in VALIDATOR.ABI_OBSERVER_FIELDS}
            if name.endswith(("_rvas", "_mxcsr", "_gpr_roles", "_xmm_bits")):
                normalized[name] = [1]
            elif name.endswith("_observation_kind"):
                normalized[name] = "observer"
            else:
                normalized[name] = True
            with self.subTest(name=name):
                with self.assertRaises(VALIDATOR.CaptureValidationError):
                    VALIDATOR._require_abi_observer_absent(normalized)

    def test_replaced_held_log_entry_fails_closed_and_preserves_sentinel(self) -> None:
        device, inode, _ = self._publish()
        sentinel = self.root / "outside-sentinel"
        sentinel.write_bytes(b"must-remain")
        real_read = VALIDATOR.os.read
        swapped = False

        def replace_after_read(fd: int, size: int) -> bytes:
            nonlocal swapped
            data = real_read(fd, size)
            target = os.readlink(f"/proc/self/fd/{fd}")
            if data and not swapped and target.endswith("/GrassOracle.log"):
                swapped = True
                log = self.capture / "GrassOracle.log"
                log.unlink()
                log.symlink_to(sentinel)
            return data

        with mock.patch.object(VALIDATOR.os, "read", side_effect=replace_after_read):
            with self.assertRaises(VALIDATOR.CaptureValidationError):
                VALIDATOR.validate_capture(
                    self.capture_fd,
                    device,
                    inode,
                    VALIDATOR.CAPSULE_PINE04_FIXTURE,
                    False,
                    True,
                )
        self.assertEqual(sentinel.read_bytes(), b"must-remain")

    def test_schema25_native_branches_and_control_reach_held_validation(self) -> None:
        for index, branch in enumerate((*SCHEMA25.BRANCHES, "control")):
            with self.subTest(branch=branch):
                if index:
                    self._clear_published_capture()
                self._rewrite_runtime_log(self._schema25_record(branch))
                device, inode, _ = self._publish(
                    PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
                )
                role = (
                    SCHEMA25.CONTROL_ROLE
                    if branch == "control"
                    else f"20260826-schema25-{branch}-run-01"
                )
                result = VALIDATOR.validate_capture(
                    self.capture_fd,
                    device,
                    inode,
                    SCHEMA25.FIXTURE,
                    False,
                    branch != "control",
                    False,
                    False,
                    branch,
                    role,
                )
                self.assertEqual(result["schema"], 25)
                self.assertEqual(result["controlled_role"], role)
                self.assertEqual(result["experiment"], branch != "control")

    def test_schema25_dispatch_refuses_cross_mode_fixture_schema_and_role(self) -> None:
        self._rewrite_runtime_log(self._schema25_record("m00"))
        device, inode, _ = self._publish(
            PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
        )
        calls = (
            (True, True, "m00", "20260826-schema25-m00-run-01", SCHEMA25.FIXTURE),
            (False, False, "m00", "20260826-schema25-m00-run-01", VALIDATOR.CAPSULE_PINE04_FIXTURE),
            (False, True, "m00", "20260826-schema25-m00-run-02", SCHEMA25.FIXTURE),
        )
        for trace, experiment, branch, role, model in calls:
            with self.subTest(trace=trace, experiment=experiment, model=model, role=role):
                with self.assertRaises(VALIDATOR.CaptureValidationError):
                    VALIDATOR.validate_capture(
                        self.capture_fd,
                        device,
                        inode,
                        model,
                        False,
                        experiment,
                        trace,
                        False,
                        branch,
                        role,
                    )
        self._clear_published_capture()
        malformed = dict(self._schema25_record("m00"))
        malformed["schema"] = 24
        self._rewrite_runtime_log(malformed)
        device, inode, _ = self._publish(
            PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
        )
        with self.assertRaises(VALIDATOR.CaptureValidationError):
            VALIDATOR.validate_capture(
                self.capture_fd, device, inode, SCHEMA25.FIXTURE, False, True,
                False, False, "m00", "20260826-schema25-m00-run-01",
            )

    def test_schema25_held_validation_rejects_compact_partial_and_mixed_envelopes(self) -> None:
        for branch in (*SCHEMA25.BRANCHES, "control"):
            role = (
                SCHEMA25.CONTROL_ROLE
                if branch == "control"
                else f"20260826-schema25-{branch}-run-01"
            )
            with self.subTest(branch=branch, representation="compact"):
                self._clear_published_capture()
                native = self._schema25_record(branch)
                compact = dict(native)
                for name in (
                    "native_rigid_motion_set_rotation_branch_triad_present",
                    "native_rigid_motion_set_rotation_branch_triad_role",
                    "native_rigid_motion_set_rotation_branch_triad_branch",
                    "native_rigid_motion_set_rotation_branch_triad_observation_kind",
                    "native_rigid_motion_set_rotation_branch_triad_matrix_bits",
                ):
                    compact.pop(name, None)
                compact.update({
                    "branch": branch,
                    "role": role,
                    "marker": "" if branch == "control" else SCHEMA25.MARKERS[branch],
                    "matrix_words": [] if branch == "control" else SCHEMA25.MATRICES[branch],
                    "quaternion_lanes": [] if branch == "control" else ["0x3F800000"] * 4,
                    "motion_lanes": [] if branch == "control" else ["0x3F800000"] * 12,
                })
                self._rewrite_runtime_log(compact)
                device, inode, _ = self._publish(
                    PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
                )
                with self.assertRaisesRegex(
                    VALIDATOR.CaptureValidationError,
                    "schema25-native-log-refused|schema25-native-envelope-required",
                ):
                    VALIDATOR.validate_capture(
                        self.capture_fd, device, inode, SCHEMA25.FIXTURE,
                        False, branch != "control", False, False, branch, role,
                    )

            with self.subTest(branch=branch, representation="partial"):
                self._clear_published_capture()
                partial = dict(self._schema25_record(branch))
                partial.pop(
                    "native_rigid_motion_set_rotation_branch_triad_role", None
                )
                self._rewrite_runtime_log(partial)
                device, inode, _ = self._publish(
                    PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
                )
                with self.assertRaises(VALIDATOR.CaptureValidationError):
                    VALIDATOR.validate_capture(
                        self.capture_fd, device, inode, SCHEMA25.FIXTURE,
                        False, branch != "control", False, False, branch, role,
                    )

            with self.subTest(branch=branch, representation="mixed"):
                self._clear_published_capture()
                mixed = dict(self._schema25_record(branch))
                mixed.update({
                    "branch": branch,
                    "role": role,
                    "marker": "" if branch == "control" else SCHEMA25.MARKERS[branch],
                    "matrix_words": [] if branch == "control" else SCHEMA25.MATRICES[branch],
                    "quaternion_lanes": [] if branch == "control" else ["0x3F800000"] * 4,
                    "motion_lanes": [] if branch == "control" else ["0x3F800000"] * 12,
                })
                self._rewrite_runtime_log(mixed)
                device, inode, _ = self._publish(
                    PUBLISHER.EXPECTED_SCHEMA25_PLUGIN_SHA256
                )
                with self.assertRaises(VALIDATOR.CaptureValidationError):
                    VALIDATOR.validate_capture(
                        self.capture_fd, device, inode, SCHEMA25.FIXTURE,
                        False, branch != "control", False, False, branch, role,
                    )


if __name__ == "__main__":
    unittest.main()
