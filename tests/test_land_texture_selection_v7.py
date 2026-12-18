#!/usr/bin/env python3
"""Offline v7 content-fingerprint contract and staging tests."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import re
import shlex
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = load("land_contract_v7_test", TOOLS / "land_texture_selection_experiment_v7.py")
GENERATOR = load("land_generator_v7_test", TOOLS / "generate_land_texture_selection_fixture_v7.py")
ASSETS = load("land_assets_v7_test", TOOLS / "generate_land_texture_selection_assets_v7.py")
NORMALIZER = load("land_normalizer_v7_test", TOOLS / "normalize_land_texture_selection_v7.py")
RUNNER = load("land_runner_v7_test", TOOLS / "run_land_texture_selection_v7.py")


def identity(event: str, *, status: str = "refused", failure: str | None = None) -> dict:
    value = {
        "schema": 7,
        "event": event,
        "contract": CONTRACT.CONTRACT,
        "runtime_target": CONTRACT.RUNTIME_TARGET,
        "fixture_sha256": CONTRACT.SEMANTIC_FIXTURE_SHA256,
        "artifact_id": CONTRACT.ARTIFACT_ID,
        "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
        "run_id": "run-01",
        "role": "run-01",
        "repetition": 1,
        "status": status,
        "observation_count": 0 if status == "refused" else CONTRACT.POINT_COUNT,
        "native_execution": True,
    }
    if failure is not None:
        value["failure"] = failure
    return value


class LandTextureSelectionV7Tests(unittest.TestCase):
    def test_spec_fixture_and_exact_v5_differential(self):
        spec, digest = CONTRACT.load_spec()
        old = load("land_generator_v5_for_v7_test", TOOLS / "generate_land_texture_selection_fixture_v5.py").build_fixture().bytes
        artifact = GENERATOR.build_fixture().bytes
        self.assertEqual(digest, CONTRACT.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(len(artifact), CONTRACT.ARTIFACT_SIZE)
        self.assertEqual(hashlib.sha256(artifact).hexdigest(), CONTRACT.ARTIFACT_SHA256)
        CONTRACT.validate_v5_to_v7_differential(old, artifact)
        self.assertEqual(artifact.count(b"TX00"), 3)
        self.assertEqual(spec["artifact_binding"]["plugin_name"], CONTRACT.PLUGIN_NAME)

        def rejected(candidate: bytes):
            with self.assertRaises(CONTRACT.ContractError):
                CONTRACT.validate_v5_to_v7_differential(old, candidate)

        mutations = []
        for marker in (b"LAND", b"CELL", b"BTXT", b"ATXT", b"VTXT"):
            offset = artifact.find(marker)
            self.assertGreaterEqual(offset, 0)
            mutations.append(offset + 6)
        txst_group = artifact.find(b"TXST")
        self.assertGreaterEqual(txst_group, 0)
        mutations.extend((20, txst_group + 20, artifact.find(b"TX00") + 8))
        for offset in mutations:
            candidate = bytearray(artifact)
            candidate[offset] ^= 1
            rejected(bytes(candidate))
        rejected(artifact[:-1])

    def test_deterministic_dds_parser_rejects_header_block_truncation_and_path_errors(self):
        built = ASSETS.build_all()
        self.assertEqual(set(built), {"K0", "K1", "K2"})
        hashes = set()
        for label, payload in built.items():
            metadata = ASSETS.validate_asset(payload, label)
            hashes.add(metadata["sha256"])
            self.assertEqual(metadata["size"], ASSETS.DDS_SIZE)
            for offset in (4, 8, 12, 16, 20, 76, 80, 84, 108, 128, 130):
                candidate = bytearray(payload)
                candidate[offset] ^= 1
                with self.assertRaises(ASSETS.AssetError):
                    ASSETS.validate_asset(bytes(candidate), label)
            with self.assertRaises(ASSETS.AssetError):
                ASSETS.validate_asset(payload[:-1], label)
        self.assertEqual(len(hashes), 3)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            subprocess.run(
                ["python3", "-I", str(TOOLS / "generate_land_texture_selection_assets_v7.py"), "--output-dir", str(root)],
                check=True,
            )
            for label, relative in ASSETS.ASSET_PATHS.items():
                path = root / relative.replace("\\", "/")
                self.assertEqual(ASSETS.validate_asset_path(path, label)["size"], 136)
                self.assertEqual(stat.S_IMODE(path.stat().st_mode), 0o600)
            with self.assertRaises(ASSETS.AssetError):
                ASSETS.validate_asset_path(root / "wrong.dds", "K0")
            real_output = root / "real-output"
            real_output.mkdir(mode=0o700)
            alias_output = root / "alias-output"
            alias_output.symlink_to(real_output, target_is_directory=True)
            aliased = subprocess.run(
                ["python3", "-I", str(TOOLS / "generate_land_texture_selection_assets_v7.py"),
                 "--output-dir", str(alias_output)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(aliased.returncode, 2)

    def test_content_model_exhausts_exact_and_invalid_categories(self):
        expected = tuple(CONTRACT.TX00_PATHS.values())
        for index, path in enumerate(expected):
            self.assertEqual(CONTRACT.content_relation(path, expected), f"K{index}-content")
        self.assertEqual(CONTRACT.content_relation(None, expected), "empty-content")
        self.assertEqual(CONTRACT.content_relation("", expected), "empty-content")
        for value in (expected[0][:-1], expected[0] + ".bak", "prefix\\" + expected[0], expected[0].upper()):
            self.assertEqual(CONTRACT.content_relation(value, expected), "other-content")
        self.assertEqual(CONTRACT.content_relation(expected[0] + "\x00", expected), "invalid-content")
        self.assertEqual(CONTRACT.content_relation(42, expected), "invalid-content")
        with self.assertRaises(CONTRACT.ContractError):
            CONTRACT.content_relation(expected[0], (expected[0], expected[0], expected[2]))
        for index, pointer in enumerate(("T0", "T1", "T2")):
            controlled = CONTRACT.classify_texture_result(
                returned_present=True, returned_form_id=0,
                returned_source_relation="no-or-empty-source",
                nested_pointer_relation=pointer, nested_form_id=0x804 + index,
                nested_source_relation="single-fixture-source",
                observed_content=expected[index],
            )
            self.assertEqual(
                controlled["failure"],
                "unexpected-texture-provenance-anonymous-nested-texture-set-refused",
            )
            self.assertNotIn("label", controlled)
        for nested_id, source in ((1, "no-or-empty-source"), (0, "single-fixture-source")):
            gated = CONTRACT.classify_texture_result(
                returned_present=True, returned_form_id=0,
                returned_source_relation="no-or-empty-source",
                nested_pointer_relation="other", nested_form_id=nested_id,
                nested_source_relation=source, observed_content=expected[0],
            )
            self.assertEqual(
                gated["failure"],
                "unexpected-texture-provenance-nested-invariant-refused",
            )
        self.assertEqual(
            CONTRACT.classify_texture_result(
                returned_present=True, returned_form_id=0,
                returned_source_relation="no-or-empty-source",
                nested_pointer_relation="other", nested_form_id=0,
                nested_source_relation="no-or-empty-source", observed_content=expected[2]),
            {"label": "K2", "identity_relation": "anonymous-nested-content", "content_relation": "K2-content"})
        for observed, failure in ((None, CONTRACT.CONTENT_FAILURES[0]), ("other", CONTRACT.CONTENT_FAILURES[1])):
            result = CONTRACT.classify_texture_result(
                returned_present=True, returned_form_id=0,
                returned_source_relation="no-or-empty-source", nested_pointer_relation="other",
                nested_form_id=0, nested_source_relation="no-or-empty-source", observed_content=observed)
            self.assertEqual(result["failure"], failure)
        invalid = CONTRACT.classify_texture_result(
            returned_present=True, returned_form_id=0,
            returned_source_relation="no-or-empty-source", nested_pointer_relation="other",
            nested_form_id=0, nested_source_relation="no-or-empty-source",
            observed_content=expected[0] + "\x00")
        self.assertEqual(invalid["failure"], CONTRACT.CONTENT_FAILURES[2])
        self.assertEqual(
            CONTRACT.classify_texture_result(
                returned_present=False, returned_form_id=None,
                returned_source_relation="no-or-empty-source"),
            {"label": None, "identity_relation": "no-texture"})

    def test_normalizer_accepts_complete_content_observations_and_refuses_raw_fields(self):
        spec, _ = CONTRACT.load_spec()
        observations = []
        point_index = 0
        for case in spec["cases"]:
            for ordinal, point in enumerate(case["request"]["points"]):
                observations.append({
                    "schema": 7, "event": CONTRACT.OBSERVATION_EVENT,
                    "contract": CONTRACT.CONTRACT, "runtime_target": CONTRACT.RUNTIME_TARGET,
                    "fixture_sha256": CONTRACT.SEMANTIC_FIXTURE_SHA256,
                    "artifact_id": CONTRACT.ARTIFACT_ID, "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
                    "run_id": "run-01", "repetition": 1, "case_id": case["case_id"],
                    "point_ordinal": ordinal, "point_order": case["request"]["point_order"][ordinal],
                    "query_position": point, "returned_label": f"K{point_index % 3}",
                    "identity_relation": "anonymous-nested-content", "native_execution": True,
                })
                point_index += 1
        terminal = identity(CONTRACT.TERMINAL_EVENT, status="complete")
        payload = "\n".join(json.dumps(item, separators=(",", ":")) for item in observations + [terminal]) + "\n"
        normalized = NORMALIZER.normalize_probe_log(payload.encode())
        self.assertEqual(normalized["status"], "complete")
        self.assertEqual(normalized["observation_count"], 25)
        bad = dict(terminal, pointer="0x1234")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal((json.dumps(bad) + "\n").encode())

    def test_production_v7_spdlog_framing_is_exact_and_bounded(self):
        """Sanitized native framing is accepted; namespace mutations refuse."""

        active = (
            "[2026-01-02 03:04:05.007] [info] "
            "LAND texture v7 probe active: runtime=1.6.1170.0 "
            "contract=ogc-land-texture-selection-staging-v7 "
            "artifact=ogc-land-texture-selection-probe-v7 size=121344 run={role}"
        )
        startup = (
            "[2026-01-02 03:04:05.006] [info] "
            "GrassOracle v0.3.76 loading on runtime 1.6.1170.0"
        )
        admitted = (
            "[2026-01-02 03:04:05.008] [info] "
            "LAND texture v7 probe admitted lifecycle gate; waiting for main menu"
        )

        def terminal_for(role: str) -> dict:
            result = identity(
                CONTRACT.TERMINAL_EVENT,
                failure=CONTRACT.CONTENT_FAILURES[1],
            )
            result.update({
                "run_id": role, "role": role, "repetition": int(role[-2:]),
                "case_index": 2, "point_index": 2,
                "nested_pointer_relation": "other",
                "nested_id_relation": "zero-form-id",
                "nested_source_relation": "no-or-empty-source",
                "content_relation": "other-content",
            })
            return result

        def framed(role: str, *, extra: list[str] | None = None,
                   include_startup: bool = True, include_active: bool = True,
                   include_admitted: bool = True, line_ending: str = "\n") -> bytes:
            lines = []
            if include_startup:
                lines.append(startup)
            if include_active:
                lines.append(active.format(role=role))
            if include_admitted:
                lines.append(admitted)
            lines.extend(extra or [])
            lines.append(json.dumps(terminal_for(role), separators=(",", ":")))
            return line_ending.join(lines).encode("ascii") + line_ending.encode("ascii")

        for role in ("run-01", "run-02", "run-03"):
            self.assertEqual(
                NORMALIZER.detect_terminal(framed(role), role)["status"], "refused"
            )
        self.assertEqual(
            NORMALIZER.detect_terminal(framed("run-02", line_ending="\r\n"), "run-02")["status"],
            "refused",
        )
        for truncated in (framed("run-02")[:-1], framed("run-02", line_ending="\r\n")[:-1],
                          framed("run-02", line_ending="\r\n")[:-2]):
            with self.assertRaises(NORMALIZER.ContractError):
                NORMALIZER.detect_terminal(truncated, "run-02")

        invalid = [
            framed("run-01").replace(b"runtime=1.6.1170.0", b"runtime=1.6.1170.1"),
            framed("run-01").replace(
                b"contract=ogc-land-texture-selection-staging-v7",
                b"contract=wrong-v7",
            ),
            framed("run-01").replace(
                b"artifact=ogc-land-texture-selection-probe-v7",
                b"artifact=wrong-v7",
            ),
            framed("run-01").replace(b"size=121344", b"size=121345"),
            framed("run-01").replace(b"run=run-01", b"run=run-02"),
            framed("run-01").replace(
                (active.format(role="run-01") + "\n" + admitted).encode("ascii"),
                (active.format(role="run-01") + "\n" + active.format(role="run-01") + "\n" + admitted).encode("ascii"),
            ),
            framed("run-01", include_active=False),
            framed("run-01", include_admitted=False),
            framed("run-01").replace(
                (active.format(role="run-01") + "\n" + admitted).encode("ascii"),
                (admitted + "\n" + active.format(role="run-01")).encode("ascii"),
            ),
            framed("run-01", extra=[
                "[2026-01-02 03:04:05.009] [info] LAND texture v7 namespace injection"
            ]),
            framed("run-01") + (
                "[2026-01-02 03:04:05.009] [info] "
                "LAND texture v7 namespace injection\n"
            ).encode("ascii"),
            framed("run-01").replace(
                b"[2026-01-02 03:04:05.007] [info] LAND texture v7",
                b"[not-a-timestamp] [info] LAND texture v7",
            ),
            framed("run-01").replace(
                b"[2026-01-02 03:04:05.007] [info] LAND texture v7",
                b"[2026-01-02 03:04:05.007] [warn] LAND texture v7",
            ),
            framed("run-01", extra=[
                "[2026-01-02 03:04:05.009] [info] "
                '{"schema":7,"event":"land-texture-selection-v7-extra"}'
            ]),
            framed("run-01", extra=[
                "[2026-01-02 03:04:05.009] [info] "
                '{"schema":7,"event":"land-texture-observation-v7-extra"}'
            ]),
            framed("run-01").replace(b"\n", b"\v"),
            # A real gate cannot be reconstructed after a JSON record has
            # already appeared; this must remain a production refusal.
            framed("run-01").replace(
                (startup + "\n" + active.format(role="run-01") + "\n" + admitted + "\n").encode("ascii"),
                (json.dumps(terminal_for("run-01"), separators=(",", ":")) + "\n" +
                 startup + "\n" + active.format(role="run-01") + "\n" + admitted + "\n").encode("ascii"),
            ),
        ]
        for payload in invalid:
            with self.assertRaises(NORMALIZER.ContractError):
                NORMALIZER.detect_terminal(payload, "run-01")

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "framed.log"
            source.write_bytes(framed("run-02"))
            production = subprocess.run([
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--terminal", "--input", str(source), "--expected-run", "run-02",
                "--validate-only",
            ], capture_output=True, check=False)
            self.assertEqual(production.returncode, 0, production.stderr.decode())
            crlf_source = root / "framed-crlf.log"
            crlf_source.write_bytes(framed("run-02", line_ending="\r\n"))
            crlf_production = subprocess.run([
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--terminal", "--input", str(crlf_source), "--expected-run", "run-02",
                "--validate-only",
            ], capture_output=True, check=False)
            self.assertEqual(crlf_production.returncode, 0, crlf_production.stderr.decode())
            for suffix, payload in (
                ("lf-truncated", framed("run-02")[:-1]),
                ("crlf-truncated", framed("run-02", line_ending="\r\n")[:-1]),
                ("crlf-terminator-truncated", framed("run-02", line_ending="\r\n")[:-2]),
            ):
                truncated_source = root / f"{suffix}.log"
                truncated_source.write_bytes(payload)
                truncated_production = subprocess.run([
                    "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                    "--terminal", "--input", str(truncated_source), "--expected-run", "run-02",
                    "--validate-only",
                ], capture_output=True, check=False)
                self.assertEqual(truncated_production.returncode, 2, suffix)
            json_only = root / "json-only.log"
            json_only.write_bytes((json.dumps(terminal_for("run-02"), separators=(",", ":")) + "\n").encode("ascii"))
            refused = subprocess.run([
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--terminal", "--input", str(json_only), "--expected-run", "run-02",
                "--validate-only",
            ], capture_output=True, check=False)
            self.assertEqual(refused.returncode, 2)
            test_only = subprocess.run([
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--terminal", "--json-only-test", "--input", str(json_only),
                "--expected-run", "run-02", "--validate-only",
            ], capture_output=True, check=False)
            self.assertEqual(test_only.returncode, 0, test_only.stderr.decode())
            test_only_envelope = subprocess.run([
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--refusal-envelope", "--json-only-test", "--input", str(json_only),
                "--expected-run", "run-02", "--validate-only",
            ], capture_output=True, check=False)
            self.assertEqual(test_only_envelope.returncode, 2)
            self.assertNotIn("json-only-test", (ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh").read_text())
            self.assertNotIn("json-only-test", (ROOT / "scripts" / "observer-land-v7-finalization.sh").read_text())

    def test_normalizer_path_only_output_requires_explicit_test_mode(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            root.chmod(0o700)
            output = root / "LandTerminal.json"
            command = [
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v7.py"),
                "--publish-validated", "--output", str(output),
            ]
            refused = subprocess.run(
                command, input='{"test":1}\n', text=True,
                capture_output=True, check=False,
            )
            self.assertEqual(refused.returncode, 2)
            self.assertFalse(output.exists())
            accepted = subprocess.run(
                [*command, "--path-only-test"], input='{"test":1}\n', text=True,
                capture_output=True, check=False,
            )
            self.assertEqual(accepted.returncode, 0, accepted.stderr)
            self.assertEqual(output.read_bytes(), b'{"test":1}\n')
            output.unlink()
            directory_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                directory_info = os.fstat(directory_fd)
                descriptor_command = [
                    *command, "--directory-fd", str(directory_fd),
                    "--directory-device", str(directory_info.st_dev),
                    "--directory-inode", str(directory_info.st_ino),
                ]
                descriptor_accepted = subprocess.run(
                    descriptor_command, input='{"test":1}\n', text=True,
                    pass_fds=(directory_fd,), capture_output=True, check=False,
                )
                self.assertEqual(descriptor_accepted.returncode, 0, descriptor_accepted.stderr)
                self.assertEqual(output.read_bytes(), b'{"test":1}\n')
                output.unlink()
                descriptor_refused = subprocess.run(
                    [*command, "--directory-fd", str(directory_fd),
                     "--directory-device", str(directory_info.st_dev + 1),
                     "--directory-inode", str(directory_info.st_ino)],
                    input='{"test":1}\n', text=True, pass_fds=(directory_fd,),
                    capture_output=True, check=False,
                )
                self.assertEqual(descriptor_refused.returncode, 2)
                self.assertFalse(output.exists())
            finally:
                os.close(directory_fd)

    def test_content_refusal_is_terminal_and_strictly_diagnostic(self):
        terminal = identity(
            CONTRACT.TERMINAL_EVENT,
            failure=CONTRACT.CONTENT_FAILURES[1])
        terminal.update({
            "case_index": 2, "point_index": 2,
            "nested_pointer_relation": "other", "nested_id_relation": "zero-form-id",
            "nested_source_relation": "no-or-empty-source", "content_relation": "other-content",
        })
        payload = (json.dumps(terminal, separators=(",", ":")) + "\n").encode()
        result = NORMALIZER.normalize_refused_probe_log(payload, "run-01")
        self.assertEqual(result["failure"], CONTRACT.CONTENT_FAILURES[1])
        invalid_terminal = dict(terminal,
            failure=CONTRACT.CONTENT_FAILURES[2], content_relation="invalid-content")
        self.assertEqual(
            NORMALIZER.normalize_refused_probe_log(
                (json.dumps(invalid_terminal, separators=(",", ":")) + "\n").encode(), "run-01")["failure"],
            CONTRACT.CONTENT_FAILURES[2])
        malformed = dict(terminal, nested_pointer_relation="T0")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.normalize_refused_probe_log(
                (json.dumps(malformed, separators=(",", ":")) + "\n").encode(), "run-01")

    def test_runner_environment_and_offline_asset_staging_are_v7_bound(self):
        environment = RUNNER.environment_contract("run-01")
        self.assertEqual(environment["GRASS_ORACLE_MODE"], "land-texture-v7")
        self.assertEqual(environment["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE"], "121344")
        self.assertEqual(environment["GRASS_ORACLE_LAND_TEXTURE_PLUGIN"], CONTRACT.PLUGIN_NAME)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for directory in (root / "Data", root / "Data" / "SKSE", root / "Data" / "SKSE" / "Plugins"):
                directory.mkdir(mode=0o700)
            dll = root / "input.dll"
            dll.write_bytes(b"project-owned-test-input")
            dll.chmod(0o600)
            digest = hashlib.sha256(dll.read_bytes()).hexdigest()
            result = subprocess.run(
                ["python3", "-I", str(TOOLS / "run_land_texture_selection_v7.py"),
                 "--stage-only", "--destination", str(root), "--dll", str(dll), "--dll-sha256", digest],
                capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('"assets":{"K0"', result.stdout)
            self.assertEqual(
                RUNNER.validate_staged_assets(root / "Data")["K1"]["size"], 136)

    def test_real_child_environment_is_exact_contract_projection(self):
        expected = RUNNER.environment_contract("run-01")
        script = (ROOT / "scripts/run-oracle-land-texture-v7-isolated.sh").read_text()
        start = script.index("real_child_env=(env -i ") + len("real_child_env=(env -i ")
        end = script.index('"${land_contract_env[@]}"', start)
        literal_block = script[start:end]
        assignment_pattern = re.compile(
            r'\b([A-Za-z_][A-Za-z0-9_]*)=("[^"]*"|[^\s\\]+)'
        )
        assignments = {
            key: value[1:-1] if value.startswith('"') else value
            for key, value in assignment_pattern.findall(literal_block)
        }
        expected_literal = {
            "HOME": "$runtime_root_descriptor/home",
            "USER": "steamuser",
            "LOGNAME": "steamuser",
            "PATH": "/usr/bin:/bin",
            "LC_ALL": "C",
            "LANG": "C",
            "TERM": "dumb",
            "SHELL": "/bin/bash",
            "WINEPREFIX": "$runtime_root_descriptor/compatdata/pfx",
            "STEAM_COMPAT_DATA_PATH": "$runtime_root_descriptor/compatdata",
            "STEAM_COMPAT_CLIENT_INSTALL_PATH": "/var/home/luke/.local/share/Steam",
            "STEAM_COMPAT_APP_ID": "489830",
            "SteamAppId": "489830",
            "SteamGameId": "489830",
            "PROTON_LOG": "1",
            "PROTON_LOG_DIR": "$capture_directory_descriptor/proton-logs",
            "OGC_SELECTED_PROTON_SCRIPT": "$proton_bin",
            "OGC_SELECTED_PROTON_WINESERVER": "$wineserver_bin",
            "OGC_SELECTED_PROTON_WINE64": "$wine64_bin",
            "OGC_SELECTED_PROTON_NTDLL_UNIX": "$ntdll_unix_bin",
            "OGC_SELECTED_PROTON_NTDLL_WINDOWS": "$ntdll_windows_bin",
            "OGC_SELECTED_PROTON_PROFILE_ID": "ogc.selected-proton-10.0-5-input-v1",
            "OGC_SELECTED_PROTON_PROFILE_SHA256": (
                "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
            ),
        }
        self.assertEqual(assignments, expected_literal)
        self.assertIn('"${land_contract_env[@]}"', script)
        self.assertEqual(set(expected), {
            "GRASS_ORACLE_MODE",
            "GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256",
            "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID",
            "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256",
            "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE",
            "GRASS_ORACLE_LAND_TEXTURE_CONTRACT",
            "GRASS_ORACLE_LAND_TEXTURE_PLUGIN",
            "GRASS_ORACLE_LAND_TEXTURE_ROLE",
            "GRASS_ORACLE_LAND_TEXTURE_RUN_ID",
        })
        real_start = script.index("real_child_env=(env -i ")
        real_end = script.index("child_pid=$!", real_start)
        real_boundary = script[real_start:real_end]
        self.assertIn('cd "$overlay_root"', real_boundary)
        self.assertIn('>"$capture_directory_descriptor/gamescope.log"', real_boundary)
        self.assertNotIn('$runtime_root/', real_boundary)
        self.assertNotIn('$capture_directory/', real_boundary)
        for descriptor_path in (
            "$runtime_root_descriptor/home", "$runtime_root_descriptor/compatdata",
            "$runtime_root_descriptor/compatdata/pfx", "$capture_directory_descriptor/proton-logs",
            "$capture_directory_descriptor/gamescope.log",
        ):
            self.assertIn(descriptor_path, real_boundary)
        for key in expected:
            self.assertNotRegex(literal_block, rf"\b{re.escape(key)}=")
        output = subprocess.run(
            ["python3", "-I", str(TOOLS / "run_land_texture_selection_v7.py"),
             "--environment-contract", "--run-id", "run-01"],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(output.returncode, 0, output.stderr)
        projected = {}
        for line in output.stdout.splitlines():
            key, separator, value = line.partition("=")
            self.assertTrue(separator)
            self.assertNotIn(key, projected)
            projected[key] = value
        self.assertEqual(projected, expected)
        self.assertIn('"${land_contract_env[@]}"',
                      (ROOT / "scripts/run-oracle-land-texture-v7-isolated.sh").read_text())
        self.assertIn("GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID", output.stdout)
        for bad in (
            ("--environment-contract",),
            ("--environment-contract", "--run-id", "run-04"),
            ("--environment-contract", "--run-id", "run-01", "--preflight"),
        ):
            rejected = subprocess.run(
                ["python3", "-I", str(TOOLS / "run_land_texture_selection_v7.py"), *bad],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(rejected.returncode, 0, bad)

    def test_v7_xdg_projection_matches_frozen_v6_bounded_admission(self):
        v7 = (ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh").read_text()
        v6 = (ROOT / "scripts" / "run-oracle-land-texture-v6-isolated.sh").read_text()
        block = 'bounded_xdg_runtime_dir=""\n    if [[ -n "${XDG_RUNTIME_DIR:-}"'
        self.assertIn(block, v7)
        self.assertIn('[[ -z "${bounded_xdg_runtime_dir}" ]] || proton_env+=(XDG_RUNTIME_DIR="${bounded_xdg_runtime_dir}")', v7)
        self.assertIn('[[ -z "${bounded_xdg_runtime_dir}" ]] || real_child_env+=(XDG_RUNTIME_DIR="${bounded_xdg_runtime_dir}")', v7)
        self.assertIn('[[ -z "$bounded_xdg_runtime_dir" ]] || proton_env+=(XDG_RUNTIME_DIR="$bounded_xdg_runtime_dir")', v6)
        self.assertIn('realpath -e -- "${XDG_RUNTIME_DIR}"', v7)
        self.assertIn('$((8#${xdg_runtime_mode} & 18)) == 0', v7)

    def test_runner_failure_writer_is_terminal_first_and_privacy_bounded(self):
        writer = TOOLS / "write_land_texture_selection_v7_runner_outcome.py"
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary)
            capture.chmod(0o700)
            terminal = capture / "LandTerminal.json"
            envelope = capture / "LandEnvelope.json"
            result = subprocess.run([
                "python3", "-I", str(writer), "--terminal-output", str(terminal),
                "--envelope-output", str(envelope), "--role", "run-01", "--mode", "real",
                "--status", "malformed", "--failure", "native-log-missing",
                "--launch-stage", "post-cleanup", "--child-status", "failed",
                "--child-exit-status", "42", "--cleanup-status", "clean",
                "--retention-status", "retained-verified", "--finalizer-status", "malformed",
                "--survivor-count", "0", "--no-retry", "--path-only-test",
            ], capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 0, result.stderr)
            writer_source = writer.read_text(encoding="utf-8")
            self.assertLess(writer_source.index("_write(args.terminal_output"), writer_source.index("_write(args.envelope_output"))
            terminal_value = json.loads(terminal.read_text(encoding="ascii"))
            envelope_value = json.loads(envelope.read_text(encoding="ascii"))
            self.assertEqual(terminal_value["event"], "land-texture-selection-runner-terminal-v7")
            self.assertEqual(envelope_value["event"], "land-texture-selection-runner-envelope-v7")
            self.assertEqual(terminal_value["observation_count"], 0)
            self.assertFalse(terminal_value["native_execution"])
            self.assertFalse(terminal_value["retry_performed"])
            for value in (terminal_value, envelope_value):
                self.assertNotIn("raw_log", value)
                self.assertNotIn("path", value)
                self.assertNotIn("command", value)
                self.assertEqual(stat.S_IMODE((terminal if value is terminal_value else envelope).stat().st_mode), 0o600)

            for index, (failure, cleanup, survivor) in enumerate((
                    ("cleanup-failed", "failed", 0),
                    ("survivors-present", "clean", 2))):
                case = capture / f"case-{index}"
                case.mkdir(mode=0o700)
                result = subprocess.run([
                    "python3", "-I", str(writer), "--terminal-output", str(case / "LandTerminal.json"),
                    "--envelope-output", str(case / "LandEnvelope.json"), "--role", "run-01",
                    "--mode", "fake", "--status", "malformed", "--failure", failure,
                    "--launch-stage", "post-cleanup", "--child-status", "failed",
                    "--child-exit-status", "124", "--cleanup-status", cleanup,
                    "--retention-status", "failed", "--finalizer-status", "malformed",
                    "--survivor-count", str(survivor), "--no-retry", "--path-only-test",
                ], capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, 0, result.stderr)
                outcome = json.loads((case / "LandTerminal.json").read_text())
                self.assertEqual(outcome["failure"], failure)
                self.assertEqual(outcome["cleanup_status"], cleanup)
                self.assertEqual(outcome["survivor_count"], survivor)

            signal_case = capture / "signal-status"
            signal_case.mkdir(mode=0o700)
            signal_result = subprocess.run([
                "python3", "-I", str(writer), "--terminal-output", str(signal_case / "LandTerminal.json"),
                "--envelope-output", str(signal_case / "LandEnvelope.json"), "--role", "run-01",
                "--mode", "real", "--status", "malformed", "--failure", "child-timeout-before-native-log",
                "--launch-stage", "child-wait", "--child-status", "failed", "--child-exit-status", "143",
                "--cleanup-status", "clean", "--retention-status", "retained-verified",
                "--finalizer-status", "malformed", "--survivor-count", "0", "--no-retry", "--path-only-test",
            ], capture_output=True, text=True, check=False)
            self.assertEqual(signal_result.returncode, 0, signal_result.stderr)
            self.assertEqual(json.loads((signal_case / "LandTerminal.json").read_text())["child_exit_status"], 143)

    def test_real_equivalent_reap_replaces_stale_status_and_fails_closed(self):
        runner = (ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh").read_text()
        self.assertIn("unset OBSERVER_WAIT_STATUS", runner)
        self.assertIn('observer_reap_child_if_safe "$child_pid" "$launcher_starttime"', runner)
        self.assertIn('child_status_observed=1', runner)
        self.assertIn('child_exit_status="null"', runner)
        self.assertNotIn('&& "${OBSERVER_WAIT_STATUS:-}" =~ ^[0-9]+$ ]]; then\n    child_exit_status="${OBSERVER_WAIT_STATUS}"', runner)

        lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
        # The real equivalent needs the authenticated starttime, while the
        # second call deliberately supplies an impossible identity.  Keep the
        # two cases explicit to ensure the stale pre-seed is exercised.
        probe = f"""
