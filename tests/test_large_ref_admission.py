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
VALIDATOR_PATH = ROOT / "tools" / "validate_large_ref_admission.py"
RUNTIME_SOURCE = ROOT / "src" / "LargeReferenceRuntimeCapture.cpp"
RUNNER_SOURCE = ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh"


def load_validator():
    spec = importlib.util.spec_from_file_location("large_ref_admission", VALIDATOR_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load admission validator")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


VALIDATOR = load_validator()


def logger_line(value: dict[str, object]) -> str:
    return "[2026-08-24 00:00:00.000] [info] " + json.dumps(value)


def event(case_id: str = "stock-solitude") -> dict[str, object]:
    names = VALIDATOR.expected_plugins(case_id)
    value: dict[str, object] = {
        "schema": 1,
        "event": "large-ref-merge-admission",
        "status": "blocked",
        "reason": "map-stability-unproven",
        "runtime": "1.6.1170.0",
        "phase": "kDataLoaded-read-only-before-cell-attachment",
        "executable_sha256": "a" * 64,
        "address_library_sha256": "b" * 64,
        "target_input_sha256": "c" * 64,
        "case_id": case_id,
        "worldspace_form_id": "00037EDF" if case_id == "stock-solitude" else "02000800",
        "plugins": [{"index": index, "name": name} for index, name in enumerate(names)],
        "cells": [],
    }
    if case_id == "fixture-order-a":
        value["cells"] = [
            {"form_id": "03000A08", "x": 5, "y": 0, "worldspace_form_id": "02000800"},
            {"form_id": "04000A09", "x": 7, "y": 0, "worldspace_form_id": "02000800"},
            {"form_id": "04000A0A", "x": 8, "y": 0, "worldspace_form_id": "02000800"},
        ]
    elif case_id == "fixture-order-b":
        value["cells"] = [
            {"form_id": "04000A08", "x": 5, "y": 0, "worldspace_form_id": "02000800"},
            {"form_id": "03000A09", "x": 7, "y": 0, "worldspace_form_id": "02000800"},
            {"form_id": "03000A0A", "x": 8, "y": 0, "worldspace_form_id": "02000800"},
        ]
    return value


class LargeReferenceAdmissionTests(unittest.TestCase):
    def test_stock_and_fixture_admissions_validate(self) -> None:
        for case_id in ("stock-solitude", "fixture-order-a", "fixture-order-b"):
            VALIDATOR.validate_record(
                event(case_id),
                expected_exe="a" * 64,
                expected_address_library="b" * 64,
                expected_target_input="c" * 64,
                expected_case=case_id,
                expected_worldspace="00037EDF" if case_id == "stock-solitude" else "02000800",
            )

    def test_duplicate_events_and_ready_map_event_are_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "GrassOracle.log"
            serialized = logger_line(event()).rstrip("\n")
            path.write_text(serialized + "\n" + serialized + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
            path.write_text(logger_line(event()) + " trailing\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
        ready = event()
        ready["status"] = "ready"
        with self.assertRaisesRegex(ValueError, "map-stability"):
            VALIDATOR.validate_record(ready)

    def test_discovery_extracts_only_strict_prefixed_json_payload(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "GrassOracle.log"
            path.write_text(logger_line(event()) + "\n", encoding="utf-8")
            self.assertEqual(VALIDATOR.discover(path)["event"], "large-ref-merge-admission")
            path.write_text(json.dumps(event()) + "\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
            path.write_text(
                "[2026-08-24 00:00:00.000] [info] {not-json}\n", encoding="utf-8"
            )
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)
            path.write_text(logger_line(event()) + " trailing\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "exactly one"):
                VALIDATOR.discover(path)

    def test_held_capture_descriptor_validates_and_writes_summary_exclusively(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "admission.jsonl").write_text(logger_line(event()) + "\n", encoding="utf-8")
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                admission_fd = os.open("admission.jsonl", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=fd)
                try:
                    VALIDATOR.validate_open_fd(
                        admission_fd,
                        expected_exe="a" * 64,
                        expected_address_library="b" * 64,
                        expected_target_input="c" * 64,
                        expected_case="stock-solitude",
                        expected_worldspace="00037EDF",
                    )
                finally:
                    os.close(admission_fd)
                info = os.fstat(fd)
                VALIDATOR.discover_fd(
                    fd,
                    expected_device=info.st_dev,
                    expected_inode=info.st_ino,
                    expected_exe="a" * 64,
                    expected_address_library="b" * 64,
                    expected_target_input="c" * 64,
                    expected_case="stock-solitude",
                    expected_worldspace="00037EDF",
                )
                VALIDATOR._write_summary_at(fd, info.st_dev, info.st_ino)
                with self.assertRaises(ValueError):
                    VALIDATOR._write_summary_at(fd, info.st_dev, info.st_ino)
            finally:
                os.close(fd)
            self.assertEqual((root / "Summary.json").read_text(encoding="ascii"), "large-ref admission validated\n")

    def test_wrong_identity_order_worldspace_and_unexpected_maps_rejected(self) -> None:
        for key, value in (
            ("case_id", "fixture-order-b"),
            ("worldspace_form_id", "02000800"),
            ("executable_sha256", "d" * 64),
        ):
            invalid = event()
            invalid[key] = value
            with self.assertRaises(ValueError):
                VALIDATOR.validate_record(invalid, expected_exe="a" * 64)
        invalid = event()
        invalid["maps"] = {}
        with self.assertRaisesRegex(ValueError, "keys"):
            VALIDATOR.validate_record(invalid)

    def test_boolean_and_out_of_range_indices_coordinates_are_rejected(self) -> None:
        invalid = event()
        invalid["schema"] = True
        with self.assertRaisesRegex(ValueError, "schema/event"):
            VALIDATOR.validate_record(invalid)
        invalid = event()
        invalid["plugins"][0]["index"] = False
        with self.assertRaisesRegex(ValueError, "index"):
            VALIDATOR.validate_record(invalid)
        invalid = event("fixture-order-a")
        invalid["cells"][0]["x"] = True
        with self.assertRaisesRegex(ValueError, "coordinate"):
            VALIDATOR.validate_record(invalid)
        invalid = event("fixture-order-a")
        invalid["cells"][0]["y"] = 32768
        with self.assertRaisesRegex(ValueError, "coordinate"):
            VALIDATOR.validate_record(invalid)

    def test_missing_or_wrong_fixture_cell_is_rejected(self) -> None:
        invalid = event("fixture-order-a")
        invalid["cells"] = invalid["cells"][:-1]
        with self.assertRaisesRegex(ValueError, "three cells"):
            VALIDATOR.validate_record(invalid)
        invalid = event("fixture-order-a")
        cells = invalid["cells"]
        assert isinstance(cells, list)
        cells[0]["form_id"] = "03000A09"
        with self.assertRaisesRegex(ValueError, "identity"):
            VALIDATOR.validate_record(invalid)

    def test_source_and_runner_keep_admission_separate_and_fail_closed(self) -> None:
        source = RUNTIME_SOURCE.read_text(encoding="utf-8")
        self.assertIn('"large-ref-merge-admission"', source)
        self.assertIn('status\\\":\\\"blocked', source)
        self.assertIn('reason\\\":\\\"map-stability-unproven', source)
        self.assertIn("EmitAdmissionEvent", source)
        self.assertIn("BSTHashMap", source)
        self.assertIn("Never iterate these live maps speculatively", source)
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        self.assertIn("validate_large_ref_admission.py", runner)
        self.assertIn('admission_validator = sys.argv[7]', runner)
        self.assertIn('sys.executable', runner)
        self.assertIn('"--admission-fd", str(fd)', runner)
        self.assertIn('pass_fds=(fd, capture_fd)', runner)
        self.assertIn('os.stat("admission.jsonl", dir_fd=capture_fd', runner)
        self.assertIn('os.fsync(fd)', runner)
        self.assertNotIn('\n    "${admission_validator}" "${admission_capture}"', runner)
        self.assertIn("large-ref-merge-capture", runner)
        self.assertIn("large-ref-merge-ready", runner)
        self.assertNotIn("prefix.rglob", runner)
        self.assertIn("Skyrim.ccc", runner)
        self.assertIn('cp --reflink=auto -- "${source_game}/SkyrimSE.exe"', runner)
        self.assertIn("O_NOFOLLOW", runner)
        self.assertIn('exec {capture_directory_fd}<"${capture_directory}"', runner)
        self.assertIn('exec {prefix_directory_fd}<"${prefix_pfx}"', runner)
        self.assertIn('exec {runtime_directory_fd}<"${runtime_root}"', runner)
        self.assertIn('dir_fd=parent_fd', runner)
        self.assertIn('runtime_fd, ("gamescope.log",)', runner)
        self.assertIn("GrassOracle.log", runner)
        self.assertIn("gamescope.log", runner)
        self.assertIn("observer_child_reaped_or_gone", runner)
        self.assertNotIn("expected exactly one ready large-ref-merge event", runner)

    def test_poll_failure_never_invokes_validator_or_creates_summary(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        forbidden = event()
        forbidden["event"] = "large-ref-merge-capture"
        for records in ([], [event(), event()], [event(), forbidden]):
            with self.subTest(record_count=len(records)), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                prefix = root / "pfx"
                log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
                log_path.parent.mkdir(parents=True)
                if records:
                    log_path.write_text(
                        "".join(logger_line(record) + "\n" for record in records),
                        encoding="utf-8",
                    )
                marker = root / "validator-called"
                validator = root / "validator.sh"
                validator.write_text(
                    "#!/bin/sh\ntouch " + shlex.quote(str(marker)) + "\n",
                    encoding="utf-8",
                )
                os.chmod(validator, 0o700)
                shell = "\n".join(
                    (
                        "set -eu",
                        f"prefix_pfx={shlex.quote(str(prefix))}",
                        f"admission_capture={shlex.quote(str(root / 'admission.jsonl'))}",
                        f"admission_validator={shlex.quote(str(validator))}",
                        f"capture_directory={shlex.quote(str(root))}",
                        'exec {prefix_directory_fd}<"${prefix_pfx}"',
                        'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'exec {capture_directory_fd}<"${capture_directory}"',
                        'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                        'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                        'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF',
                        "poll_admission()\n{" + function + "}",
                        "if poll_admission; then exit 99; fi",
                    )
                )
                result = subprocess.run(
                    ["bash", "-c", shell], capture_output=True, text=True, check=False
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse(marker.exists())
                self.assertFalse((root / "Summary.json").exists())

    def test_success_preserves_regular_raw_logs_before_root_removal(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("preserve_runtime_diagnostics()\n{", 1)[1].split(
            "}\npreserve_runtime_diagnostics ||", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text('{"event":"large-ref-merge-admission"}\n', encoding="utf-8")
            runtime = root / "runtime"
            runtime.mkdir()
            gamescope = runtime / "gamescope.log"
            gamescope.write_text("diagnostic\n", encoding="utf-8")
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"capture_directory={shlex.quote(str(root / 'capture'))}",
                    f"runtime_root={shlex.quote(str(runtime))}",
                    "mkdir -p \"${capture_directory}\"",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {runtime_directory_fd}<"${runtime_root}"',
                    'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    "preserve_runtime_diagnostics()\n{" + function + "}",
                    "preserve_runtime_diagnostics",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            for name, expected in (("GrassOracle.log", log_path.read_bytes()), ("gamescope.log", gamescope.read_bytes())):
                destination = root / "capture" / name
                self.assertTrue(destination.is_file())
                self.assertFalse(destination.is_symlink())
                self.assertEqual(destination.read_bytes(), expected)

    def test_poll_rejects_admission_unlink_after_exact_fd_validation(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(event()) + "\n", encoding="utf-8")
            validator = root / "validator.sh"
            validator.write_text(
                "import os\n"
                "os.unlink(" + repr(str(root / "admission.jsonl")) + ")\n",
                encoding="utf-8",
            )
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"admission_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; address_hash="bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"; target_input_hash="cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"; case_id=stock-solitude; worldspace=00037EDF',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse((root / "Summary.json").exists())

    def test_poll_rejects_admission_replacement_after_exact_fd_validation(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(event()) + "\n", encoding="utf-8")
            validator = root / "validator.sh"
            validator.write_text(
                "import os\n"
                "target = " + repr(str(root / "admission.jsonl")) + "\n"
                "os.unlink(target)\n"
                "with open(target, 'w', encoding='ascii') as stream:\n"
                "    stream.write('replacement\\n')\n",
                encoding="utf-8",
            )
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"admission_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse((root / "Summary.json").exists())

    def test_poll_success_uses_real_validator_with_inherited_admission_fd(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            log_path = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log_path.parent.mkdir(parents=True)
            log_path.write_text(logger_line(event()) + "\n", encoding="utf-8")
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"admission_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; address_hash="bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"; target_input_hash="cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"; case_id=stock-solitude; worldspace=00037EDF',
                    "poll_admission()\n{" + function + "}",
                    "poll_admission",
                    'test -s "${capture_directory}/admission.jsonl"',
                    'test "$(cat "${capture_directory}/Summary.json")" = "large-ref admission validated"',
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_poll_rejects_symlinked_intermediate_log_directory(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        function = runner.split("poll_admission()\n{", 1)[1].split(
            "}\nadmission_found=0", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "pfx"
            prefix.mkdir()
            outside = root / "outside"
            outside.mkdir()
            (outside / "GrassOracle.log").write_text(
                json.dumps(event()) + "\n", encoding="utf-8"
            )
            (prefix / "drive_c").symlink_to(outside, target_is_directory=True)
            marker = root / "validator-called"
            validator = root / "validator.sh"
            validator.write_text(
                "#!/bin/sh\ntouch " + shlex.quote(str(marker)) + "\n", encoding="utf-8"
            )
            os.chmod(validator, 0o700)
            shell = "\n".join(
                (
                    "set -eu",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    f"admission_capture={shlex.quote(str(root / 'admission.jsonl'))}",
                    f"admission_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF',
                    "poll_admission()\n{" + function + "}",
                    "if poll_admission; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(marker.exists())
            self.assertFalse((root / "Summary.json").exists())


if __name__ == "__main__":
    unittest.main()
