from __future__ import annotations

import copy
import importlib.util
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
VALIDATOR_PATH = ROOT / "tools" / "validate_large_ref_admission.py"
GENERATOR_PATH = ROOT / "tools" / "generate_large_ref_fixture.py"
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
        "schema": 3,
        "event": "large-ref-merge-admission",
        "status": "blocked",
        "reason": "map-stability-unproven",
        "runtime": "1.6.1170.0",
        "phase": "kDataLoaded-read-only-before-cell-attachment",
        "executable_sha256": "a" * 64,
        "address_library_sha256": "b" * 64,
        "target_input_sha256": "c" * 64,
        "native_module_relation": VALIDATOR.NATIVE_MODULE_RELATION,
        "selected_proton_profile_id": VALIDATOR.SELECTED_PROTON_PROFILE_ID,
        "selected_proton_profile_sha256": VALIDATOR.SELECTED_PROTON_PROFILE_SHA256,
        "native_mapped_image_status": VALIDATOR.NATIVE_MAPPED_IMAGE_STATUS,
        "main_module_size": 6,
        "case_id": case_id,
        "worldspace_form_id": "00037EDF" if case_id == "stock-solitude" else "05000800",
        "plugins": [{"index": index, "name": name} for index, name in enumerate(names)],
        "cells": [],
    }
    if case_id == "fixture-order-a":
        value["cells"] = [
            {"form_id": "06000A08", "x": 5, "y": 0, "worldspace_form_id": "05000800"},
            {"form_id": "07000A09", "x": 7, "y": 0, "worldspace_form_id": "05000800"},
            {"form_id": "07000A0A", "x": 8, "y": 0, "worldspace_form_id": "05000800"},
        ]
    elif case_id == "fixture-order-b":
        value["cells"] = [
            {"form_id": "07000A08", "x": 5, "y": 0, "worldspace_form_id": "05000800"},
            {"form_id": "06000A09", "x": 7, "y": 0, "worldspace_form_id": "05000800"},
            {"form_id": "06000A0A", "x": 8, "y": 0, "worldspace_form_id": "05000800"},
        ]
    return value


