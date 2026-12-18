from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
import os
import pathlib
import sys
import subprocess
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
VALIDATOR_PATH = ROOT / "tools" / "validate_collision_evidence_set.py"


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


VALIDATOR = load_module(VALIDATOR_PATH, "collision_evidence_set_validator")
SUMMARIZER_TESTS = load_module(
    ROOT / "tests" / "test_summarize_collision_capture.py", "summarize_collision_capture_tests"
)
SUMMARIZER = SUMMARIZER_TESTS.summarizer


def experiment_record(*, pine04: bool) -> dict[str, object]:
    record = SUMMARIZER_TESTS.ready_capsule_capture_record()
    record["model_path"] = (
        SUMMARIZER.CAPSULE_PINE04_FIXTURE_PATH
        if pine04 else SUMMARIZER.CAPSULE_PINE05_FIXTURE_PATH
    )
    if not pine04:
        return record
    record["native_capsule_ray_extra_info_bits"][6] = 0
    record["native_rigid_motion_rotation_reset_present"] = True
    record["native_rigid_motion_identity_reset_rotation_bits"] = list(
        record["native_rigid_motion_rotation_bits"]
    )
    record["native_rigid_motion_identity_reset_quaternion0_bits"] = list(
        record["native_rigid_motion_quaternion0_bits"]
    )
    record["native_rigid_motion_identity_reset_quaternion1_bits"] = list(
        record["native_rigid_motion_quaternion1_bits"]
    )
    record["native_rigid_motion_restored_rotation_bits"] = list(
        record["native_rigid_motion_rotation_bits"]
    )
    record["native_rigid_motion_restored_quaternion0_bits"] = list(
        record["native_rigid_motion_quaternion0_bits"]
    )
    record["native_rigid_motion_restored_quaternion1_bits"] = list(
        record["native_rigid_motion_quaternion1_bits"]
    )
    record.update({
        "native_rigid_motion_set_rotation_target_present": True,
        "native_rigid_motion_set_rotation_slot_rva": 0x4000,
        "native_rigid_motion_set_rotation_resolved_rva": 0xBE65D0,
        "native_rigid_motion_set_rotation_direct_jump_count": 1,
        "native_rigid_motion_set_rotation_direct_jump_rvas": [0x4000, 0, 0, 0, 0, 0, 0, 0],
        "native_rigid_motion_set_rotation_quaternion_helper_present": True,
        "native_rigid_motion_set_rotation_quaternion_helper_rva": 0xA89B70,
        "native_rigid_motion_set_rotation_quaternion_helper_call_rva": 0xBE65FE,
        "native_rigid_motion_set_rotation_quaternion_helper_closure_count": 1,
        "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas": [0xA89B70, 0, 0, 0, 0, 0, 0, 0],
    })
    for role, target, begin, end, size, character in (
        ("motion-set-rotation-adapter", 0x4000, 0x4000, 0x4005, 5, "f"),
        ("motion-set-rotation", 0xBE65D0, 0xBE65D0, 0xBE665B, 0x8B, "e"),
        ("motion-set-rotation-quaternion-helper", 0xA89B70, 0xA89B70, 0xA89C07, 151, "a"),
    ):
        record["native_root_shape_code_ranges"].append({
            "role": role, "target_rva": target, "begin_rva": begin,
            "end_rva": end, "size": size,
            "digest": SUMMARIZER_TESTS.digest(character), "raw_dump_written": False,
        })
    record.update({
        "native_rigid_motion_set_rotation_experiment_present": True,
        "native_rigid_motion_set_rotation_experiment_observation_kind": "verified-set-rotation-output",
        "native_rigid_motion_set_rotation_experiment_sample_count": SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_range_nonalias_present": True,
        "native_rigid_motion_set_rotation_range_nonalias_observation_kind": SUMMARIZER.SET_ROTATION_RANGE_NONALIAS_OBSERVATION_KIND,
        "native_rigid_motion_set_rotation_range_nonalias_sample_count": SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes": SUMMARIZER.SET_ROTATION_SOURCE_RANGE_BYTES,
        "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes": SUMMARIZER.SET_ROTATION_DESTINATION_RANGE_BYTES,
        "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count": SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count": SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_refusal_count": 0,
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": list(SUMMARIZER.SET_ROTATION_EXPERIMENT_INPUT_QUATERNION_BITS),
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits": [
            value for _ in range(SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT)
            for value in (0x3F800000, 0, 0, 0, 0, 0x3F800000, 0, 0, 0, 0, 0x3F800000, 0)
        ],
        "native_rigid_motion_set_rotation_experiment_output_translation_bits": [0, 0, 0] * SUMMARIZER.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_experiment_original_matrix_bits": [0x3F800000, 0, 0, 0, 0, 0x3F800000, 0, 0, 0, 0, 0x3F800000, 0],
        "native_rigid_motion_set_rotation_experiment_restored_matrix_bits": [0x3F800000, 0, 0, 0, 0, 0x3F800000, 0, 0, 0, 0, 0x3F800000, 0],
        "native_rigid_motion_set_rotation_constant_operands_present": True,
        "native_rigid_motion_set_rotation_constant_operands_observation_kind": "verified-set-rotation-constant-operands",
        "native_rigid_motion_set_rotation_constant_operands_section_kind": "rdata-readonly-image",
        "native_rigid_motion_set_rotation_constant_operand_rvas": list(SUMMARIZER.SET_ROTATION_CONSTANT_OPERAND_RVAS),
        "native_rigid_motion_set_rotation_constant_operand_bits": [
            0x3F800000 + operand * 0x10 + word
            for operand in range(SUMMARIZER.SET_ROTATION_CONSTANT_OPERAND_COUNT)
            for word in range(SUMMARIZER.SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT)
        ],
        "native_rigid_motion_set_rotation_mxcsr_present": True,
        "native_rigid_motion_set_rotation_mxcsr_observation_kind": "verified-set-rotation-mxcsr-owner-thread",
    })
    bits = record["native_rigid_motion_set_rotation_constant_operand_bits"]
    record["native_rigid_motion_set_rotation_constant_operand_digests"] = [
        hashlib.sha256(b"".join(SUMMARIZER.struct.pack("<I", value) for value in bits[index * 4 : index * 4 + 4])).hexdigest()
        for index in range(3)
    ]
    for name, length in (
        ("native_rigid_motion_set_rotation_mxcsr_boundary_pre", 3),
        ("native_rigid_motion_set_rotation_mxcsr_boundary_post", 3),
        ("native_rigid_motion_set_rotation_mxcsr_identity_reset_pre", 13),
        ("native_rigid_motion_set_rotation_mxcsr_identity_reset_post", 13),
        ("native_rigid_motion_set_rotation_mxcsr_sample_pre", 13),
        ("native_rigid_motion_set_rotation_mxcsr_sample_post", 13),
    ):
        record[name] = [0x1F80] * length
    return record


class CollisionEvidenceSetTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temp.name)
        self.pine04 = [self.root / f"pine04-{index}" for index in range(1, 4)]
        self.pine05 = self.root / "pine05-control"
        for directory in [*self.pine04, self.pine05]:
            directory.mkdir(mode=0o700)
        self._write_set()

    def tearDown(self) -> None:
        self.temp.cleanup()

    def _write_set(self) -> None:
        setup = load_module(ROOT / "tools" / "write_collision_prelaunch_setup.py", "setup_writer_fixture")
        outcome = load_module(ROOT / "tools" / "write_collision_native_outcome.py", "outcome_writer_fixture")
        for directory in [*self.pine04, self.pine05]:
            for child in directory.iterdir():
                if child.is_file() or child.is_symlink():
                    child.unlink()
        for directory, record in zip(self.pine04, [experiment_record(pine04=True)] * 3):
            self._write_capture(directory, record, setup, outcome)
        self._write_capture(self.pine05, experiment_record(pine04=False), setup, outcome)

    def _write_capture(self, directory: pathlib.Path, record: dict[str, object], setup, outcome) -> None:
        log = b"[GrassOracle] " + json.dumps(record, separators=(",", ":")).encode() + b"\n"
        (directory / "GrassOracle.log").write_bytes(log)
        (directory / "Skyrim.ini").write_bytes(b"ini\n")
        (directory / "SkyrimPrefs.ini").write_bytes(b"prefs\n")
        fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(fd)
            setup.write_record(fd, info.st_dev, info.st_ino, "staging-preconditions", "success", 0, "setup-complete")
            outcome.write_record(fd, info.st_dev, info.st_ino, "terminal", "success", 0, 0, 0, "complete")
        finally:
            os.close(fd)
        entries = []
        for name in VALIDATOR.ARTIFACT_NAMES:
            entries.append(f"{hashlib.sha256((directory / name).read_bytes()).hexdigest()}  {name}")
        entries.extend([
            VALIDATOR.EXPECTED_PLUGIN_SHA256 + "  GrassOracle.dll.source",
            VALIDATOR.EXPECTED_PLUGIN_SHA256 + "  GrassOracle.dll.overlay",
            VALIDATOR.EXPECTED_ADDRESS_LIBRARY_SHA256 + "  versionlib-1-6-1170-0.bin.source-overlay",
        ])
        (directory / "SHA256SUMS").write_text("\n".join(entries) + "\n", encoding="ascii")

    @staticmethod
    def _write_log(directory: pathlib.Path, record: dict[str, object]) -> None:
        (directory / "GrassOracle.log").write_bytes(
            b"[GrassOracle] " + json.dumps(record, separators=(",", ":")).encode() + b"\n"
        )

    def test_four_role_happy_path_is_deterministic_and_private_free(self) -> None:
        first = VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        second = VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self.assertEqual(first, second)
        self.assertEqual(first["pine04_runs"], 3)
        self.assertEqual(first["capture_schema"], 22)
        self.assertTrue(first["agreement"])
        self.assertTrue(first["absence_verified"])
        self.assertNotIn(str(self.root), json.dumps(first))
        subprocess_result = subprocess.run(
            [
                "python3", str(VALIDATOR_PATH),
                *sum((["--pine04", str(path)] for path in self.pine04), []),
                "--pine05", str(self.pine05),
            ], capture_output=True, text=True, check=False,
        )
        self.assertEqual(subprocess_result.returncode, 0, subprocess_result.stderr)
        self.assertEqual(json.loads(subprocess_result.stdout), first)
        self.assertNotIn(str(self.root), subprocess_result.stdout)
        self.assertEqual(
            first["source_identity_sha256"],
            hashlib.sha256(
                json.dumps(
                    {
                        "plugin_source": VALIDATOR.EXPECTED_PLUGIN_SHA256,
                        "plugin_overlay": VALIDATOR.EXPECTED_PLUGIN_SHA256,
                        "address_library": VALIDATOR.EXPECTED_ADDRESS_LIBRARY_SHA256,
                    }, sort_keys=True, separators=(",", ":")
                ).encode("ascii")
            ).hexdigest(),
        )

    @unittest.skipUnless(
        all(
            (ROOT / "captures" / "private" / name).is_dir()
            for name in (
                "20260826-collision-pine04-schema22-phaseb-01",
                "20260826-collision-pine04-schema22-phaseb-02",
                "20260826-collision-pine04-schema22-phaseb-03",
                "20260826-collision-pine05-schema22-control-01",
            )
        ),
        "retained schema-22 roots are not available",
    )
    def test_retained_schema22_digest_and_version_remain_frozen(self) -> None:
        result = VALIDATOR.validate_set(
            [
                str(ROOT / "captures" / "private" / f"20260826-collision-pine04-schema22-phaseb-0{index}")
                for index in range(1, 4)
            ],
            str(ROOT / "captures" / "private" / "20260826-collision-pine05-schema22-control-01"),
        )
        self.assertEqual(result["capture_schema"], 22)
        self.assertEqual(
            result["normalized_summary_sha256"],
            "4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154",
        )
    def test_wrong_count_duplicate_identity_and_symlink_root_fail_closed(self) -> None:
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04[:2]], str(self.pine05))
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(self.pine04[0])] * 3, str(self.pine05))
        link = self.root / "pine04-link"
        link.symlink_to(self.pine04[0], target_is_directory=True)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(link), str(self.pine04[1]), str(self.pine04[2])], str(self.pine05))

    def test_outcome_manifest_and_role_contracts_fail_closed(self) -> None:
        outcome = self.pine04[0] / "NativeRunOutcome.json"
        outcome.write_text('{"schema":1}\n', encoding="ascii")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        manifest = self.pine04[1] / "SHA256SUMS"
        manifest.write_text(manifest.read_text().replace("GrassOracle.log", "../private"), encoding="ascii")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        control_log = self.pine05 / "GrassOracle.log"
        control = experiment_record(pine04=False)
        control["native_rigid_motion_set_rotation_experiment_present"] = True
        control_log.write_bytes(b"[GrassOracle] " + json.dumps(control, separators=(",", ":")).encode() + b"\n")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        control = experiment_record(pine04=False)
        control["native_rigid_motion_set_rotation_abi_observer_present"] = True
        self._write_log(self.pine05, control)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        control = experiment_record(pine04=False)
        control["status"] = "invalid-input"
        control["diagnostic_digest"] = control.pop("semantic_digest")
        self._write_log(self.pine05, control)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_abi_evidence_and_identity_only_file_are_rejected(self) -> None:
        record = experiment_record(pine04=True)
        record["native_rigid_motion_set_rotation_abi_observer_present"] = True
        (self.pine04[0] / "GrassOracle.log").write_bytes(
            b"[GrassOracle] " + json.dumps(record, separators=(",", ":")).encode() + b"\n"
        )
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[1] / "GrassOracle.dll.source").write_text("outside", encoding="ascii")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_wrong_role_pine05_and_pine04_disagreement_fail_closed(self) -> None:
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set(
                [str(self.pine05), str(self.pine04[1]), str(self.pine04[2])],
                str(self.pine04[0]),
            )
        record = experiment_record(pine04=True)
        record["native_rigid_motion_set_rotation_experiment_output_matrix_bits"][0] ^= 1
        self._write_log(self.pine04[2], record)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_manifest_duplicate_unknown_hash_and_identity_mismatch_fail_closed(self) -> None:
        manifest = self.pine04[0] / "SHA256SUMS"
        original = manifest.read_text(encoding="ascii")
        manifest.write_text(original.replace("Skyrim.ini", "GrassOracle.log", 1), encoding="ascii")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        manifest = self.pine04[0] / "SHA256SUMS"
        manifest.write_text(original.replace("Skyrim.ini", "Unexpected.bin"), encoding="ascii")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        manifest = self.pine04[0] / "SHA256SUMS"
        manifest.write_text(
            manifest.read_text(encoding="ascii").replace(
                VALIDATOR.EXPECTED_ADDRESS_LIBRARY_SHA256,
                "c" * 64,
            ),
            encoding="ascii",
        )
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[0] / "Skyrim.ini").write_bytes(b"mutated\n")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_symlink_truncation_oversize_and_non_owner_artifacts_fail_closed(self) -> None:
        sentinel = self.root / "outside-sentinel"
        sentinel.write_bytes(b"do-not-touch")
        log = self.pine04[0] / "GrassOracle.log"
        log.unlink()
        log.symlink_to(sentinel)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self.assertEqual(sentinel.read_bytes(), b"do-not-touch")
        self._write_set()
        (self.pine04[0] / "GrassOracle.log").write_bytes(b"[GrassOracle] {\n")
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[0] / "GrassOracle.log").write_bytes(
            b"x" * (SUMMARIZER.MAX_LOG_BYTES + 1)
        )
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[0] / "Skyrim.ini").chmod(0o666)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_noncanonical_setup_and_non_success_cleanup_outcome_fail_closed(self) -> None:
        (self.pine04[0] / "PrelaunchSetup.json").write_bytes(b'{"schema":1}\n')
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[0] / "NativeRunOutcome.json").write_text(
            json.dumps({
                "schema": 1,
                "event": "collision-loader-native-outcome",
                "stage": "retention",
                "status": "failed",
                "body_status": 1,
                "cleanup_status": 0,
                "retention_status": 1,
                "reason": "retention-failed",
            }, separators=(",", ":")) + "\n",
            encoding="ascii",
        )
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self._write_set()
        (self.pine04[0] / "NativeRunOutcome.json").write_text(
            json.dumps({
                "schema": 1,
                "event": "collision-loader-native-outcome",
                "stage": "cleanup",
                "status": "failed",
                "body_status": 1,
                "cleanup_status": 1,
                "retention_status": 0,
                "reason": "cleanup-failed",
            }, separators=(",", ":")) + "\n",
            encoding="ascii",
        )
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))

    def test_identity_only_symlink_is_refused_without_touching_sentinel(self) -> None:
        sentinel = self.root / "identity-sentinel"
        sentinel.write_bytes(b"private-sentinel")
        (self.pine04[1] / "GrassOracle.dll.source").symlink_to(sentinel)
        with self.assertRaises(VALIDATOR.EvidenceError):
            VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))
        self.assertEqual(sentinel.read_bytes(), b"private-sentinel")

    def test_held_log_bytes_are_not_reopened_for_reported_digest(self) -> None:
        original = (self.pine04[0] / "GrassOracle.log").read_bytes()
        real_read_artifact = VALIDATOR._read_artifact
        calls = 0

        def replace_after_read(root, name, maximum, role, **kwargs):
            nonlocal calls
            artifact = real_read_artifact(root, name, maximum, role, **kwargs)
            if name == "GrassOracle.log":
                calls += 1
                # Replace after the manifest-bound held log is returned. The
                # parser and reported digest must continue using that object.
                if calls == 1:
                    replacement = self.pine04[0] / "GrassOracle.log.replacement"
                    replacement.write_bytes(b"private replacement")
                    os.replace(replacement, self.pine04[0] / "GrassOracle.log")
            return artifact

        with mock.patch.object(VALIDATOR, "_read_artifact", side_effect=replace_after_read):
            result = VALIDATOR.validate_set(
                [str(path) for path in self.pine04], str(self.pine05)
            )
        self.assertEqual(calls, 4)
        self.assertEqual(result["roles"][0]["log_sha256"], hashlib.sha256(original).hexdigest())
        self.assertEqual((self.pine04[0] / "GrassOracle.log").read_bytes(), b"private replacement")

    def test_same_inode_truncation_during_held_readback_fails_closed(self) -> None:
        real_read_fd = VALIDATOR._read_fd

        def truncate_after_read(fd, size, label):
            payload = real_read_fd(fd, size, label)
            if not label.startswith("authenticated"):
                mutator = os.open(f"/proc/self/fd/{fd}", os.O_WRONLY)
                try:
                    os.ftruncate(mutator, 0)
                finally:
                    os.close(mutator)
            return payload

        with mock.patch.object(VALIDATOR, "_read_fd", side_effect=truncate_after_read):
            with self.assertRaises(VALIDATOR.EvidenceError):
                VALIDATOR.validate_set([str(path) for path in self.pine04], str(self.pine05))


if __name__ == "__main__":
    unittest.main()
