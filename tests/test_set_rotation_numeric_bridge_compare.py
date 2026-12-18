from __future__ import annotations

import hashlib
import importlib.util
import os
import pathlib
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOL_PATH = ROOT / "tools" / "compare_set_rotation_bridge.py"
_PROBE: pathlib.Path | None = None
if "--probe" in sys.argv:
    _probe_arg_index = sys.argv.index("--probe")
    _PROBE = pathlib.Path(sys.argv[_probe_arg_index + 1])
    del sys.argv[_probe_arg_index:_probe_arg_index + 2]


def _load_tool():
    spec = importlib.util.spec_from_file_location("compare_set_rotation_bridge_test_tool", TOOL_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("compare tool cannot be loaded")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


COMPARE = _load_tool()


def _record(output_word: int = 0x3F800000) -> dict[str, object]:
    return {
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": [0, 0, 0, 0] * 13,
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits": [
            output_word, 0, 0, 0, 0, output_word, 0, 0, 0, 0, output_word, 0
        ] * 13,
    }


def _probe_output(status: str = "matched", *, count: int = 39) -> bytes:
    lines = [f"{index} {status}" for index in range(count)]
    if status == "matched":
        summary = "summary matched_lanes=468 refused_records=0 mismatched_records=0"
    elif status == "output-mismatch":
        summary = "summary matched_lanes=456 refused_records=0 mismatched_records=1"
    else:
        summary = "summary matched_lanes=0 refused_records=39 mismatched_records=0"
    return ("\n".join(lines + [summary]) + "\n").encode("ascii")