class LargeReferenceAdmissionTests(unittest.TestCase):
    def test_schema_and_profile_status_are_current_exact_contract(self) -> None:
        for key, value in (
            ("schema", 2),
            ("selected_proton_profile_id", "wrong-profile"),
            ("selected_proton_profile_sha256", "0" * 64),
            ("native_mapped_image_status", "0xc00000d4"),
        ):
            invalid = event()
            invalid[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                VALIDATOR.validate_record(invalid)

    def test_expected_profile_cross_binding_rejects_mismatch(self) -> None:
        with self.assertRaisesRegex(ValueError, "profile"):
            VALIDATOR.validate_record(event(), expected_profile_id="other")
        with self.assertRaisesRegex(ValueError, "profile"):
            VALIDATOR.validate_record(event(), expected_profile_sha256="0" * 64)

    def test_stock_and_fixture_admissions_validate(self) -> None:
        for case_id in ("stock-solitude", "fixture-order-a", "fixture-order-b"):
            VALIDATOR.validate_record(
                event(case_id),
                expected_exe="a" * 64,
                expected_address_library="b" * 64,
                expected_target_input="c" * 64,
                expected_case=case_id,
                expected_worldspace="00037EDF" if case_id == "stock-solitude" else "05000800",
            )

    def test_native_case_worldspace_binding_rejects_crossed_pairs(self) -> None:
        source = RUNTIME_SOURCE.read_text(encoding="utf-8")
        self.assertIn("bool IsCaseWorldspace(", source)
        self.assertIn("worldspace == ogc::kSolitudeWorldspaceFormId", source)
        self.assertIn("kFixtureWorldspaceFormId = 0x05000800u", source)
        self.assertIn("worldspace == kFixtureWorldspaceFormId", source)
        run_capture = source[source.index("void RunCapture() noexcept") : source.index("void MessageHandler")]
        install = source[source.index("bool InstallLargeReferenceRuntimeCapture() noexcept") :]
        self.assertIn("!IsCaseWorldspace(*caseId, expectedWorldspace)", run_capture)
        self.assertIn("!IsCaseWorldspace(*caseId, worldspace)", install)
        self.assertIn(
            "SetFailure(failure, FailureReason::kEnvironmentRuntimeIdentity);",
            run_capture,
        )
        self.assertIn(
            "LogFailure(FailureReason::kEnvironmentRuntimeIdentity);",
            install,
        )
        self.assertLess(
            run_capture.index("!IsCaseWorldspace(*caseId, expectedWorldspace)"),
            run_capture.index("AdmissionPlan plan"),
        )
        self.assertLess(
            run_capture.index("!IsCaseWorldspace(*caseId, expectedWorldspace)"),
            run_capture.index(
                "SetFailure(failure, FailureReason::kEnvironmentRuntimeIdentity);"
            ),
        )
        self.assertLess(
            install.index("!IsCaseWorldspace(*caseId, worldspace)"),
            install.index("RegisterListener"),
        )
        self.assertLess(
            install.index("!IsCaseWorldspace(*caseId, worldspace)"),
            install.index("LogFailure(FailureReason::kEnvironmentRuntimeIdentity);"),
        )
        for case_id, correct, crossed in (
            ("stock-solitude", "00037EDF", "05000800"),
            ("fixture-order-a", "05000800", "00037EDF"),
            ("fixture-order-b", "05000800", "00037EDF"),
        ):
            VALIDATOR.validate_record(event(case_id), expected_worldspace=correct)
            invalid = event(case_id)
            invalid["worldspace_form_id"] = crossed
            with self.subTest(case_id=case_id), self.assertRaises(ValueError):
                VALIDATOR.validate_record(invalid)

    def test_runner_manifest_attestation_is_exactly_case_bound(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        match = re.search(
            r"(?ms)^validate_fixture_manifest\(\) \{.*?(?=^if \[\[)",
            runner,
        )
        self.assertIsNotNone(match)
        assert match is not None
        function = match.group(0)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for order, opposite in (("a", "b"), ("b", "a")):
                manifest_dir = root / f"fixture-{order}"
                generated = subprocess.run(
                    [
                        sys.executable,
                        str(GENERATOR_PATH),
                        "--output-dir", str(manifest_dir),
                        "--order", order,
                        "--test-output",
                    ],
                    check=False,
                    capture_output=True,
                    text=True,
                )
                self.assertEqual(generated.returncode, 0, generated.stderr)
                manifest_path = manifest_dir / "FixtureManifest.json"
                payload = json.loads(
                    manifest_path.read_text(encoding="ascii")
                )
                def attest() -> subprocess.CompletedProcess[str]:
                    return subprocess.run(
                        [
                            "bash", "-c",
                            function + "\nvalidate_fixture_manifest \"$1\" \"$2\"",
                            "manifest-test",
                            str(manifest_path),
                            order,
                        ],
                        check=False,
                        capture_output=True,
                        text=True,
                    )

                valid = attest()
                self.assertEqual(valid.returncode, 0, valid.stderr)
                sibling_order = (
                    ["MergeSiblingA.esp", "MergeSiblingB.esp"]
                    if order == "a" else
                    ["MergeSiblingB.esp", "MergeSiblingA.esp"]
                )
                opposite_order = [*reversed(sibling_order)]
                corruptions: list[tuple[str, str, object, str]] = [
                    (
                        "schema",
                        "schema",
                        2,
                        "fixture manifest case identity",
                    ),
                    (
                        "case_id",
                        "case_id",
                        f"fixture-order-{opposite}",
                        "fixture manifest case identity",
                    ),
                    (
                        "runtime_load_order",
                        "runtime_load_order",
                        [
                            "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm",
                            "Dragonborn.esm", "MergeMaster.esm", *opposite_order,
                        ],
                        "fixture manifest runtime load order",
                    ),
                    (
                        "runtime_plugin_indices",
                        "runtime_plugin_indices",
                        {
                            **payload["runtime_plugin_indices"],
                            sibling_order[0]: 99,
                        },
                        "fixture manifest runtime plugin indices",
                    ),
                    (
                        "worldspace_local_form_id",
                        "worldspace_local_form_id",
                        "00000801",
                        "fixture manifest local WRLD FormID",
                    ),
                    (
                        "runtime_worldspace_form_id",
                        "runtime_worldspace_form_id",
                        "06000800",
                        "fixture manifest runtime WRLD FormID",
                    ),
                    (
                        "reversed_sibling_order",
                        "reversed_sibling_order",
                        order == "a",
                        "fixture manifest sibling-order flag",
                    ),
                    (
                        "load_order",
                        "load_order",
                        ["MergeMaster.esm", *opposite_order],
                        "fixture manifest synthetic load order",
                    ),
                    (
                        "plugins",
                        "plugins",
                        [
                            {"name": "CorruptFixturePlugin.esp", "sha256": "0" * 64},
                            *payload["plugins"][1:],
                        ],
                        "fixture manifest plugin entries",
                    ),
                ]
                for label, field, value, diagnostic in corruptions:
                    with self.subTest(order=order, corruption=label):
                        corrupted = copy.deepcopy(payload)
                        corrupted[field] = value
                        manifest_path.write_text(
                            json.dumps(corrupted) + "\n", encoding="ascii"
                        )
                        invalid = attest()
                        self.assertNotEqual(invalid.returncode, 0)
                        self.assertIn(diagnostic, invalid.stderr)
                manifest_path.write_text(
                    json.dumps(payload) + "\n", encoding="ascii"
                )

    def test_stock_requires_canonical_five_master_order(self) -> None:
        expected = [
            "Skyrim.esm",
            "Update.esm",
            "Dawnguard.esm",
            "HearthFires.esm",
            "Dragonborn.esm",
        ]
        self.assertEqual(VALIDATOR.expected_plugins("stock-solitude"), expected)
        for index in range(len(expected)):
            invalid = event()
            plugins = invalid["plugins"]
            assert isinstance(plugins, list)
            plugins[index]["name"] = "Wrong.esm"
            with self.subTest(kind="wrong-name", index=index), self.assertRaisesRegex(
                ValueError, "order/index"
            ):
                VALIDATOR.validate_record(invalid)
        for left, right in ((0, 1), (1, 2), (2, 3), (3, 4)):
            invalid = event()
            plugins = invalid["plugins"]
            assert isinstance(plugins, list)
            plugins[left], plugins[right] = plugins[right], plugins[left]
            with self.subTest(kind="swapped", left=left, right=right), self.assertRaisesRegex(
                ValueError, "order/index"
            ):
                VALIDATOR.validate_record(invalid)
        invalid = event()
        invalid["plugins"] = invalid["plugins"][:-1]
        with self.assertRaisesRegex(ValueError, "length"):
            VALIDATOR.validate_record(invalid)

    def test_runner_renders_case_specific_plugins_files(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        match = re.search(
            r"(?ms)^write_plugins_file\(\) \{.*?^\}\n",
            runner,
        )
        self.assertIsNotNone(match)
        assert match is not None
        function = match.group(0)
        expected = {
            "stock": [
                "*Skyrim.esm",
                "*Update.esm",
                "*Dawnguard.esm",
                "*HearthFires.esm",
                "*Dragonborn.esm",
            ],
            "a": [
                "*Skyrim.esm",
                "*Update.esm",
                "*Dawnguard.esm",
                "*HearthFires.esm",
                "*Dragonborn.esm",
                "*MergeMaster.esm",
                "*MergeSiblingA.esp",
                "*MergeSiblingB.esp",
            ],
            "b": [
                "*Skyrim.esm",
                "*Update.esm",
                "*Dawnguard.esm",
                "*HearthFires.esm",
                "*Dragonborn.esm",
                "*MergeMaster.esm",
                "*MergeSiblingB.esp",
                "*MergeSiblingA.esp",
            ],
        }
        with tempfile.TemporaryDirectory() as temporary:
            for case_id, expected_lines in expected.items():
                output = Path(temporary) / f"{case_id}.txt"
                subprocess.run(
                    [
                        "bash",
                        "-c",
                        function + '\nwrite_plugins_file "$1" "$2"',
                        "plugins-test",
                        case_id,
                        str(output),
                    ],
                    check=True,
                    capture_output=True,
                    text=True,
                )
                self.assertEqual(
                    output.read_text(encoding="utf-8").splitlines(),
                    expected_lines,
                )
                if case_id == "stock":
                    self.assertFalse(any("Merge" in line for line in expected_lines))
                    self.assertFalse(any(name in expected_lines for name in (
                        "*MergeMaster.esm", "*MergeSiblingA.esp", "*MergeSiblingB.esp"
                    )))
                else:
                    self.assertTrue(all(name in expected_lines for name in (
                        "*Dawnguard.esm", "*HearthFires.esm", "*Dragonborn.esm"
                    )))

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

    def test_json_duplicate_keys_are_rejected_at_every_object_level(self) -> None:
        valid = logger_line(event())
        self.assertEqual(len(VALIDATOR._records_from_bytes((valid + "\n").encode())), 1)
        prefix = "[2026-08-24 00:00:00.000] [info] "
        for duplicate in (
            '{"schema":2,"event":"large-ref-merge-admission","schema":1}',
            '{"schema":2,"event":"large-ref-merge-admission","event":"other"}',
            '{"schema":2,"event":"large-ref-merge-admission","native_module_relation":"'
            + VALIDATOR.NATIVE_MODULE_RELATION
            + '","native_module_relation":"not-established"}',
            '{"schema":2,"event":"large-ref-merge-admission","plugins":['
            '{"index":0,"index":1,"name":"Skyrim.esm"}]}',
        ):
            with self.subTest(duplicate=duplicate), self.assertRaisesRegex(
                ValueError, "duplicate JSON key"
            ):
                VALIDATOR._records_from_bytes((prefix + duplicate + "\n").encode())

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
            ("worldspace_form_id", "05000800"),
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
        cells[0]["form_id"] = "06000A09"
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
        self.assertIn('plan.plugins[2] = { "Dawnguard.esm" }', source)
        self.assertIn('plan.plugins[3] = { "HearthFires.esm" }', source)
        self.assertIn('plan.plugins[4] = { "Dragonborn.esm" }', source)
        self.assertIn('plan.plugins[5] = { "MergeMaster.esm" }', source)
        self.assertIn('plan.plugins[6] = { "MergeSiblingA.esp" }', source)
        self.assertIn('plan.plugins[7] = { "MergeSiblingB.esp" }', source)
        self.assertIn('plan.pluginCount = 8u', source)
        self.assertIn('0x05000800u', source)
        self.assertIn('GetLoadedLightModCount()', source)
        self.assertIn('if (caseId != "stock-solitude")', source)
        self.assertNotIn('if (plan.pluginCount == 5u)', source)
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        self.assertIn("validate_large_ref_admission.py", runner)
        self.assertIn('admission_validator = sys.argv[7]', runner)
        self.assertIn('sys.executable', runner)
        self.assertIn('"--admission-fd", str(fd)', runner)
        self.assertIn('pass_fds=(fd, capture_fd)', runner)
        self.assertIn('os.stat(name, dir_fd=capture_fd', runner)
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
        self.assertIn(
            "*Skyrim.esm\\n*Update.esm\\n*Dawnguard.esm\\n*HearthFires.esm\\n*Dragonborn.esm\\n",
            runner,
        )
        self.assertIn("observer_child_reaped_or_gone", runner)
        self.assertNotIn("expected exactly one ready large-ref-merge event", runner)

    def test_runner_uses_validated_steam_client_and_prefix_registry_setup(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        self.assertIn(
            'steam_client="${STEAM_CLIENT_ROOT:-/var/home/luke/.local/share/Steam}"',
            runner,
        )
        self.assertGreaterEqual(
            runner.count('STEAM_COMPAT_CLIENT_INSTALL_PATH="${steam_client}"'), 3
        )
        self.assertNotIn('STEAM_COMPAT_CLIENT_INSTALL_PATH="${proton_root}"', runner)
        self.assertIn("steam_client_fd", runner)
        self.assertIn("verify_steam_client_root", runner)
        self.assertIn("verify_proton_inputs", runner)
        for input_name in (
            "proton_bin", "wineserver_bin", "wine64_bin",
            "ntdll_unix_bin", "ntdll_windows_bin",
        ):
            self.assertIn(input_name, runner)
        for expected_hash in (
            "expected_proton_script_sha256", "expected_wineserver_sha256",
            "expected_wine64_sha256", "expected_ntdll_unix_sha256",
            "expected_ntdll_windows_sha256",
        ):
            self.assertIn(expected_hash, runner)
        for digest in (
            "f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e",
            "e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149",
            "0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35",
            "fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3",
            "99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f",
            "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7",
        ):
            self.assertIn(digest, runner)
        self.assertLess(runner.index("verify_proton_inputs()"), runner.index("observer_run_tagged_helper prefix-initialization"))
        self.assertNotIn("/proc/*/cmdline", runner)
        self.assertIn("steam_skyrim_prefix", runner)
        self.assertIn("write_registry_and_verify()", runner)
        self.assertIn('"reg.exe", "add"', runner)
        self.assertIn('query_script_name = "query-installed-path.cmd"', runner)
        self.assertIn('query_script_bytes = (', runner)
        self.assertIn(
            'r"call C:\\ogc-registry\\query-installed-path.cmd"', runner
        )
        self.assertNotIn("query_command =", runner)
        self.assertIn("C:\\\\ogc-registry\\\\installed-path-query.txt", runner)
        self.assertIn("installed path", runner)
        containment = runner.index("observer_prefix_scope_is_safe")
        registry = runner.index("write_registry_and_verify ||")
        launch = runner.index('"${gamescope_bin}" --backend headless')
        self.assertLess(containment, registry)
        self.assertLess(registry, launch)
        self.assertIn('os.open(\n    query_output_name,', runner)
        self.assertIn('os.open(\n    runtime_output_name,', runner)
        self.assertIn("prefix_directory_fd", runner)

    def test_sensitive_fd_registration_follows_each_authenticated_open(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        self.assertNotIn(
            'for sensitive_fd in "${steam_client_fd}" "${capture_directory_fd}"',
            runner,
        )
        cgroup_enable = runner.index("observer_enable_cgroup_scope ||")
        cgroup_register = runner.index(
            'observer_register_sensitive_fd "${OBSERVER_CGROUP_DIR_FD}"'
        )
        steam_open = runner.index('exec {steam_client_fd}<"${steam_client}"')
        steam_register = runner.index(
            'observer_register_sensitive_fd "${steam_client_fd}"'
        )
        capture_open = runner.index(
            'exec {capture_directory_fd}<"${capture_directory}"'
        )
        capture_register = runner.index(
            'observer_register_sensitive_fd "${capture_directory_fd}"'
        )
        runtime_open = runner.index('exec {runtime_directory_fd}<"${runtime_root}"')
        runtime_register = runner.index(
            'observer_register_sensitive_fd "${runtime_directory_fd}"'
        )
        prefix_open = runner.index('exec {prefix_directory_fd}<"${prefix_pfx}"')
        prefix_register = runner.index(
            'observer_register_sensitive_fd "${prefix_directory_fd}"'
        )
        self.assertGreater(cgroup_register, cgroup_enable)
        self.assertGreater(steam_register, steam_open)
        self.assertGreater(capture_register, capture_open)
        self.assertGreater(runtime_register, runtime_open)
        self.assertGreater(prefix_register, prefix_open)

    def test_registry_helper_uses_same_isolated_client_and_confines_output(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            runtime = root / "runtime"
            runtime.mkdir()
            fake_proton = root / "proton"
            fake_env = root / "env.txt"
            expected_overlay = "Z:\\isolated\\game-overlay\\"
            fake_proton.write_text(
                "#!/usr/bin/env python3\n"
                "import json, os, sys\n"
                "from pathlib import Path\n"
                "Path(os.environ['FAKE_ENV']).write_text(\n"
                "    os.environ['STEAM_COMPAT_CLIENT_INSTALL_PATH'] + '\\n',\n"
                "    encoding='ascii')\n"
                "if 'query-installed-path.cmd' in ' '.join(sys.argv):\n"
                "    Path(os.environ['FAKE_ARGV']).write_text(json.dumps(sys.argv[1:]), encoding='ascii')\n"
                "    script = Path(os.environ['WINEPREFIX']) / 'drive_c' / 'ogc-registry' / 'query-installed-path.cmd'\n"
                "    Path(os.environ['FAKE_SCRIPT']).write_bytes(script.read_bytes())\n"
                "if 'query' in ' '.join(sys.argv):\n"
                "    value = 'installed path    REG_SZ    ' + os.environ['FAKE_OVERLAY'] + '\\n'\n"
                "    query_path = Path(os.environ['WINEPREFIX']) / 'drive_c' / 'ogc-registry' / 'installed-path-query.txt'\n"
                "    query_path.write_bytes(value.encode(os.environ.get('FAKE_ENCODING', 'utf-8')))\n"
                "    sys.stdout.write('outer Proton diagnostic\\n')\n",
                encoding="utf-8",
            )
            os.chmod(fake_proton, 0o700)
            shell = "\n".join(
                (
                    "set -eu",
                    f"runtime_root={shlex.quote(str(runtime))}",
                    'exec {runtime_directory_fd}<"${runtime_root}"',
                    'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                    f"proton_bin={shlex.quote(str(fake_proton))}",
                    "profile_attestor_sha256=test-profile",
                    f"windows_overlay={shlex.quote(expected_overlay)}",
                    f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                    f"prefix_pfx={shlex.quote(str(runtime / 'compatdata' / 'pfx'))}",
                    'mkdir -p "${prefix_pfx}/drive_c"',
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    f"steam_client={shlex.quote(str(root / 'Steam'))}",
                    f"export FAKE_ENV={shlex.quote(str(fake_env))}",
                    f"export FAKE_ARGV={shlex.quote(str(root / 'argv.json'))}",
                    f"export FAKE_SCRIPT={shlex.quote(str(root / 'query.cmd'))}",
                    f"export FAKE_OVERLAY={shlex.quote(expected_overlay)}",
                    "export FAKE_ENCODING=utf-16le",
                    "steam_client_device=0; steam_client_inode=0",
                    "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                    "write_registry_and_verify()\n{" + helper + "\n}",
                    "write_registry_and_verify",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn("outer Proton diagnostic", result.stdout)
            self.assertEqual(fake_env.read_text(encoding="ascii").strip(), str(root / "Steam"))
            self.assertEqual(
                json.loads((root / "argv.json").read_text(encoding="ascii")),
                [
                    "run", "cmd.exe", "/d", "/s", "/c",
                    "call C:\\ogc-registry\\query-installed-path.cmd",
                ],
            )
            self.assertEqual(
                (root / "query.cmd").read_bytes(),
                b"@echo off\r\n"
                b"reg.exe query \"HKLM\\Software\\Wow6432Node\\Bethesda Softworks\\Skyrim Special Edition\" "
                b"/v \"installed path\" >\"C:\\ogc-registry\\installed-path-query.txt\" 2>&1\r\n"
                b"exit /b %errorlevel%\r\n",
            )
            self.assertNotIn(expected_overlay.encode("ascii"), (root / "query.cmd").read_bytes())
            self.assertIn(expected_overlay, (runtime / "registry-installed-path.txt").read_bytes().decode("utf-16le"))
            self.assertFalse((root / "registry-installed-path.txt").exists())

    def test_registry_readback_requires_one_exact_case_sensitive_value_row(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        expected_overlay = "Z:\\isolated\\game-overlay\\"
        valid_row = f"installed path    REG_SZ    {expected_overlay}"
        candidates = (
            (valid_row, True),
            (valid_row + "suffix", False),
            ("installed path    REG_SZ    Z:\\isolated\\..\\game-overlay\\", False),
            (valid_row + "\n" + valid_row, False),
            (f"installed path2    REG_SZ    {expected_overlay}", False),
            (f"installed path    REG_EXPAND_SZ    {expected_overlay}", False),
            (f"installed path    REG_SZ    {expected_overlay.replace('isolated', 'Isolated')}", False),
        )
        for output, should_pass in candidates:
            with self.subTest(output=output), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                runtime = root / "runtime"
                runtime.mkdir()
                fake_proton = root / "proton"
                fake_proton.write_text(
                    "#!/bin/sh\n"
                    "case \"$*\" in\n"
                    "  *query*) printf '%s\\n' \"$FAKE_OUTPUT\" >\"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\" ;;\n"
                    "esac\n",
                    encoding="utf-8",
                )
                os.chmod(fake_proton, 0o700)
                shell = "\n".join(
                    (
                        "set -eu",
                        f"runtime_root={shlex.quote(str(runtime))}",
                        'exec {runtime_directory_fd}<"${runtime_root}"',
                        'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                        'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                        f"proton_bin={shlex.quote(str(fake_proton))}",
                        "profile_attestor_sha256=test-profile",
                        f"windows_overlay={shlex.quote(expected_overlay)}",
                        f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                        f"prefix_pfx={shlex.quote(str(runtime / 'compatdata' / 'pfx'))}",
                        'mkdir -p "${prefix_pfx}/drive_c"',
                        'exec {prefix_directory_fd}<"${prefix_pfx}"',
                        'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                        f"steam_client={shlex.quote(str(root / 'Steam'))}",
                        f"export FAKE_OUTPUT={shlex.quote(output)}",
                        "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                        "write_registry_and_verify()\n{" + helper + "\n}",
                        "write_registry_and_verify",
                    )
                )
                result = subprocess.run(
                    ["bash", "-c", shell], capture_output=True, text=True, check=False
                )
                if should_pass:
                    self.assertEqual(result.returncode, 0, result.stderr)
                else:
                    self.assertNotEqual(result.returncode, 0, result.stderr)

    def test_registry_query_output_missing_or_symlinked_fails_closed(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        expected_overlay = "Z:\\isolated\\game-overlay\\"
        for mode in ("missing", "symlink"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                runtime = root / "runtime"
                runtime.mkdir()
                outside = root / "outside.txt"
                outside.write_text("installed path    REG_SZ    bad\n", encoding="ascii")
                fake_proton = root / "proton"
                fake_proton.write_text(
                    "#!/bin/sh\n"
                    "case \"$*\" in\n"
                    "  *query*) output=\"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; "
                    "rm -f -- \"$output\"; "
                    + ("ln -s -- \"$FAKE_OUTSIDE\" \"$output\"; " if mode == "symlink" else "")
                    + ";;\n"
                    "esac\n",
                    encoding="utf-8",
                )
                os.chmod(fake_proton, 0o700)
                shell = "\n".join(
                    (
                        "set -eu",
                        f"runtime_root={shlex.quote(str(runtime))}",
                        'exec {runtime_directory_fd}<"${runtime_root}"',
                        'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                        'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                        f"proton_bin={shlex.quote(str(fake_proton))}",
                        "profile_attestor_sha256=test-profile",
                        f"windows_overlay={shlex.quote(expected_overlay)}",
                        f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                        f"prefix_pfx={shlex.quote(str(runtime / 'compatdata' / 'pfx'))}",
                        'mkdir -p "${prefix_pfx}/drive_c"',
                        'exec {prefix_directory_fd}<"${prefix_pfx}"',
                        'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                        f"steam_client={shlex.quote(str(root / 'Steam'))}",
                        f"export FAKE_OUTSIDE={shlex.quote(str(outside))}",
                        "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                        "write_registry_and_verify()\n{" + helper + "\n}",
                        "if write_registry_and_verify; then exit 99; fi",
                    )
                )
                result = subprocess.run(
                    ["bash", "-c", shell], capture_output=True, text=True, check=False
                )
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_registry_query_nonzero_fails_closed(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            runtime = root / "runtime"
            runtime.mkdir()
            fake_proton = root / "proton"
            marker = root / "query-called"
            expected_overlay = "Z:\\isolated\\game-overlay\\"
            fake_proton.write_text(
                "#!/bin/sh\n"
                "case \"$*\" in\n"
                f"  *query-installed-path.cmd*) touch {shlex.quote(str(marker))}; exit 9 ;;\n"
                "esac\n",
                encoding="utf-8",
            )
            os.chmod(fake_proton, 0o700)
            shell = "\n".join(
                (
                    "set -eu",
                    f"runtime_root={shlex.quote(str(runtime))}",
                    'exec {runtime_directory_fd}<"${runtime_root}"',
                    'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                    f"proton_bin={shlex.quote(str(fake_proton))}",
                    "profile_attestor_sha256=test-profile",
                    f"windows_overlay={shlex.quote(expected_overlay)}",
                    f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                    f"prefix_pfx={shlex.quote(str(runtime / 'compatdata' / 'pfx'))}",
                    'mkdir -p "${prefix_pfx}/drive_c"',
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    f"steam_client={shlex.quote(str(root / 'Steam'))}",
                    "steam_client_device=0; steam_client_inode=0",
                    "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                    "write_registry_and_verify()\n{" + helper + "\n}",
                    "if write_registry_and_verify; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(marker.exists())
            self.assertFalse((runtime / "registry-installed-path.txt").exists())

    def test_registry_query_script_preexisting_symlink_fails_before_proton(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            runtime = root / "runtime"
            runtime.mkdir()
            prefix = runtime / "compatdata" / "pfx"
            registry = prefix / "drive_c" / "ogc-registry"
            registry.mkdir(parents=True)
            outside = root / "outside.cmd"
            outside.write_bytes(b"not the fixed query script")
            (registry / "query-installed-path.cmd").symlink_to(outside)
            fake_proton = root / "proton"
            marker = root / "invoked"
            fake_proton.write_text(
                "#!/bin/sh\n"
                f"touch {shlex.quote(str(marker))}\n",
                encoding="utf-8",
            )
            os.chmod(fake_proton, 0o700)
            expected_overlay = "Z:\\isolated\\game-overlay\\"
            shell = "\n".join(
                (
                    "set -eu",
                    f"runtime_root={shlex.quote(str(runtime))}",
                    'exec {runtime_directory_fd}<"${runtime_root}"',
                    'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                    f"proton_bin={shlex.quote(str(fake_proton))}",
                    "profile_attestor_sha256=test-profile",
                    f"windows_overlay={shlex.quote(expected_overlay)}",
                    f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                    f"prefix_pfx={shlex.quote(str(prefix))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    f"steam_client={shlex.quote(str(root / 'Steam'))}",
                    "steam_client_device=0; steam_client_inode=0",
                    "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                    "write_registry_and_verify()\n{" + helper + "\n}",
                    "if write_registry_and_verify; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(marker.exists())

    def test_registry_failure_short_circuits_before_query(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        helper = runner.split("write_registry_and_verify()\n{", 1)[1].split(
            "\n}\nverify_steam_client_root", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            runtime = root / "runtime"
            runtime.mkdir()
            fake_proton = root / "proton"
            marker = root / "query-called"
            expected_overlay = "Z:\\isolated\\game-overlay\\"
            fake_proton.write_text(
                "#!/bin/sh\n"
                "case \"$*\" in\n"
                f"  *query*) touch {shlex.quote(str(marker))} ;;\n"
                "esac\n"
                "case \"$*\" in *add*) exit 7;; esac\n",
                encoding="utf-8",
            )
            os.chmod(fake_proton, 0o700)
            shell = "\n".join(
                (
                    "set -eu",
                    f"runtime_root={shlex.quote(str(runtime))}",
                    'exec {runtime_directory_fd}<"${runtime_root}"',
                    'runtime_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${runtime_directory_fd}")"',
                    'runtime_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${runtime_directory_fd}")"',
                    f"proton_bin={shlex.quote(str(fake_proton))}",
                    "profile_attestor_sha256=test-profile",
                    f"windows_overlay={shlex.quote(expected_overlay)}",
                    f"prefix_root={shlex.quote(str(runtime / 'compatdata'))}",
                    f"prefix_pfx={shlex.quote(str(runtime / 'compatdata' / 'pfx'))}",
                    'mkdir -p "${prefix_pfx}/drive_c"',
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    f"steam_client={shlex.quote(str(root / 'Steam'))}",
                    "observer_collision_prelaunch_run_verified_profile() { local source=\"$1\"; shift 2; \"$source\" \"$@\"; }\nexport -f observer_collision_prelaunch_run_verified_profile",
                    "write_registry_and_verify()\n{" + helper + "\n}",
                    "if write_registry_and_verify; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(marker.exists())

    def test_steam_client_root_replacement_fails_closed(self) -> None:
        runner = RUNNER_SOURCE.read_text(encoding="utf-8")
        verifier = runner.split("verify_steam_client_root()\n{", 1)[1].split(
            "\n}\nverify_proton_inputs", 1
        )[0]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            steam = root / "Steam"
            outside = root / "outside"
            steam.mkdir()
            outside.mkdir()
            shell = "\n".join(
                (
                    "set -eu",
                    f"steam_client={shlex.quote(str(steam))}",
                    'exec {steam_client_fd}<"${steam_client}"',
                    'steam_client_device="$(stat -Lc \'%d\' "/proc/self/fd/${steam_client_fd}")"',
                    'steam_client_inode="$(stat -Lc \'%i\' "/proc/self/fd/${steam_client_fd}")"',
                    "verify_steam_client_root()\n{" + verifier + "\n}",
                    "verify_steam_client_root",
                    f"mv -- {shlex.quote(str(steam))} {shlex.quote(str(root / 'Steam-old'))}",
                    f"ln -s -- {shlex.quote(str(outside))} {shlex.quote(str(steam))}",
                    "if verify_steam_client_root; then exit 99; fi",
                )
            )
            result = subprocess.run(
                ["bash", "-c", shell], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)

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
                        f"refusal_validator={shlex.quote(str(validator))}",
                        f"capture_directory={shlex.quote(str(root))}",
                        'exec {prefix_directory_fd}<"${prefix_pfx}"',
                        'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                        'exec {capture_directory_fd}<"${capture_directory}"',
                        'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                        'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                        'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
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
                    f"refusal_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; address_hash="bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"; target_input_hash="cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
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
                    f"refusal_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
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
                    f"refusal_validator={shlex.quote(str(VALIDATOR_PATH))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; address_hash="bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"; target_input_hash="cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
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
                    f"refusal_validator={shlex.quote(str(validator))}",
                    f"capture_directory={shlex.quote(str(root))}",
                    'exec {prefix_directory_fd}<"${prefix_pfx}"',
                    'prefix_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'prefix_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${prefix_directory_fd}")"',
                    'exec {capture_directory_fd}<"${capture_directory}"',
                    'capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/${capture_directory_fd}")"',
                    'capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/${capture_directory_fd}")"',
                    'exe_hash="a"; address_hash="b"; target_input_hash="c"; case_id=stock-solitude; worldspace=00037EDF; staged_module_size=6',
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