source {shlex.quote(str(lifecycle))}
run_case() {{
    local wrong="$1" child start
    OBSERVER_WAIT_STATUS=0
    (sleep 0.05; exit 42) &
    child=$!
    start=""
    for _ in $(seq 1 20); do
        start="$(observer_process_starttime "$child" || true)"
        [[ "$start" =~ ^[0-9]+$ ]] && break
        sleep 0.005
    done
    [[ "$wrong" == use-start ]] && wrong="$start"
    [[ "$wrong" == unavailable ]] && wrong=""
    for _ in $(seq 1 100); do
        if observer_child_reaped_or_gone "$child"; then
            if [[ "$wrong" =~ ^[0-9]+$ ]] && observer_reap_child_if_safe "$child" "$wrong" &&
               [[ "${{OBSERVER_WAIT_STATUS:-}}" =~ ^[0-9]+$ ]]; then
                printf '%s\\n' "$OBSERVER_WAIT_STATUS"
                return 0
            fi
            wait "$child" >/dev/null 2>&1 || true
            printf 'null\\n'
            return 0
        fi
        sleep 0.01
    done
    wait "$child" >/dev/null 2>&1 || true
    printf 'null\\n'
}}
run_case use-start
run_case unavailable
"""
        observed = subprocess.run(["bash", "-c", probe], capture_output=True, text=True, check=False)
        self.assertEqual(observed.returncode, 0, observed.stderr)
        self.assertEqual(observed.stdout.splitlines(), ["42", "null"])

        writer = TOOLS / "write_land_texture_selection_v7_runner_outcome.py"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for index, status in enumerate(observed.stdout.splitlines()):
                case = root / f"case-{index}"
                case.mkdir(mode=0o700)
                result = subprocess.run([
                    "python3", "-I", str(writer), "--terminal-output", str(case / "LandTerminal.json"),
                    "--envelope-output", str(case / "LandEnvelope.json"), "--role", "run-01",
                    "--mode", "real", "--status", "malformed", "--failure", "native-log-missing",
                    "--launch-stage", "post-cleanup", "--child-status", "failed",
                    "--child-exit-status", status, "--cleanup-status", "clean",
                    "--retention-status", "retained-verified", "--finalizer-status", "malformed",
                    "--survivor-count", "0", "--no-retry", "--path-only-test",
                ], capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, 0, result.stderr)
                terminal = json.loads((case / "LandTerminal.json").read_text())
                self.assertEqual(terminal["child_exit_status"], None if status == "null" else 42)
                self.assertFalse(terminal["retry_performed"])
    def test_overlay_rejects_detached_data_and_stale_plugins(self):
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        token = f"overlay-{os.getpid()}"
        capture = ROOT / "captures/private" / f"land-v7-run-01-{token}"
        runtime = ROOT / "runtime/private" / f"land-v7-run-01-{token}"
        source_exe = ROOT / "Skyrim Special Edition/SkyrimSE.exe"
        source_loader = ROOT / "Skyrim Special Edition/skse64_loader.exe"
        source_identity_before = tuple(
            (path, path.stat().st_dev, path.stat().st_ino, path.stat().st_size,
             path.stat().st_mtime_ns, hashlib.sha256(path.read_bytes()).hexdigest())
            for path in (source_exe, source_loader)
        )
        try:
            result = subprocess.run(
                [str(script), "run-01", str(capture), "--launch", "--fake-child", "complete",
                 "--runtime-root", str(runtime)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            activation = runtime / "compatdata/pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
            validate_args = [
                "python3", "-I", str(TOOLS / "stage_land_texture_selection_v7_overlay.py"),
                "--validate", "--runtime-root", str(runtime),
                "--game-root", str(ROOT / "Skyrim Special Edition"),
                "--fixture-sha256", CONTRACT.ARTIFACT_SHA256,
                "--dll-sha256", "e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360",
                "--address-library-sha256", "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452",
                "--game-exe-sha256", RUNNER.EXPECTED_EXE_SHA256,
                "--skse-loader-sha256", RUNNER.EXPECTED_LOADER_SHA256,
                "--activation-file", str(activation),
            ]
            self.assertEqual(subprocess.run(validate_args, capture_output=True, text=True).returncode, 0)
            # Exercise the same descriptor-rooted command composition used by
            # the real launch-surface admission.  The shell's fake branch
            # intentionally skips the real-only dependency gate, so this
            # direct CLI call proves the descriptor prefix and activation
            # pair reaches the actual validator without a runtime process.
            descriptor_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
            try:
                descriptor_root = Path(f"/proc/{os.getpid()}/fd/{descriptor_fd}")
                runner_validate_args = [
                    "python3", "-I", str(TOOLS / "run_land_texture_selection_v7.py"),
                    "--validate-staged-overlay",
                    "--overlay", str(descriptor_root / "game-overlay"),
                    "--game-root", str(ROOT / "Skyrim Special Edition"),
                    "--prefix", str(descriptor_root / "compatdata/pfx"),
                    "--activation-file", str(descriptor_root / "compatdata/pfx" / RUNNER.ACTIVATION_RELATIVE),
                    "--staged-game-exe-sha256", RUNNER.EXPECTED_EXE_SHA256,
                    "--staged-loader-sha256", RUNNER.EXPECTED_LOADER_SHA256,
                    "--staged-plugin-sha256", CONTRACT.ARTIFACT_SHA256,
                    "--staged-dll-sha256", "e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360",
                    "--staged-address-library-sha256", "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452",
                    "--profile-attestor", str(TOOLS / "attest_selected_proton_profile.py"),
                    "--profile-attestor-sha256", "d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd",
                    "--headless-launcher", str(ROOT / "scripts/launch-headless-fixture.sh"),
                    "--headless-launcher-sha256", "560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075",
                    "--gamescope", "/usr/bin/gamescope",
                    "--gamescope-sha256", "b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082",
                ]
                descriptor_result = subprocess.run(
                    runner_validate_args, capture_output=True, text=True, check=False,
                )
                self.assertEqual(descriptor_result.returncode, 0, descriptor_result.stderr)
                self.assertIn("staged-launch-surface-ready-no-launch", descriptor_result.stdout)
                duplicate_fd = os.dup(descriptor_fd)
                try:
                    def altered(**values: str) -> list[str]:
                        candidate = list(runner_validate_args)
                        for option, value in values.items():
                            index = candidate.index(option)
                            candidate[index + 1] = value
                        return candidate

                    descriptor_other_pid = Path(
                        f"/proc/{os.getppid()}/fd/{descriptor_fd}"
                    )
                    descriptor_other_fd = Path(
                        f"/proc/{os.getpid()}/fd/{duplicate_fd}"
                    )
                    invalid_commands = (
                        # An alternate process anchor cannot silently become
                        # the authenticated overlay namespace.
                        altered(
                            **{
                                "--overlay": str(descriptor_other_pid / "game-overlay"),
                                "--prefix": str(descriptor_other_pid / "compatdata/pfx"),
                                "--activation-file": str(descriptor_other_pid / "compatdata/pfx" / RUNNER.ACTIVATION_RELATIVE),
                            }
                        ),
                        # Prefix and activation must carry one exact FD anchor.
                        altered(
                            **{
                                "--activation-file": str(descriptor_other_fd / "compatdata/pfx" / RUNNER.ACTIVATION_RELATIVE),
                            }
                        ),
                        altered(**{"--activation-file": str(activation)}),
                        altered(
                            **{
                                "--activation-file": str(descriptor_root / "compatdata/other" / RUNNER.ACTIVATION_RELATIVE),
                            }
                        ),
                        altered(
                            **{
                                "--activation-file": str(descriptor_root / "compatdata/pfx/../pfx" / RUNNER.ACTIVATION_RELATIVE),
                            }
                        ),
                        altered(
                            **{
                                "--activation-file": str(descriptor_root / "compatdata/pfx" / "Wrong.txt"),
                            }
                        ),
                    )
                    for invalid_command in invalid_commands:
                        invalid_result = subprocess.run(
                            invalid_command, capture_output=True, text=True, check=False,
                        )
                        self.assertEqual(invalid_result.returncode, 2, invalid_result.stderr)

                    original_activation = activation.read_bytes()
                    symlink_target = runtime / "replacement-target"
                    symlink_target.write_bytes(original_activation)
                    activation.unlink()
                    activation.symlink_to(symlink_target)
                    symlink_result = subprocess.run(
                        runner_validate_args, capture_output=True, text=True, check=False,
                    )
                    self.assertEqual(symlink_result.returncode, 2, symlink_result.stderr)
                    activation.unlink()
                    activation.write_bytes(b"*Skyrim.esm\n")
                    activation.chmod(0o600)
                    replacement_result = subprocess.run(
                        runner_validate_args, capture_output=True, text=True, check=False,
                    )
                    self.assertEqual(replacement_result.returncode, 2, replacement_result.stderr)
                    activation.write_bytes(original_activation)
                    activation.chmod(0o600)
                finally:
                    os.close(duplicate_fd)
            finally:
                os.close(descriptor_fd)
            # Hash equality alone is not enough for a retained launch surface:
            # the synthetic DDS and staged DLL must remain exact owner-only
            # files at every checkpoint.
            asset = runtime / "game-overlay/Data/textures/ogc/land_v7_k0.dds"
            asset.chmod(0o644)
            self.assertEqual(subprocess.run(validate_args, capture_output=True, text=True).returncode, 2)
            asset.chmod(0o600)
            staged_dll = runtime / "game-overlay/Data/SKSE/Plugins/GrassOracle.dll"
            staged_dll.chmod(0o644)
            self.assertEqual(subprocess.run(validate_args, capture_output=True, text=True).returncode, 2)
            staged_dll.chmod(0o600)
            (runtime / "Data").mkdir(mode=0o700)
            detached = subprocess.run(validate_args, capture_output=True, text=True, check=False)
            self.assertEqual(detached.returncode, 2)
            (runtime / "Data").rmdir()
            activation.write_text("*Skyrim.esm\n", encoding="ascii")
            stale = subprocess.run(validate_args, capture_output=True, text=True, check=False)
            self.assertEqual(stale.returncode, 2)
            source_identity_after = tuple(
                (path, path.stat().st_dev, path.stat().st_ino, path.stat().st_size,
                 path.stat().st_mtime_ns, hashlib.sha256(path.read_bytes()).hexdigest())
                for path in (source_exe, source_loader)
            )
            self.assertEqual(source_identity_after, source_identity_before)
        finally:
            for path in (capture, runtime):
                if path.is_symlink() or path.is_file():
                    path.unlink(missing_ok=True)
                elif path.exists():
                    shutil.rmtree(path)

    def test_descriptor_activation_containment_uses_exact_lexical_anchor(self):
        """The real validator accepts only one held /proc FD namespace."""
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            prefix = root / "compatdata" / "pfx"
            activation = prefix / RUNNER.ACTIVATION_RELATIVE
            activation.parent.mkdir(mode=0o700, parents=True)
            activation.write_bytes(RUNNER.activation_contents())
            activation.chmod(0o600)
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            duplicate_fd = os.dup(fd)
            try:
                descriptor_root = Path(f"/proc/{os.getpid()}/fd/{fd}")
                descriptor_prefix = descriptor_root / "compatdata" / "pfx"
                descriptor_activation = descriptor_prefix / RUNNER.ACTIVATION_RELATIVE
                self.assertEqual(
                    RUNNER._activation_relative(descriptor_prefix, descriptor_activation),
                    RUNNER.ACTIVATION_RELATIVE,
                )
                invalid = (
                    Path(f"/proc/self/fd/{fd}") / "compatdata" / "pfx" / RUNNER.ACTIVATION_RELATIVE,
                    Path(f"/proc/{os.getpid()}/fd/{duplicate_fd}") / "compatdata" / "pfx" / RUNNER.ACTIVATION_RELATIVE,
                    prefix / RUNNER.ACTIVATION_RELATIVE,
                    descriptor_root / "compatdata" / "other" / RUNNER.ACTIVATION_RELATIVE,
                    descriptor_prefix / ".." / "pfx" / RUNNER.ACTIVATION_RELATIVE,
                    descriptor_prefix / "drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Wrong.txt",
                    Path(str(descriptor_activation) + "\x00"),
                )
                for candidate in invalid:
                    with self.assertRaises(RUNNER.ContractError):
                        RUNNER._activation_relative(descriptor_prefix, candidate)
                activation.unlink()
                activation.symlink_to(root / "not-activation")
                with self.assertRaises(RUNNER.ContractError):
                    RUNNER._activation_relative(descriptor_prefix, descriptor_activation)
            finally:
                os.close(duplicate_fd)
                os.close(fd)

    def test_v7_setup_only_telemetry_uses_held_capture_descriptor(self):
        """Exercise the v6 writer bridge with the exact v7 capture aliases."""

        shell = (ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh").read_text()
        self.assertIn('capture_directory_fd="$capture_fd"', shell)
        self.assertIn('capture_directory_device="$(stat -Lc \'%d\' "/proc/self/fd/$opened_capture_fd")"', shell)
        self.assertIn('capture_directory_inode="$(stat -Lc \'%i\' "/proc/self/fd/$opened_capture_fd")"', shell)
        helper = ROOT / "scripts" / "observer-collision-prelaunch-setup.sh"
        lifecycle = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
        writer = ROOT / "tools" / "write_collision_prelaunch_setup.py"
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary) / "capture"
            capture.mkdir(mode=0o700)
            capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
            info = os.fstat(capture_fd)

            def invoke(fd_value: str, device_value: str, inode_value: str):
                script = "\n".join((
                    "set -u",
                    f"source {shlex.quote(str(ROOT / 'scripts' / 'observer-process-lifecycle.sh'))}",
                    f"source {shlex.quote(str(lifecycle))}",
                    f"source {shlex.quote(str(helper))}",
                    "trap - EXIT INT TERM",
                    f"project_root={shlex.quote(str(ROOT))}",
                    f"prelaunch_setup_writer={shlex.quote(str(writer))}",
                    f"prelaunch_setup_writer_sha256={hashlib.sha256(writer.read_bytes()).hexdigest()}",
                    f"capture_directory_fd={fd_value}",
                    f"capture_directory_device={device_value}",
                    f"capture_directory_inode={inode_value}",
                    'OBSERVER_SENSITIVE_FDS="$capture_directory_fd"',
                    "export OBSERVER_SENSITIVE_FDS",
                    "observer_collision_prelaunch_success registry-readback setup-only-complete",
                ))
                return subprocess.run(
                    ["bash", "-c", script],
                    pass_fds=(capture_fd,), capture_output=True, text=True, check=False,
                )

            try:
                accepted = invoke(str(capture_fd), str(info.st_dev), str(info.st_ino))
                self.assertEqual(accepted.returncode, 0, accepted.stderr)
                # The writer's public name is intentionally asserted rather
                # than derived from a pathname supplied to the shell bridge.
                setup = capture / "PrelaunchSetup.json"
                self.assertTrue(setup.is_file())
                self.assertEqual(json.loads(setup.read_text(encoding="ascii"))["reason"], "setup-only-complete")
                setup.unlink()
                for bad_fd, bad_device, bad_inode in (
                    ("", str(info.st_dev), str(info.st_ino)),
                    (str(capture_fd), str(info.st_dev + 1), str(info.st_ino)),
                    (str(capture_fd), str(info.st_dev), str(info.st_ino + 1)),
                ):
                    rejected = invoke(bad_fd, bad_device, bad_inode)
                    self.assertNotEqual(rejected.returncode, 0, rejected.stderr)
                    self.assertFalse(setup.exists())
            finally:
                os.close(capture_fd)

    def test_role_bound_roots_and_creation_replacement_refuse_before_stage(self):
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        helper_source = (TOOLS / "hold_land_texture_root.py").read_text(encoding="utf-8")
        self.assertIn("os.mkdir(args.leaf, mode=0o700, dir_fd=args.parent_fd)", helper_source)
        self.assertIn("os.O_NOFOLLOW", helper_source)
        self.assertIn("follow_symlinks=False", helper_source)
        runtime_private = ROOT / "runtime" / "private"
        captures_private = ROOT / "captures" / "private"
        token = f"role-{os.getpid()}"
        cases = [
            ("run-01", "run-02", "cross-role-capture"),
            ("run-02", "run-01", "cross-role-runtime"),
        ]
        leftovers: list[Path] = []
        try:
            for runtime_role, capture_role, label in cases:
                runtime = runtime_private / f"land-v7-{runtime_role}-{token}-{label}"
                capture = captures_private / f"land-v7-{capture_role}-{token}-{label}"
                leftovers.extend((runtime, capture))
                result = subprocess.run(
                    [str(script), "run-02", str(capture), "--launch", "--fake-child", "complete",
                     "--runtime-root", str(runtime)], capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, 2, (label, result.stderr))
                self.assertFalse(runtime.exists())
                self.assertFalse(capture.exists())

            for name in (f"land-v7-{token}-generic", f"land-v7-run-02-",
                         f"land-v7-run-02-{token}-ümlaut"):
                runtime = runtime_private / name
                capture = captures_private / name
                leftovers.extend((runtime, capture))
                result = subprocess.run(
                    [str(script), "run-02", str(capture), "--launch", "--fake-child", "complete",
                     "--runtime-root", str(runtime)], capture_output=True, text=True, check=False)
                self.assertEqual(result.returncode, 2, (name, result.stderr))
                self.assertFalse(runtime.exists())
                self.assertFalse(capture.exists())

            nested_runtime = runtime_private / f"land-v7-run-02-{token}-nested" / "child"
            nested_capture = captures_private / f"land-v7-run-02-{token}-nested" / "child"
            result = subprocess.run(
                [str(script), "run-02", str(nested_capture), "--launch", "--fake-child", "complete",
                 "--runtime-root", str(nested_runtime)], capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 2, result.stderr)
            self.assertFalse(nested_runtime.parent.exists())
            self.assertFalse(nested_capture.parent.exists())

            runtime = runtime_private / f"land-v7-run-02-{token}-mismatch-runtime"
            capture = captures_private / f"land-v7-run-02-{token}-mismatch-capture"
            leftovers.extend((runtime, capture))
            result = subprocess.run(
                [str(script), "run-02", str(capture), "--launch", "--fake-child", "complete",
                 "--runtime-root", str(runtime)], capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 2, result.stderr)
            self.assertFalse(runtime.exists())
            self.assertFalse(capture.exists())

            for replaced in ("runtime", "capture"):
                basename = f"land-v7-run-02-{token}-replacement-{replaced}"
                runtime = runtime_private / basename
                capture = captures_private / basename
                original_runtime = runtime.with_name(runtime.name + ".created-original")
                original_capture = capture.with_name(capture.name + ".created-original")
                leftovers.extend((runtime, capture, original_runtime, original_capture))
                result = subprocess.run(
                    [str(script), "run-02", str(capture), "--launch", "--fake-child", "complete",
                     "--test-root-replacement", replaced, "--runtime-root", str(runtime)],
                    capture_output=True, text=True, check=False)
                self.assertNotEqual(result.returncode, 0, (replaced, result.stderr))
                self.assertFalse((runtime / "game-overlay").exists())
                self.assertFalse((capture / "LandTerminal.json").exists())
                original = original_runtime if replaced == "runtime" else original_capture
                self.assertTrue(original.is_dir(), (replaced, result.stderr))
        finally:
            for path in reversed(leftovers):
                if path.is_symlink() or path.is_file():
                    path.unlink(missing_ok=True)
                elif path.exists():
                    shutil.rmtree(path)

    def test_descriptor_bound_shell_swap_hooks_never_rebind_public_roots(self):
        """Every post-auth test swap fails closed against the held descriptor."""
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        runtime_private = ROOT / "runtime" / "private"
        captures_private = ROOT / "captures" / "private"
        token = f"descriptor-swap-{os.getpid()}"
        roots: list[Path] = []
        try:
            for ordinal, hook in enumerate((
                "runtime-staging", "capture-staging", "runtime-child",
                "capture-child", "capture-publication",
            )):
                basename = f"land-v7-run-02-{token}-{ordinal}-{hook}"
                runtime = runtime_private / basename
                capture = captures_private / basename
                roots.extend((runtime, capture, runtime.with_name(runtime.name + ".post-auth-original"),
                              capture.with_name(capture.name + ".post-auth-original")))
                result = subprocess.run(
                    [str(script), "run-02", str(capture), "--launch", "--fake-child", "complete",
                     "--test-root-swap", hook, "--runtime-root", str(runtime)],
                    capture_output=True, text=True, check=False,
                )
                self.assertNotEqual(result.returncode, 0, (hook, result.stderr))
                # The public leaf is a newly-created replacement. It must not
                # receive terminal/lifecycle publication (nor be used as a
                # child output redirect); the held original is retained only
                # for this owned, process-free test.
                self.assertFalse((capture / "LandTerminal.json").exists(), hook)
                self.assertFalse((capture / "LandLifecycle.json").exists(), hook)
                self.assertTrue(
                    (runtime.with_name(runtime.name + ".post-auth-original")).is_dir()
                    or (capture.with_name(capture.name + ".post-auth-original")).is_dir(),
                    (hook, result.stderr),
                )
                # A swap before the child boundary must leave no raw output
                # in the replacement. The publication-window case may have
                # written raw output to the retained descriptor target, but
                # still cannot redirect evidence to the replacement.
                self.assertFalse((capture / "GrassOracle.raw.log").exists(), hook)
        finally:
            for path in reversed(roots):
                if path.is_symlink() or path.is_file():
                    path.unlink(missing_ok=True)
                elif path.exists():
                    shutil.rmtree(path)

    def test_descriptor_bound_publishers_reject_mismatch_and_leaf_swaps(self):
        outcome = TOOLS / "write_land_texture_selection_v7_runner_outcome.py"
        lifecycle = TOOLS / "write_land_texture_selection_v7_lifecycle.py"

        def outcome_args(writer: Path, capture: Path, terminal: Path, envelope: Path,
                         fd: int, device: int, inode: int) -> list[str]:
            return ["python3", "-I", str(writer), "--terminal-output", str(terminal),
                    "--envelope-output", str(envelope), "--directory-fd", str(fd),
                    "--directory-device", str(device), "--directory-inode", str(inode),
                    "--role", "run-01", "--mode", "real", "--status", "malformed",
                    "--failure", "native-log-missing", "--launch-stage", "post-cleanup",
                    "--child-status", "failed", "--child-exit-status", "42",
                    "--cleanup-status", "clean", "--retention-status", "retained-verified",
                    "--finalizer-status", "malformed", "--survivor-count", "0", "--no-retry"]

        def lifecycle_args(capture: Path, output: Path, fd: int, device: int, inode: int) -> list[str]:
            return ["python3", "-I", str(lifecycle), "--output", str(output),
                    "--directory-fd", str(fd), "--directory-device", str(device),
                    "--directory-inode", str(inode), "--role", "run-01", "--mode", "real",
                    "--terminal-status", "invalid", "--child-status", "failed",
                    "--cleanup-status", "clean", "--retention-status", "retained-verified",
                    "--finalizer-status", "malformed", "--assets-generation-verified",
                    "--assets-staged-verified", "--assets-prelaunch-verified",
                    "--assets-after-child-verified", "--assets-after-cleanup-verified",
                    "--roots-fresh", "--survivor-count", "0", "--status", "failed",
                    "--launch-stage", "post-cleanup", "--child-exit-status", "42", "--no-retry"]

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            capture = root / "capture"
            capture.mkdir(mode=0o700)
            fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
            info = os.fstat(fd)
            try:
                terminal = capture / "LandTerminal.json"
                envelope = capture / "LandEnvelope.json"
                accepted = subprocess.run(
                    outcome_args(outcome, capture, terminal, envelope, fd, info.st_dev, info.st_ino),
                    pass_fds=(fd,), capture_output=True, text=True, check=False)
                self.assertEqual(accepted.returncode, 0, accepted.stderr)
                self.assertTrue(terminal.is_file() and envelope.is_file())

                # O_EXCL preserves terminal-first durability and refuses an
                # existing terminal instead of overwriting it.
                collision = root / "collision"
                collision.mkdir(mode=0o700)
                collision_fd = os.open(collision, os.O_RDONLY | os.O_DIRECTORY)
                collision_info = os.fstat(collision_fd)
                try:
                    (collision / "LandTerminal.json").write_bytes(b"sentinel")
                    refused = subprocess.run(
                        outcome_args(outcome, collision, collision / "LandTerminal.json",
                                     collision / "LandEnvelope.json", collision_fd,
                                     collision_info.st_dev, collision_info.st_ino),
                        pass_fds=(collision_fd,), capture_output=True, text=True, check=False)
                    self.assertNotEqual(refused.returncode, 0)
                    self.assertEqual((collision / "LandTerminal.json").read_bytes(), b"sentinel")
                    self.assertFalse((collision / "LandEnvelope.json").exists())
                finally:
                    os.close(collision_fd)

                for bad_device, bad_inode in ((info.st_dev + 1, info.st_ino),
                                                (info.st_dev, info.st_ino + 1)):
                    bad = root / f"bad-{bad_device}-{bad_inode}"
                    bad.mkdir(mode=0o700)
                    bad_fd = os.open(bad, os.O_RDONLY | os.O_DIRECTORY)
                    try:
                        bad_info = os.fstat(bad_fd)
                        refused = subprocess.run(
                            outcome_args(outcome, bad, bad / "LandTerminal.json",
                                         bad / "LandEnvelope.json", bad_fd,
                                         bad_device, bad_inode),
                            pass_fds=(bad_fd,), capture_output=True, text=True, check=False)
                        self.assertNotEqual(refused.returncode, 0)
                        self.assertFalse((bad / "LandTerminal.json").exists())
                    finally:
                        os.close(bad_fd)

                wrong_mode = root / "wrong-mode"
                wrong_mode.mkdir(mode=0o755)
                wrong_mode_fd = os.open(wrong_mode, os.O_RDONLY | os.O_DIRECTORY)
                wrong_mode_info = os.fstat(wrong_mode_fd)
                try:
                    refused = subprocess.run(
                        outcome_args(outcome, wrong_mode,
                                     wrong_mode / "LandTerminal.json",
                                     wrong_mode / "LandEnvelope.json", wrong_mode_fd,
                                     wrong_mode_info.st_dev, wrong_mode_info.st_ino),
                        pass_fds=(wrong_mode_fd,), capture_output=True, text=True, check=False)
                    self.assertNotEqual(refused.returncode, 0)
                    self.assertFalse((wrong_mode / "LandTerminal.json").exists())
                finally:
                    os.close(wrong_mode_fd)

                replacement = root / "replacement"
                replacement.mkdir(mode=0o700)
                replacement_fd = os.open(replacement, os.O_RDONLY | os.O_DIRECTORY)
                replacement_info = os.fstat(replacement_fd)
                try:
                    held = root / "held"
                    held.mkdir(mode=0o700)
                    held_fd = os.open(held, os.O_RDONLY | os.O_DIRECTORY)
                    held_info = os.fstat(held_fd)
                    held.rename(root / "held-original")
                    (root / "held").symlink_to(replacement, target_is_directory=True)
                    swapped = subprocess.run(
                        outcome_args(outcome, root / "held", root / "held" / "LandTerminal.json",
                                     root / "held" / "LandEnvelope.json", held_fd,
                                     held_info.st_dev, held_info.st_ino),
                        pass_fds=(held_fd,), capture_output=True, text=True, check=False)
                    self.assertNotEqual(swapped.returncode, 0)
                    self.assertFalse((replacement / "LandTerminal.json").exists())
                    self.assertFalse((root / "held-original" / "LandTerminal.json").exists())
                    os.close(held_fd)
                finally:
                    os.close(replacement_fd)

                lifecycle_capture = root / "lifecycle"
                lifecycle_capture.mkdir(mode=0o700)
                lifecycle_fd = os.open(lifecycle_capture, os.O_RDONLY | os.O_DIRECTORY)
                lifecycle_info = os.fstat(lifecycle_fd)
                try:
                    published = subprocess.run(
                        lifecycle_args(lifecycle_capture, lifecycle_capture / "LandLifecycle.json",
                                       lifecycle_fd, lifecycle_info.st_dev, lifecycle_info.st_ino),
                        pass_fds=(lifecycle_fd,), capture_output=True, text=True, check=False)
                    self.assertEqual(published.returncode, 0, published.stderr)
                    self.assertTrue((lifecycle_capture / "LandLifecycle.json").is_file())
                finally:
                    os.close(lifecycle_fd)

                # Deterministically replace the pathname after the
                # descriptor-relative write but before the post-write lstat.
                # The held original may contain the first file, but the
                # replacement must never receive publication.
                outcome_module = load("land_v7_outcome_writer_post_swap", outcome)
                post_capture = root / "post-outcome"
                post_capture.mkdir(mode=0o700)
                post_fd = os.open(post_capture, os.O_RDONLY | os.O_DIRECTORY)
                post_info = os.fstat(post_fd)
                post_original = root / "post-outcome-original"
                try:
                    real_fsync = outcome_module.os.fsync

                    def replace_after_write(fd_value):
                        real_fsync(fd_value)
                        if post_capture.exists():
                            post_capture.rename(post_original)
                            post_capture.mkdir(mode=0o700)

                    outcome_module.os.fsync = replace_after_write
                    with self.assertRaises(SystemExit):
                        outcome_module._write(
                            post_capture / "LandTerminal.json", b"{}\n", post_fd,
                            post_info.st_dev, post_info.st_ino)
                    self.assertFalse((post_capture / "LandTerminal.json").exists())
                    self.assertTrue((post_original / "LandTerminal.json").is_file())
                finally:
                    outcome_module.os.fsync = real_fsync
                    os.close(post_fd)

                lifecycle_module = load("land_v7_lifecycle_writer_post_swap", lifecycle)
                lifecycle_capture = root / "post-lifecycle"
                lifecycle_capture.mkdir(mode=0o700)
                lifecycle_fd = os.open(lifecycle_capture, os.O_RDONLY | os.O_DIRECTORY)
                lifecycle_info = os.fstat(lifecycle_fd)
                lifecycle_original = root / "post-lifecycle-original"
                try:
                    real_fsync = lifecycle_module.os.fsync

                    def replace_lifecycle_after_write(fd_value):
                        real_fsync(fd_value)
                        if lifecycle_capture.exists():
                            lifecycle_capture.rename(lifecycle_original)
                            lifecycle_capture.mkdir(mode=0o700)

                    lifecycle_module.os.fsync = replace_lifecycle_after_write
                    with self.assertRaises(SystemExit):
                        lifecycle_module._write(
                            lifecycle_capture / "LandLifecycle.json", b"{}\n", lifecycle_fd,
                            lifecycle_info.st_dev, lifecycle_info.st_ino,
                            path_only_test=False)
                    self.assertFalse((lifecycle_capture / "LandLifecycle.json").exists())
                    self.assertTrue((lifecycle_original / "LandLifecycle.json").is_file())
                finally:
                    lifecycle_module.os.fsync = real_fsync
                    os.close(lifecycle_fd)

                normalizer_capture = root / "post-normalizer"
                normalizer_capture.mkdir(mode=0o700)
                normalizer_fd = os.open(normalizer_capture, os.O_RDONLY | os.O_DIRECTORY)
                normalizer_info = os.fstat(normalizer_fd)
                normalizer_original = root / "post-normalizer-original"
                try:
                    real_fsync = NORMALIZER.os.fsync

                    def replace_normalizer_after_write(fd_value):
                        real_fsync(fd_value)
                        if normalizer_capture.exists():
                            normalizer_capture.rename(normalizer_original)
                            normalizer_capture.mkdir(mode=0o700)

                    NORMALIZER.os.fsync = replace_normalizer_after_write
                    with self.assertRaises(NORMALIZER.ContractError):
                        NORMALIZER.write_exclusive(
                            normalizer_capture / "LandTerminal.json", b'{"test":1}\n',
                            normalizer_fd, normalizer_info.st_dev, normalizer_info.st_ino)
                    self.assertFalse((normalizer_capture / "LandTerminal.json").exists())
                    self.assertTrue((normalizer_original / "LandTerminal.json").is_file())
                finally:
                    NORMALIZER.os.fsync = real_fsync
                    os.close(normalizer_fd)
            finally:
                os.close(fd)

    def test_shell_fault_injection_keeps_terminal_first_and_never_retries(self):
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        token = f"fault-{os.getpid()}"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            failing = root / "failing_writer.py"
            failing.write_text("raise SystemExit(91)\n", encoding="ascii")
            failing.chmod(0o700)
            cases: list[tuple[str, str]] = []
            for index, option in enumerate(("--test-outcome-writer", "--test-lifecycle-writer")):
                basename = f"land-v7-run-02-{token}-failure-{index}"
                capture = ROOT / "captures" / "private" / basename
                runtime = ROOT / "runtime" / "private" / basename
                cases.append((str(capture), str(runtime)))
                try:
                    result = subprocess.run(
                        [str(script), "run-02", str(capture), "--launch", "--fake-child", "exit-before-log",
                         option, str(failing), "--runtime-root", str(runtime)],
                        capture_output=True, text=True, check=False)
                    self.assertNotEqual(result.returncode, 0, (option, result.stderr))
                    self.assertFalse((capture / "LandLifecycle.json").exists())
                    if option == "--test-outcome-writer":
                        self.assertFalse((capture / "LandTerminal.json").exists())
                    else:
                        # The authenticated outcome transaction completes
                        # first; a lifecycle failure cannot erase it.
                        self.assertTrue((capture / "LandTerminal.json").is_file())
                        self.assertTrue((capture / "LandEnvelope.json").is_file())
                        terminal = json.loads((capture / "LandTerminal.json").read_text(encoding="ascii"))
                        self.assertEqual(terminal["failure"], "child-exit-before-native-log")
                        self.assertFalse(terminal["retry_performed"])
                finally:
                    for path in (capture, runtime):
                        if path.is_symlink() or path.is_file():
                            path.unlink(missing_ok=True)
                        elif path.exists():
                            shutil.rmtree(path)

            malformed_capture = ROOT / "captures" / "private" / f"land-v7-run-02-{token}-malformed-fallback"
            malformed_runtime = ROOT / "runtime" / "private" / f"land-v7-run-02-{token}-malformed-fallback"
            try:
                malformed = subprocess.run(
                    [str(script), "run-02", str(malformed_capture), "--launch",
                     "--fake-child", "malformed", "--test-outcome-writer", str(failing),
                     "--runtime-root", str(malformed_runtime)],
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(malformed.returncode, 4, malformed.stderr)
                self.assertFalse((malformed_capture / "LandTerminal.json").exists())
                self.assertFalse((malformed_capture / "LandEnvelope.json").exists())
                self.assertFalse((malformed_capture / "LandLifecycle.json").exists())
            finally:
                for path in (malformed_capture, malformed_runtime):
                    if path.is_symlink() or path.is_file():
                        path.unlink(missing_ok=True)
                    elif path.exists():
                        shutil.rmtree(path)

    def test_v7_shared_lock_serializes_frozen_v2_v6_path_both_directions(self):
        """The canonical runtime-private inode blocks both LAND directions."""

        v7 = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        v2 = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        v6 = (ROOT / "scripts" / "run-oracle-land-texture-v6-isolated.sh").read_text()
        v7_source = v7.read_text()
        self.assertIn('local lock_path="$runtime_private_root/.land-v2-native.lock"', v7_source)
        self.assertNotIn('lock_path="$project_root/.land-v2-native.lock"', v7_source)
        for frozen in (v2, v6):
            self.assertIn('native_lock="$runtime_private_root/.land-v2-native.lock"', frozen)

        lock = ROOT / "runtime" / "private" / ".land-v2-native.lock"
        alternate = ROOT / ".land-v2-native.lock"
        alternate_before = None
        if alternate.exists() or alternate.is_symlink():
            alternate_before = (alternate.lstat().st_dev, alternate.lstat().st_ino,
                                alternate.lstat().st_mode, alternate.stat().st_size)
        token = f"lock-{os.getpid()}"
        runtime = ROOT / "runtime" / "private" / f"land-v7-run-01-{token}"
        capture = ROOT / "captures" / "private" / f"land-v7-run-01-{token}"
        holder_script = (
            "exec 9<>\"$1\"; flock -n 9 || exit 41; printf 'held\\n'; "
            # Keep the lock in the shell: an external sleep would inherit fd
            # 9 and could outlive a terminated holder during this test.
            "while :; do read -r -t 1 _ || :; done"
        )
        holder = subprocess.Popen(
            ["bash", "-c", holder_script, "lock-holder", str(lock)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        try:
            self.assertEqual(holder.stdout.readline().strip(), "held")
            blocked = subprocess.run(
                [str(v7), "run-01", str(capture), "--launch", "--admission-test",
                 "--runtime-root", str(runtime)],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(blocked.returncode, 0)
            self.assertIn("busy", blocked.stderr)
            self.assertFalse(runtime.exists())
            self.assertFalse(capture.exists())
        finally:
            holder.terminate()
            try:
                holder.wait(timeout=2)
            except subprocess.TimeoutExpired:
                holder.kill()
                holder.wait(timeout=2)
            holder.stdout.close()
            holder.stderr.close()

        # Reverse direction: a v7-equivalent holder blocks the exact frozen
        # v2/v6 flock operation without entering either runtime path.
        reverse = subprocess.Popen(
            ["bash", "-c", holder_script, "v7-holder", str(lock)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        try:
            self.assertEqual(reverse.stdout.readline().strip(), "held")
            contender = subprocess.run(
                ["bash", "-c", 'exec 9<>"$1"; flock -n 9', "frozen-contender", str(lock)],
                capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(contender.returncode, 0)
        finally:
            reverse.terminate()
            try:
                reverse.wait(timeout=2)
            except subprocess.TimeoutExpired:
                reverse.kill()
                reverse.wait(timeout=2)
            reverse.stdout.close()
            reverse.stderr.close()
        if alternate_before is not None:
            alternate_after = (alternate.lstat().st_dev, alternate.lstat().st_ino,
                               alternate.lstat().st_mode, alternate.stat().st_size)
            self.assertEqual(alternate_after, alternate_before)
        self.assertFalse(alternate.exists() or alternate.is_symlink())

    def test_production_finalize_rejects_unframed_json_without_native_evidence(self):
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"

        def invoke(capture: Path, raw: Path) -> subprocess.CompletedProcess[str]:
            return subprocess.run(
                [str(script), "run-01", str(capture), "--finalize", "--raw-log", str(raw)],
                capture_output=True, text=True, check=False,
            )

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            refusal_capture = root / "refusal"
            refusal_capture.mkdir(mode=0o700)
            refusal_raw = refusal_capture / "raw.jsonl"
            refusal = identity(
                CONTRACT.TERMINAL_EVENT,
                failure=CONTRACT.CONTENT_FAILURES[1],
            )
            refusal.update({
                "case_index": 2, "point_index": 2,
                "nested_pointer_relation": "other",
                "nested_id_relation": "zero-form-id",
                "nested_source_relation": "no-or-empty-source",
                "content_relation": "other-content",
            })
            refusal_raw.write_text(json.dumps(refusal, separators=(",", ":")) + "\n", encoding="ascii")
            refusal_raw.chmod(0o600)
            refused = invoke(refusal_capture, refusal_raw)
            self.assertEqual(refused.returncode, 2, refused.stderr)
            self.assertTrue((refusal_capture / "LandTerminal.json").is_file())
            self.assertTrue((refusal_capture / "LandEnvelope.json").is_file())
            refusal_terminal = json.loads((refusal_capture / "LandTerminal.json").read_text(encoding="ascii"))
            refusal_envelope = json.loads((refusal_capture / "LandEnvelope.json").read_text(encoding="ascii"))
            self.assertEqual(refusal_terminal["event"], "land-texture-selection-runner-terminal-v7")
            self.assertEqual(refusal_envelope["event"], "land-texture-selection-runner-envelope-v7")
            self.assertFalse(refusal_terminal["native_execution"])
            self.assertFalse(refusal_envelope["native_execution"])
            self.assertFalse((refusal_capture / "LandLifecycle.json").exists())

            terminal_collision_capture = root / "terminal-collision"
            terminal_collision_capture.mkdir(mode=0o700)
            terminal_collision_raw = terminal_collision_capture / "raw.jsonl"
            terminal_collision_raw.write_bytes(refusal_raw.read_bytes())
            terminal_collision_raw.chmod(0o600)
            terminal_sentinel = terminal_collision_capture / "LandTerminal.json"
            terminal_sentinel.write_bytes(b"terminal-sentinel\n")
            terminal_collision = invoke(terminal_collision_capture, terminal_collision_raw)
            self.assertEqual(terminal_collision.returncode, 2, terminal_collision.stderr)
            self.assertEqual(terminal_sentinel.read_bytes(), b"terminal-sentinel\n")
            self.assertFalse((terminal_collision_capture / "LandEnvelope.json").exists())
            self.assertFalse((terminal_collision_capture / "LandLifecycle.json").exists())

            envelope_collision_capture = root / "envelope-collision"
            envelope_collision_capture.mkdir(mode=0o700)
            envelope_collision_raw = envelope_collision_capture / "raw.jsonl"
            envelope_collision_raw.write_bytes(refusal_raw.read_bytes())
            envelope_collision_raw.chmod(0o600)
            envelope_sentinel = envelope_collision_capture / "LandEnvelope.json"
            envelope_sentinel.write_bytes(b"envelope-sentinel\n")
            envelope_collision = invoke(envelope_collision_capture, envelope_collision_raw)
            self.assertEqual(envelope_collision.returncode, 4, envelope_collision.stderr)
            self.assertEqual(envelope_sentinel.read_bytes(), b"envelope-sentinel\n")
            envelope_terminal = json.loads((envelope_collision_capture / "LandTerminal.json").read_text(encoding="ascii"))
            self.assertEqual(envelope_terminal["event"], "land-texture-selection-runner-terminal-v7")
            self.assertFalse(envelope_terminal["native_execution"])
            self.assertFalse((envelope_collision_capture / "LandLifecycle.json").exists())

            complete_capture = root / "complete"
            complete_capture.mkdir(mode=0o700)
            complete_raw = complete_capture / "raw.jsonl"
            complete_raw.write_bytes(refusal_raw.read_bytes())
            complete_raw.chmod(0o600)
            completed = invoke(complete_capture, complete_raw)
            self.assertEqual(completed.returncode, 2, completed.stderr)
            complete_terminal = json.loads((complete_capture / "LandTerminal.json").read_text(encoding="ascii"))
            self.assertEqual(complete_terminal["event"], "land-texture-selection-runner-terminal-v7")
            self.assertFalse(complete_terminal["native_execution"])
            self.assertFalse((complete_capture / "LandLifecycle.json").exists())

            malformed_capture = root / "malformed"
            malformed_capture.mkdir(mode=0o700)
            malformed_raw = malformed_capture / "raw.jsonl"
            malformed_raw.write_text('{"schema":7,"event":"land-texture-observation-terminal-v7"}\n', encoding="ascii")
            malformed_raw.chmod(0o600)
            malformed = invoke(malformed_capture, malformed_raw)
            self.assertEqual(malformed.returncode, 2)
            self.assertTrue((malformed_capture / "LandTerminal.json").is_file())
            self.assertTrue((malformed_capture / "LandEnvelope.json").is_file())
            malformed_terminal = json.loads((malformed_capture / "LandTerminal.json").read_text())
            self.assertEqual(malformed_terminal["event"], "land-texture-selection-runner-terminal-v7")
            self.assertEqual(malformed_terminal["failure"], "native-log-invalid")
            self.assertFalse(malformed_terminal["native_execution"])
            self.assertEqual(malformed_terminal["observation_count"], 0)
            self.assertFalse(malformed_terminal["retry_performed"])
            self.assertFalse((malformed_capture / "LandLifecycle.json").exists())

    def test_fresh_shell_lifecycle_fake_children_and_root_refusals(self):
        script = ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh"
        runtime_private = ROOT / "runtime" / "private"
        captures_private = ROOT / "captures" / "private"

        def invoke(mode: str, capture: Path, *extra: str):
            return subprocess.run(
                [str(script), "run-02", str(capture), mode, *extra],
                capture_output=True, text=True, check=False,
            )

        token = f"test-{os.getpid()}"
        roots: list[Path] = []
        try:
            # Existing, wrong-mode, symlink, and non-empty roots are all
            # rejected before stage writes or a fake child launch.
            for suffix, setup in (
                ("existing", lambda p: p.mkdir(mode=0o700)),
                ("wrong-mode", lambda p: (p.mkdir(mode=0o755), p.chmod(0o755))),
                ("unexpected", lambda p: (p.mkdir(mode=0o700), (p / "unexpected").write_bytes(b"x"))),
            ):
                destination = runtime_private / f"land-v7-run-02-{token}-{suffix}"
                setup(destination)
                roots.append(destination)
                if suffix == "existing":
                    (destination / "sentinel").write_bytes(b"keep")
                result = invoke("--stage-only", captures_private / f"land-v7-run-02-{token}-unused-{suffix}", "--destination", str(destination))
                self.assertEqual(result.returncode, 2, (suffix, result.stderr))
                self.assertTrue(destination.exists())
            symlink_target = runtime_private / f"land-v7-run-02-{token}-symlink-target"
            symlink_target.mkdir(mode=0o700)
            symlink = runtime_private / f"land-v7-run-02-{token}-symlink"
            symlink.symlink_to(symlink_target, target_is_directory=True)
            roots.extend((symlink, symlink_target))
            result = invoke("--stage-only", captures_private / f"land-v7-run-02-{token}-unused-symlink", "--destination", str(symlink))
            self.assertEqual(result.returncode, 2)

            for mode_name, expected_rc, expected_terminal in (
                ("complete", 0, "complete"),
                ("refused", 1, "refused"),
                ("malformed", 2, None),
            ):
                capture = captures_private / f"land-v7-run-02-{token}-{mode_name}"
                runtime = runtime_private / f"land-v7-run-02-{token}-{mode_name}"
                roots.extend((capture, runtime))
                result = invoke("--launch", capture, "--fake-child", mode_name, "--runtime-root", str(runtime))
                self.assertEqual(result.returncode, expected_rc, (mode_name, result.stderr))
                if mode_name == "malformed":
                    self.assertFalse((capture / "LandLifecycle.json").exists())
                    terminal = json.loads((capture / "LandTerminal.json").read_text(encoding="ascii"))
                    self.assertEqual(terminal["event"], "land-texture-selection-runner-terminal-v7")
                    self.assertEqual(terminal["failure"], "native-log-invalid")
                    self.assertFalse(terminal["native_execution"])
                    self.assertFalse(terminal["retry_performed"])
                    continue
                lifecycle = json.loads((capture / "LandLifecycle.json").read_text(encoding="ascii"))
                self.assertEqual(lifecycle["terminal_status"], expected_terminal)
                self.assertEqual(lifecycle["retention_status"], "retained-verified")
                self.assertEqual(lifecycle["survivor_count"], 0)
                self.assertEqual(lifecycle["retry_performed"], False)
                self.assertEqual(lifecycle["child_exit_status"], 0)
                self.assertIn(lifecycle["launch_stage"], {"post-cleanup", "finalization"})
                self.assertTrue(all(lifecycle[name] for name in (
                    "assets_generation_verified", "assets_staged_verified",
                    "assets_prelaunch_verified", "assets_after_child_verified",
                    "assets_after_cleanup_verified", "roots_fresh")))
                self.assertEqual((runtime / "game-overlay" / "Data" / "OgcLandTextureSelectionFixtureV7.esp").stat().st_size, CONTRACT.ARTIFACT_SIZE)
                self.assertTrue((runtime / "game-overlay" / "skse64_loader.exe").is_symlink())
                self.assertEqual(
                    (runtime / "game-overlay" / "skse64_loader.exe").readlink(),
                    ROOT / "Skyrim Special Edition" / "skse64_loader.exe",
                )
                self.assertFalse((runtime / "Data").exists())
                self.assertEqual(
                    (runtime / "compatdata/pfx/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt").read_text(),
                    "*Skyrim.esm\n*Update.esm\n*Dawnguard.esm\n*HearthFires.esm\n*Dragonborn.esm\n*OgcLandTextureSelectionFixtureV7.esp\n",
                )
                self.assertEqual(stat.S_IMODE(runtime.stat().st_mode), 0o700)
                self.assertEqual(stat.S_IMODE(capture.stat().st_mode), 0o700)

            timeout_capture = captures_private / f"land-v7-run-02-{token}-timeout"
            timeout_runtime = runtime_private / f"land-v7-run-02-{token}-timeout"
            roots.extend((timeout_capture, timeout_runtime))
            timeout = invoke(
                "--launch", timeout_capture, "--fake-child", "complete",
                "--fake-hang-seconds", "10", "--runtime-root", str(timeout_runtime),
            )
            self.assertEqual(timeout.returncode, 1, timeout.stderr)
            timeout_lifecycle = json.loads((timeout_capture / "LandLifecycle.json").read_text())
            self.assertEqual(timeout_lifecycle["child_status"], "failed")
            self.assertEqual(timeout_lifecycle["child_exit_status"], 124)
            self.assertEqual(timeout_lifecycle["cleanup_status"], "clean")
            self.assertEqual(timeout_lifecycle["survivor_count"], 0)

            early_capture = captures_private / f"land-v7-run-02-{token}-early-exit"
            early_runtime = runtime_private / f"land-v7-run-02-{token}-early-exit"
            roots.extend((early_capture, early_runtime))
            early = invoke(
                "--launch", early_capture, "--fake-child", "exit-before-log",
                "--runtime-root", str(early_runtime),
            )
            self.assertEqual(early.returncode, 1, early.stderr)
            early_terminal = json.loads((early_capture / "LandTerminal.json").read_text())
            self.assertEqual(early_terminal["failure"], "child-exit-before-native-log")
            self.assertEqual(early_terminal["child_exit_status"], 42)
            early_lifecycle = json.loads((early_capture / "LandLifecycle.json").read_text())
            self.assertEqual(early_lifecycle["child_status"], "failed")
            self.assertEqual(early_lifecycle["child_exit_status"], 42)

            descendant_capture = captures_private / f"land-v7-run-02-{token}-descendant"
            descendant_runtime = runtime_private / f"land-v7-run-02-{token}-descendant"
            roots.extend((descendant_capture, descendant_runtime))
            descendant = invoke(
                "--launch", descendant_capture, "--fake-child", "complete",
                "--fake-descendant", "outlive", "--runtime-root", str(descendant_runtime),
            )
            self.assertEqual(descendant.returncode, 0, descendant.stderr)
            descendant_lifecycle = json.loads((descendant_capture / "LandLifecycle.json").read_text())
            self.assertEqual(descendant_lifecycle["cleanup_status"], "clean")
            self.assertEqual(descendant_lifecycle["survivor_count"], 0)

            gated_capture = captures_private / f"land-v7-run-02-{token}-gated"
            gated_runtime = runtime_private / f"land-v7-run-02-{token}-gated"
            roots.extend((gated_capture, gated_runtime))
            gated = invoke("--launch", gated_capture, "--runtime-root", str(gated_runtime))
            self.assertEqual(gated.returncode, 3)
            self.assertIn("independent-approval", gated.stderr)
            self.assertFalse(gated_capture.exists())
            self.assertFalse(gated_runtime.exists())
        finally:
            for path in reversed(roots):
                if path.is_symlink() or path.is_file():
                    path.unlink(missing_ok=True)
                elif path.exists():
                    shutil.rmtree(path)

    def test_native_probe_controlled_nested_pointer_is_not_content(self):
        source = (ROOT / "src" / "LandTextureSelectionProbeV7.cpp").read_text(encoding="utf-8")
        branch = source[source.rindex("if (matches != 1u)"):source.index("void PublishComplete")]
        self.assertIn("anonymous-nested-texture-set-refused", branch)
        self.assertNotIn("kAnonymousFingerprint", branch)
        self.assertIn("ClassifyTextureSetContent", source)

    def test_dedicated_v7_build_identity_and_wiring_are_exact(self):
        dll = ROOT / "build" / "validation-win-land-v7" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v7" / "dist" / "GrassOracle-0.3.76.zip"
        self.assertEqual(dll.stat().st_mode & 0o777, 0o755)
        self.assertEqual(dll.stat().st_size, 1516032)
        self.assertEqual(
            hashlib.sha256(dll.read_bytes()).hexdigest(),
            "e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360",
        )
        self.assertEqual(package.stat().st_mode & 0o777, 0o644)
        self.assertEqual(package.stat().st_size, 518116)
        self.assertEqual(
            hashlib.sha256(package.read_bytes()).hexdigest(),
            "d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b",
        )
        with zipfile.ZipFile(package) as archive:
            self.assertEqual(
                archive.namelist(),
                ["SKSE/", "SKSE/Plugins/", "SKSE/Plugins/GrassOracle.dll"],
            )
            self.assertEqual(
                hashlib.sha256(archive.read("SKSE/Plugins/GrassOracle.dll")).hexdigest(),
                "e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360",
            )
        cmake = (ROOT / "CMakeLists.txt").read_text()
        self.assertIn("VERSION 0.3.76", cmake)
        self.assertIn("src/LandTextureSelectionProbeV7.cpp", cmake)
        self.assertIn("src/NestedLandTextureContentProvenance.cpp", cmake)
        self.assertIn("grass_oracle_nested_land_texture_content_provenance_tests", cmake)
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v7-isolated.sh").read_text()
        self.assertIn("OgcLandTextureSelectionFixtureV7.esp", shell)
        self.assertIn('dll_sha256="e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360"', shell)
        self.assertIn('manifest_sha256="7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57"', shell)
        self.assertIn("observer-land-v7-finalization.sh", shell)
        finalizer = (ROOT / "scripts" / "observer-land-v7-finalization.sh").read_text()
        self.assertIn("--directory-fd", finalizer)
        self.assertIn("--directory-device", finalizer)
        self.assertIn("--directory-inode", finalizer)
        self.assertIn("--directory-fd \"$capture_directory_fd\"", shell)
        self.assertIn("capture_publication_boundary || return 1", shell)
        self.assertIn("--path-only-test", (ROOT / "tools" / "write_land_texture_selection_v7_runner_outcome.py").read_text())
        self.assertIn('overlay_loader="$overlay_root/skse64_loader.exe"', shell)
        self.assertNotIn('"${real_child_env[@]}" "$source_game/skse64_loader.exe"', shell)
        self.assertIn("observer_wait_process_exit_bounded", shell)
        self.assertIn("observer_prefix_scan", shell)
        self.assertIn('survivor_count="${#OBSERVER_PREFIX_IDENTITIES[@]}"', shell)
        self.assertIn("observer_collision_prelaunch_registry_and_stage", shell)
        self.assertIn("prelaunch_setup_only=1", shell)
        self.assertIn(r'windows_overlay="Z:${overlay_root//\//\\}\\"', shell)
        self.assertIn("ntdll_unix_size=725048", shell)
        self.assertIn("ntdll_windows_size=1121318", shell)
        self.assertIn('"$ntdll_unix_size"', shell)
        self.assertIn('555 ntdll-unix "$ntdll_unix_size"', shell)
        self.assertIn('555 ntdll-windows "$ntdll_windows_size"', shell)
        self.assertIn('--owner-uid "$owner_uid"', shell)
        self.assertIn('755 gamescope "$gamescope_size" 0', shell)
        self.assertIn("--activation-file", shell)


if __name__ == "__main__":
    unittest.main()