class SetRotationBridgeCompareTests(unittest.TestCase):
    def test_protocol_is_exactly_three_equal_runs_and_39_records(self) -> None:
        payload = COMPARE._records_to_protocol([_record(), _record(), _record()])
        self.assertEqual(payload.count(b"\n"), 39)
        self.assertEqual(len(payload), 5723)
        self.assertEqual(payload.splitlines()[0].split()[0], b"0")
        self.assertEqual(payload.splitlines()[-1].split()[0], b"38")

    def test_protocol_rejects_wrong_count_shape_and_run_drift(self) -> None:
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "corpus-run-count-refused"):
            COMPARE._records_to_protocol([_record(), _record()])
        bad = _record()
        bad["native_rigid_motion_set_rotation_experiment_output_matrix_bits"] = [0] * 155
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "corpus-record-shape-refused"):
            COMPARE._records_to_protocol([bad, _record(), _record()])
        drift = _record()
        drift["native_rigid_motion_set_rotation_experiment_input_quaternion_bits"] = [1, 0, 0, 0] * 13
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "corpus-runs-disagree"):
            COMPARE._records_to_protocol([_record(), drift, _record()])

    def test_probe_output_parser_is_closed_and_reconciles_counts(self) -> None:
        self.assertEqual(COMPARE.parse_probe_output(_probe_output()), {
            "matched_lanes": 468, "refused_records": 0,
            "mismatched_records": 0, "matched_records": 39,
            "refusal_categories": {},
        })
        malformed = _probe_output() + b"extra\n"
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-output-record-count-refused"):
            COMPARE.parse_probe_output(malformed)
        duplicate = _probe_output().replace(b"0 matched", b"0 matched\n0 matched", 1)
        with self.assertRaises(COMPARE.CompareRefusal):
            COMPARE.parse_probe_output(duplicate)
        inconsistent = _probe_output().replace(
            b"matched_lanes=468", b"matched_lanes=467"
        )
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-output-summary-inconsistent"):
            COMPARE.parse_probe_output(inconsistent)
        with self.assertRaises(COMPARE.CompareRefusal):
            COMPARE.parse_probe_output(b"0 matched\n")
        with self.assertRaises(COMPARE.CompareRefusal):
            COMPARE.parse_probe_output(b"x" * (COMPARE.MAX_OUTPUT_BYTES + 1))

    def test_forged_admission_result_or_context_never_authorizes(self) -> None:
        result = {
            "status": "semantic-admission-corpus-bounded",
            "evaluator_admissible": True,
            "scope": "schema22-exact-13-corpus-only",
            "capture_schema": 22,
            "pine04_runs": 3,
            "normalized_summary_sha256": COMPARE.SET_DIGEST,
            "source_identity_sha256": COMPARE.SOURCE_IDENTITY,
            "range_evidence": COMPARE.RANGE_EVIDENCE,
            "model_lane_matches": 468,
            "model_lane_total": 468,
            "proof_digest": COMPARE.ADMISSION_PROOF_SHA256,
            "refusal_reason": "none",
        }
        self.assertEqual(COMPARE._validate_admission(result, {"records": [_record()] * 3}), [_record()] * 3)
        forged = dict(result)
        forged["proof_digest"] = "0" * 64
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "admission-proof-refused"):
            COMPARE._validate_admission(forged, {"records": [_record()] * 3})
        with self.assertRaisesRegex(COMPARE.CompareRefusal, "admission-context-refused"):
            COMPARE._validate_admission(result, {"records": [_record()]})

    @unittest.skipUnless(_PROBE is not None, "built compare probe is unavailable")
    def test_built_probe_matches_public_synthetic_protocol(self) -> None:
        payload = COMPARE._records_to_protocol([_record(), _record(), _record()])
        completed = subprocess.run(
            [str(_PROBE)], input=payload, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, check=False,
        )
        self.assertEqual(completed.returncode, 0)
        self.assertEqual(COMPARE.parse_probe_output(completed.stdout)["matched_lanes"], 468)
        changed = bytearray(payload)
        changed[changed.index(b"3f800000")] = ord("2")
        mismatch = subprocess.run(
            [str(_PROBE)], input=bytes(changed), stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, check=False,
        )
        self.assertEqual(mismatch.returncode, 0)
        self.assertEqual(COMPARE.parse_probe_output(mismatch.stdout)["mismatched_records"], 1)

    @unittest.skipUnless(_PROBE is not None, "built compare probe is unavailable")
    def test_built_probe_refuses_and_bounds_malformed_protocol(self) -> None:
        refused_record = {
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": [1, 0, 0, 0] * 13,
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits": [0] * 156,
        }
        refused_payload = COMPARE._records_to_protocol(
            [refused_record, refused_record, refused_record]
        )
        refused = subprocess.run(
            [str(_PROBE)], input=refused_payload, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, check=False,
        )
        self.assertEqual(refused.returncode, 0)
        parsed = COMPARE.parse_probe_output(refused.stdout)
        self.assertEqual(parsed["refused_records"], 39)
        self.assertEqual(parsed["refusal_categories"], {"inputNonzeroSubnormal": 39})
        valid = COMPARE._records_to_protocol([_record(), _record(), _record()])
        for malformed in (valid[:-20], valid + b"\n", b"0 " + b"0" * 513 + b"\n"):
            with self.subTest(length=len(malformed)):
                rejected = subprocess.run(
                    [str(_PROBE)], input=malformed, stdout=subprocess.PIPE,
                    stderr=subprocess.DEVNULL, check=False,
                )
                self.assertNotEqual(rejected.returncode, 0)

    def test_probe_authentication_rejects_symlink_mode_hash_and_revalidates(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            target = root / "probe"
            if _PROBE is None:
                self.skipTest("built compare probe is unavailable")
            shutil.copy2(_PROBE, target)
            target.chmod(0o700)
            expected = hashlib.sha256(target.read_bytes()).hexdigest()
            old_pin = COMPARE.PINNED_PROBE_SHA256
            COMPARE.PINNED_PROBE_SHA256 = expected
            try:
                handle, actual = COMPARE._authenticate_probe(str(target), expected)
                self.assertEqual(actual, expected)
                handle.close()
            finally:
                COMPARE.PINNED_PROBE_SHA256 = old_pin
            target.chmod(0o702)
            COMPARE.PINNED_PROBE_SHA256 = expected
            try:
                with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-file-refused"):
                    COMPARE._authenticate_probe(str(target), expected)
            finally:
                COMPARE.PINNED_PROBE_SHA256 = old_pin
            target.chmod(0o700)
            target.write_bytes(target.read_bytes() + b"mutation")
            with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-hash-mismatch"):
                COMPARE._authenticate_probe(str(target))
            link = root / "link"
            link.symlink_to(target)
            with self.assertRaises(COMPARE.CompareRefusal):
                COMPARE._authenticate_probe(str(link), expected)

    def test_caller_supplied_fake_probe_digest_never_authorizes(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            fake = pathlib.Path(directory) / "fake"
            valid_protocol = _probe_output()
            fake.write_bytes(
                b"#!/bin/sh\n"
                + b"cat <<'OGC_VALID_PROTOCOL'\n"
                + valid_protocol
                + b"OGC_VALID_PROTOCOL\n"
            )
            fake.chmod(0o700)
            self.assertEqual(
                subprocess.run(
                    [str(fake)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                    check=False,
                ).stdout,
                valid_protocol,
            )
            self.assertEqual(COMPARE.parse_probe_output(valid_protocol)["matched_lanes"], 468)
            fake_digest = hashlib.sha256(fake.read_bytes()).hexdigest()
            with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-hash-mismatch"):
                COMPARE._authenticate_probe(str(fake))
            with self.assertRaisesRegex(COMPARE.CompareRefusal, "probe-hash-argument-refused"):
                COMPARE._authenticate_probe(str(fake), fake_digest)


if __name__ == "__main__":
    unittest.main()
