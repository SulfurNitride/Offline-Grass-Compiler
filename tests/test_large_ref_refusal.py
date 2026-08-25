from __future__ import annotations

import importlib.util
import json
import os
import shlex
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
VALIDATOR_PATH = ROOT / "tools" / "validate_large_ref_refusal.py"
RUNNER_PATH = ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh"


def load_validator():
    spec = importlib.util.spec_from_file_location("large_ref_refusal", VALIDATOR_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load refusal validator")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


VALIDATOR = load_validator()


def logger_line(value: dict[str, object]) -> str:
    return "[2026-08-24 00:00:00.000] [info] " + json.dumps(value)


def refusal(
    reason: str = "full-plugin-count-mismatch",
    case_id: str = "stock-solitude",
) -> dict[str, object]:
    value: dict[str, object] = {
        "schema": 3,
        "event": "large-ref-merge-refusal",
        "status": "blocked",
        "reason": reason,
        "runtime": "1.6.1170.0",
        "phase": "kDataLoaded-read-only-before-cell-attachment",
        "executable_sha256": "a" * 64,
        "address_library_sha256": "b" * 64,
        "target_input_sha256": "c" * 64,
        "case_id": case_id,
        "worldspace_form_id": "00037EDF" if case_id == "stock-solitude" else "05000800",
    }
    if reason == "environment-runtime-identity":
        for key in (
            "executable_sha256", "address_library_sha256", "target_input_sha256",
            "case_id", "worldspace_form_id",
        ):
            value.pop(key)
    if reason in VALIDATOR.COUNT_REASONS:
        value["expected_count"] = VALIDATOR.expected_full_plugin_count(case_id) if reason == "full-plugin-count-mismatch" else 0
        value["observed_count"] = value["expected_count"] + 1
    if reason in VALIDATOR.INDEX_REASONS:
        value["expected_index"] = 1
        value["observed_index"] = 2
    if reason == "native-module-attestation-failed":
        value["native_module_relation"] = "not-established"
        value["selected_proton_profile_id"] = VALIDATOR.SELECTED_PROTON_PROFILE_ID
        value["selected_proton_profile_sha256"] = VALIDATOR.SELECTED_PROTON_PROFILE_SHA256
        value["native_mapped_image_status"] = VALIDATOR.NATIVE_MAPPED_IMAGE_STATUS
    return value


class LargeReferenceRefusalTests(unittest.TestCase):
    def test_native_failure_is_explicit_and_never_success(self) -> None:
        value = refusal("native-module-attestation-failed")
        VALIDATOR.validate_record(value)
        for key, replacement in (
            ("native_module_relation", VALIDATOR.NATIVE_MODULE_RELATION),
            ("native_mapped_image_status", "0x00000000"),
            ("selected_proton_profile_id", "other"),
            ("selected_proton_profile_sha256", "0" * 64),
        ):
            invalid = dict(value)
            invalid[key] = replacement
            with self.subTest(key=key), self.assertRaises(ValueError):
                VALIDATOR.validate_record(invalid)

    def _run_extracted_poll(self, function: str, root: Path, expected_status: int) -> subprocess.CompletedProcess[str]:
        prefix = root / "pfx"
        shell = "\n".join(
            (
                "set -eu",
                f"prefix_pfx={shlex.quote(str(prefix))}",
                f"refusal_validator={shlex.quote(str(VALIDATOR_PATH))}",
                f"admission_validator={shlex.quote(str(VALIDATOR_PATH))}",
                f"capture_directory={shlex.quote(str(root))}",
                'exec {prefix_directory_fd}<"${prefix_pfx}"',
                'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                'exec {capture_directory_fd}<"${capture_directory}"',
                'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                'exe_hash="' + "a" * 64 + '"; address_hash="' + "b" * 64 + '"; target_input_hash="' + "c" * 64 + '"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
                "poll_admission()\n{" + function + "}",
                f"if poll_admission; then exit 99; else status=$?; test \"$status\" = {expected_status}; fi",
            )
        )
        return subprocess.run(
            ["bash", "-c", shell], capture_output=True, text=True, check=False
        )

    def test_each_structured_reason_and_required_detail_validates(self) -> None:
        for reason in sorted(VALIDATOR.REASONS):
            with self.subTest(reason=reason):
                value = refusal(reason)
                VALIDATOR.validate_record(
                    value,
                    expected_exe="a" * 64,
                    expected_address_library="b" * 64,
                    expected_target_input="c" * 64,
                    expected_case="stock-solitude",
                    expected_worldspace="00037EDF",
                )

    def test_fixture_full_plugin_refusal_contract_is_eight_and_base_aware(self) -> None:
        for case_id in ("fixture-order-a", "fixture-order-b"):
            value = refusal(case_id=case_id)
            VALIDATOR.validate_record(
                value,
                expected_case=case_id,
                expected_worldspace="05000800",
            )
            self.assertEqual(value["expected_count"], 8)
        invalid = refusal(case_id="fixture-order-a")
        invalid["expected_count"] = 5
        with self.assertRaisesRegex(ValueError, "case contract"):
            VALIDATOR.validate_record(invalid)

    def test_environment_failure_requires_all_identity_fields_absent(self) -> None:
        value = refusal("environment-runtime-identity")
        VALIDATOR.validate_record(value)
        full = refusal()
        full["reason"] = "environment-runtime-identity"
        with self.assertRaisesRegex(ValueError, "omit all identity"):
            VALIDATOR.validate_record(full)
        partial = dict(full)
        partial.pop("case_id")
        with self.assertRaisesRegex(ValueError, "omit all identity"):
            VALIDATOR.validate_record(partial)
        invalid = refusal("full-plugin-count-mismatch")
        for key in (
            "executable_sha256", "address_library_sha256", "target_input_sha256",
            "case_id", "worldspace_form_id",
        ):
            invalid.pop(key)
        with self.assertRaises(ValueError):
            VALIDATOR.validate_record(invalid)

    def test_bool_unknown_fields_maps_and_cross_event_are_rejected(self) -> None:
        for key in ("schema", "expected_count", "observed_count"):
            value = refusal()
            value[key] = True
            with self.subTest(key=key), self.assertRaises(ValueError):
                VALIDATOR.validate_record(value)
        for extra in ("maps", "plugins", "cells", "capture", "ready"):
            value = refusal()
            value[extra] = []
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                VALIDATOR.validate_record(value)
        value = refusal()
        value["event"] = "large-ref-merge-admission"
        with self.assertRaises(ValueError):
            VALIDATOR.validate_record(value)
        for reason in ("allocation-failure", "unexpected-capture-failure"):
            forged = refusal(reason)
            with self.subTest(reason=reason), self.assertRaises(ValueError):
                VALIDATOR.validate_record(forged)

    def test_bad_identity_detail_and_worldspace_are_rejected(self) -> None:
        cases = [
            ("runtime", "1.6.1170.1"),
            ("phase", "after-attachment"),
            ("worldspace_form_id", "00037edf"),
            ("target_input_sha256", "d" * 64),
        ]
        for key, replacement in cases:
            value = refusal()
            value[key] = replacement
            with self.subTest(key=key), self.assertRaises(ValueError):
                VALIDATOR.validate_record(value, expected_target_input="c" * 64)
        value = refusal("worldspace-unavailable")
        value["expected_count"] = 1
        value["observed_count"] = 2
        with self.assertRaises(ValueError):
            VALIDATOR.validate_record(value)

    def test_prefixed_discovery_is_strict_and_duplicate_safe(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "GrassOracle.log"
            path.write_text(logger_line(refusal()) + "\n", encoding="utf-8")
            self.assertEqual(VALIDATOR.discover(path)["event"], "large-ref-merge-refusal")
            path.write_text(
                logger_line(refusal()) + "\n" + logger_line(refusal()) + "\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
            path.write_text(
                "[2026-08-24 00:00:00.000] [info] {not-json}\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
            path.write_text(json.dumps(refusal()) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)

    def test_json_duplicate_keys_are_rejected_at_every_object_level(self) -> None:
        valid = logger_line(refusal())
        self.assertEqual(len(VALIDATOR._records_from_bytes((valid + "\n").encode())), 1)
        prefix = "[2026-08-24 00:00:00.000] [info] "
        for duplicate in (
            '{"schema":2,"event":"large-ref-merge-refusal","schema":1}',
            '{"schema":2,"event":"large-ref-merge-refusal","event":"other"}',
            '{"schema":2,"event":"large-ref-merge-refusal","native_module_relation":"'
            + "not-established"
            + '","native_module_relation":"'
            + VALIDATOR.NATIVE_MODULE_RELATION
            + '"}',
            '{"schema":2,"event":"large-ref-merge-refusal","nested":['
            '{"reason":"environment-runtime-identity","reason":"other"}]}',
        ):
            with self.subTest(duplicate=duplicate), self.assertRaisesRegex(
                ValueError, "duplicate JSON key"
            ):
                VALIDATOR._records_from_bytes((prefix + duplicate + "\n").encode())

    def test_held_refusal_fd_is_bounded_and_identity_checked(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            record = logger_line(refusal()) + "\n"
            (root / "refusal.jsonl").write_text(record, encoding="utf-8")
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                info = os.fstat(fd)
                result = VALIDATOR.discover_fd(
                    fd,
                    expected_device=info.st_dev,
                    expected_inode=info.st_ino,
                    expected_exe="a" * 64,
                    expected_address_library="b" * 64,
                    expected_target_input="c" * 64,
                    expected_case="stock-solitude",
                    expected_worldspace="00037EDF",
                )
                self.assertEqual(result["reason"], "full-plugin-count-mismatch")
            finally:
                os.close(fd)

    def test_runner_has_separate_fast_refusal_state_and_forbidden_event_gate(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        self.assertIn("validate_large_ref_refusal.py", source)
        self.assertIn('refusal_validator if is_refusal else admission_validator', source)
        self.assertIn('"${refusal_validator}"', source)
        self.assertNotIn('${refusal_validator:-${admission_validator}}', source)
        self.assertIn('"refusal.jsonl" if is_refusal else "admission.jsonl"', source)
        self.assertIn('"RefusalSummary.json"', source)
        self.assertIn('raise SystemExit(3)', source)
        self.assertIn('if [[ "${poll_status}" == 3 ]]', source)
        self.assertIn('if records and refusal_records:', source)
        self.assertIn('raise SystemExit(2)', source)
        self.assertNotIn("LogFailure(FailureReason::kMapStabilityUnproven)",
                         (ROOT / "src/LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8"))

    def test_extracted_poll_validates_refusal_and_returns_fast_failure(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        function = source.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(refusal()) + "\n", encoding="utf-8")
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"refusal_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"admission_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="' + "a" * 64 + '"; address_hash="' + "b" * 64 + '"; target_input_hash="' + "c" * 64 + '"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; else status=$?; test \"$status\" = 3; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue((root / "refusal.jsonl").is_file())
            self.assertTrue((root / "RefusalSummary.json").is_file())
            self.assertFalse((root / "Summary.json").exists())
            summary = json.loads((root / "RefusalSummary.json").read_text(encoding="ascii"))
            self.assertEqual(
                summary,
                {
                    "schema": 1,
                    "event": "large-ref-merge-refusal-summary",
                    "status": "blocked",
                    "result": "refusal-validated",
                },
            )
            refusal_fd = os.open(
                root / "refusal.jsonl", os.O_RDONLY | os.O_NOFOLLOW
            )
            try:
                self.assertEqual(
                    VALIDATOR.validate_open_fd(refusal_fd)["reason"],
                    "full-plugin-count-mismatch",
                )
            finally:
                os.close(refusal_fd)

    def test_refusal_summary_unlink_is_rejected(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        function = source.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        tampered = function.replace(
            'verify_output_object(marker_fd, "RefusalSummary.json", marker)',
            'os.unlink("RefusalSummary.json", dir_fd=capture_fd)\n            verify_output_object(marker_fd, "RefusalSummary.json", marker)',
            1,
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            log_path = root / "pfx/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(refusal()) + "\n", encoding="utf-8")
            result = self._run_extracted_poll(tampered, root, 2)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_refusal_summary_replacement_is_rejected(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        function = source.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        replacement = 'b"{\\"replacement\\":true}\\n"'
        tampered = function.replace(
            'verify_output_object(marker_fd, "RefusalSummary.json", marker)',
            'os.unlink("RefusalSummary.json", dir_fd=capture_fd)\n            replacement_fd = os.open("RefusalSummary.json", os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=capture_fd)\n            os.write(replacement_fd, ' + replacement + ')\n            os.close(replacement_fd)\n            verify_output_object(marker_fd, "RefusalSummary.json", marker)',
            1,
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            log_path = root / "pfx/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(refusal()) + "\n", encoding="utf-8")
            result = self._run_extracted_poll(tampered, root, 2)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_extracted_poll_rejects_admission_and_refusal_together(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        function = source.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(
                logger_line(refusal()) + "\n" + logger_line({**refusal(), "event": "large-ref-merge-admission", "reason": "map-stability-unproven", "plugins": [], "cells": []}) + "\n",
                encoding="utf-8",
            )
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"refusal_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"admission_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="' + "a" * 64 + '"; address_hash="' + "b" * 64 + '"; target_input_hash="' + "c" * 64 + '"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; else status=$?; test \"$status\" = 2; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse((root / "refusal.jsonl").exists())
            self.assertFalse((root / "Summary.json").exists())

    def test_extracted_poll_rejects_malformed_refusal_without_marker(self) -> None:
        source = RUNNER_PATH.read_text(encoding="utf-8")
        function = source.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        invalid = refusal()
        invalid["reason"] = "not-a-real-reason"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(invalid) + "\n", encoding="utf-8")
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"refusal_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"admission_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="' + "a" * 64 + '"; address_hash="' + "b" * 64 + '"; target_input_hash="' + "c" * 64 + '"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; else status=$?; test \"$status\" = 2; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse((root / "RefusalSummary.json").exists())


if __name__ == "__main__":
    unittest.main()
