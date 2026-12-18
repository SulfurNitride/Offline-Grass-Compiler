from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
GENERATOR = ROOT / "tools" / "generate_large_ref_fixture.py"
SUMMARIZER = ROOT / "tools" / "summarize_large_ref_runtime_capture.py"
RUNNER = ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh"
PLUGIN_ATTESTOR = ROOT / "tools" / "attest_oracle_plugin.py"
PARSER_VALIDATORS = (
    ROOT / "build" / "large-ref-tests" / "offline_large_reference_fixture_parser_tests",
    ROOT / "build" / "offline" / "offline_large_reference_fixture_parser_tests",
)


def parse_tes_tree(data: bytes) -> list[dict[str, object]]:
    """Independent raw GRUP walker for exterior hierarchy assertions.

    This intentionally does not call the production scanner or generator
    helpers. It checks group bounds and retains labels/types for the focused
    hierarchy validator below.
    """
    def walk(begin: int, end: int) -> list[dict[str, object]]:
        nodes: list[dict[str, object]] = []
        cursor = begin
        while cursor < end:
            if cursor + 24 > end:
                raise AssertionError("truncated TES header")
            kind, size, field2, field3, _, _ = struct.unpack_from(
                "<4sIIIII", data, cursor
            )
            if kind == b"GRUP":
                if size < 24:
                    raise AssertionError("short GRUP")
                item_end = cursor + size
                if item_end > end:
                    raise AssertionError("GRUP exceeds parent")
                children = walk(cursor + 24, item_end)
                label = field2
                node_group_type = field3
            else:
                item_end = cursor + 24 + size
                if item_end > end:
                    raise AssertionError("record exceeds parent")
                children = []
                label = field3
                node_group_type = None
            nodes.append({
                "kind": kind,
                "label": label,
                "flags": field2 if kind != b"GRUP" else 0,
                "group_type": node_group_type,
                "children": children,
                "offset": cursor,
            })
            cursor = item_end
        if cursor != end:
            raise AssertionError("TES range did not end exactly")
        return nodes

    return walk(0, len(data))


def node_payload(data: bytes, node: dict[str, object]) -> bytes:
    offset = int(node["offset"])
    size = struct.unpack_from("<I", data, offset + 4)[0]
    return data[offset + 24 : offset + 24 + size]


def xclc_coordinates(data: bytes, cell: dict[str, object]) -> tuple[int, int]:
    payload = node_payload(data, cell)
    cursor = 0
    while cursor < len(payload):
        if cursor + 6 > len(payload):
            raise AssertionError("truncated CELL subrecord")
        kind, size = struct.unpack_from("<4sH", payload, cursor)
        end = cursor + 6 + size
        if end > len(payload):
            raise AssertionError("CELL subrecord exceeds payload")
        if kind == b"XCLC":
            if size != 12:
                raise AssertionError("exterior XCLC must be 12 bytes")
            return struct.unpack_from("<ii", payload, cursor + 6)
        cursor = end
    raise AssertionError("exterior CELL has no XCLC")


def group_label(x: int, y: int) -> int:
    return ((y & 0xFFFF) << 16) | (x & 0xFFFF)


def iter_records(nodes: list[dict[str, object]]) -> list[dict[str, object]]:
    records: list[dict[str, object]] = []
    for node in nodes:
        if node["kind"] == b"GRUP":
            children = node["children"]
            assert isinstance(children, list)
            records.extend(iter_records(children))
        else:
            records.append(node)
    return records


def validate_exterior_hierarchy(
    data: bytes,
    *,
    is_master: bool,
    expected_records: int,
    expected_next_form_id: int,
) -> None:
    roots = parse_tes_tree(data)
    assert roots and roots[0]["kind"] == b"TES4"
    tes4 = roots[0]
    assert int(tes4["flags"]) == (1 if is_master else 0)
    tes4_payload = node_payload(data, tes4)
    cursor = 0
    hedr: tuple[float, int, int] | None = None
    while cursor < len(tes4_payload):
        assert cursor + 6 <= len(tes4_payload)
        kind, size = struct.unpack_from("<4sH", tes4_payload, cursor)
        end = cursor + 6 + size
        assert end <= len(tes4_payload)
        if kind == b"HEDR":
            assert hedr is None and size == 12
            hedr = struct.unpack_from("<fII", tes4_payload, cursor + 6)
        cursor = end
    assert cursor == len(tes4_payload)
    assert hedr is not None
    version, record_count, next_form_id = hedr
    assert abs(version - 1.71) < 0.00001
    assert record_count == expected_records
    assert next_form_id == expected_next_form_id
    all_records = iter_records(roots)
    assert sum(record["kind"] != b"TES4" for record in all_records) == expected_records
    stat_label = int.from_bytes(b"STAT", "little")
    assert all(
        node["kind"] == b"GRUP"
        and node["group_type"] == 0
        and int(node["label"]) == stat_label
        for node in roots[1:-1]
    )
    assert len(roots) in {2, 3}
    world_group = roots[-1]
    assert world_group["kind"] == b"GRUP"
    assert world_group["group_type"] == 0
    assert int(world_group["label"]) == int.from_bytes(b"WRLD", "little")
    world_children = world_group["children"]
    assert isinstance(world_children, list)
    assert len(world_children) == 2
    assert world_children[0]["kind"] == b"WRLD"
    world_payload = node_payload(data, world_children[0])
    cursor = 0
    rnam_offsets: list[int] = []
    data_offsets: list[int] = []
    data_sizes: list[int] = []
    while cursor < len(world_payload):
        assert cursor + 6 <= len(world_payload)
        kind, size = struct.unpack_from("<4sH", world_payload, cursor)
        end = cursor + 6 + size
        assert end <= len(world_payload)
        if kind == b"RNAM":
            rnam_offsets.append(cursor)
        if kind == b"DATA":
            data_offsets.append(cursor)
            data_sizes.append(size)
        cursor = end
    assert cursor == len(world_payload)
    assert rnam_offsets and data_sizes == [1]
    assert data_offsets and rnam_offsets[-1] < data_offsets[0]
    children_group = world_children[1]
    assert children_group["kind"] == b"GRUP"
    assert children_group["group_type"] == 1
    assert int(children_group["label"]) == int(world_children[0]["label"])

    blocks = children_group["children"]
    assert isinstance(blocks, list) and blocks
    seen_blocks: set[int] = set()
    seen_cells: set[int] = set()
    for block in blocks:
        assert block["kind"] == b"GRUP" and block["group_type"] == 4
        block_label = int(block["label"])
        assert block_label not in seen_blocks
        seen_blocks.add(block_label)
        sub_blocks = block["children"]
        assert isinstance(sub_blocks, list) and sub_blocks
        seen_sub_blocks: set[int] = set()
        for sub_block in sub_blocks:
            assert sub_block["kind"] == b"GRUP" and sub_block["group_type"] == 5
            sub_label = int(sub_block["label"])
            assert sub_label not in seen_sub_blocks
            seen_sub_blocks.add(sub_label)
            cell_and_children = sub_block["children"]
            assert isinstance(cell_and_children, list) and cell_and_children
            assert len(cell_and_children) % 2 == 0
            cells = iter(cell_and_children)
            for cell_group in cells:
                assert cell_group["kind"] == b"CELL"
                cell_id = int(cell_group["label"])
                assert cell_id not in seen_cells
                seen_cells.add(cell_id)
                cell_children = next(cells)
                assert cell_children["kind"] == b"GRUP"
                assert cell_children["group_type"] == 6
                assert int(cell_children["label"]) == cell_id
                x, y = xclc_coordinates(data, cell_group)
                assert block_label == group_label(x // 32, y // 32)
                assert sub_label == group_label(x // 8, y // 8)
                reference_groups = cell_children["children"]
                assert reference_groups
                for reference_group in reference_groups:
                    assert reference_group["kind"] == b"GRUP"
                    assert reference_group["group_type"] in {8, 9}
                    assert int(reference_group["label"]) == cell_id
                    references = reference_group["children"]
                    assert isinstance(references, list) and references
                    assert all(reference["kind"] == b"REFR" for reference in references)
    assert seen_cells


def load_summarizer():
    spec = importlib.util.spec_from_file_location("large_ref_summarizer", SUMMARIZER)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load summarizer")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


SUMMARIZER_MODULE = load_summarizer()


def load_plugin_attestor():
    spec = importlib.util.spec_from_file_location("oracle_plugin_attestor", PLUGIN_ATTESTOR)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load plugin attestor")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


PLUGIN_ATTESTOR_MODULE = load_plugin_attestor()


def valid_record(case_id: str = "stock-solitude") -> dict[str, object]:
    return {
        "schema": 1,
        "event": "large-ref-merge-capture",
        "status": "ready",
        "runtime": "1.6.1170.0",
        "phase": "kDataLoaded-read-only-before-cell-attachment",
        "executable_sha256": "a" * 64,
        "address_library_sha256": "b" * 64,
        "plugin_sha256": "c" * 64,
        "case_id": case_id,
        "worldspace_form_id": "00037EDF",
        "maps": {
            "full": {
                "iteration": [
                    {"cell": [4, -12], "form_ids": [60, 61], "iteration": 0},
                    {"cell": [-14, 25], "form_ids": [229105], "iteration": 1},
                ],
                "canonical": [
                    {"cell": [-14, 25], "form_ids": [229105], "iteration": 1},
                    {"cell": [4, -12], "form_ids": [60, 61], "iteration": 0},
                ],
            },
            "reverse": {
                "iteration": [
                    {"form_id": 60, "containing_cell": [-14, 25], "iteration": 0},
                    {"form_id": 61, "containing_cell": [4, -12], "iteration": 1},
                ],
                "canonical": [
                    {"form_id": 60, "containing_cell": [-14, 25], "iteration": 0},
                    {"form_id": 61, "containing_cell": [4, -12], "iteration": 1},
                ],
            },
            "filtered": {
                "iteration": [
                    {"cell": [-14, 25], "form_ids": [229105], "iteration": 0},
                ],
                "canonical": [
                    {"cell": [-14, 25], "form_ids": [229105], "iteration": 0},
                ],
            },
        },
    }


class LargeReferenceRuntimeCaptureTests(unittest.TestCase):
    @staticmethod
    def plugin_fixture(*, markers: tuple[bytes, ...] | None = None) -> bytes:
        selected = markers or PLUGIN_ATTESTOR_MODULE.REQUIRED_MARKERS
        return b"MZ\x00project-authored-test-pe\x00" + b"\x00".join(selected)

    def run_plugin_attestor(
        self, path: Path, expected: str, *, extra_env: dict[str, str] | None = None
    ) -> subprocess.CompletedProcess[str]:
        environment = dict(os.environ)
        if extra_env:
            environment.update(extra_env)
        return subprocess.run(
            [sys.executable, str(PLUGIN_ATTESTOR), "--path", str(path), "--expected-sha256", expected],
            cwd=ROOT,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
        )

    def test_plugin_prelaunch_authentication_is_held_fd_and_bounded(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            plugin = root / "GrassOracle.dll"
            plugin.write_bytes(self.plugin_fixture())
            expected = hashlib.sha256(plugin.read_bytes()).hexdigest()
            result = self.run_plugin_attestor(plugin, expected)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(f"attested sha256={expected}", result.stdout)
            self.assertEqual(PLUGIN_ATTESTOR_MODULE.attest_plugin(str(plugin), expected), expected)

    def test_plugin_prelaunch_authentication_rejects_digest_and_syntax_mismatch(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            plugin = Path(temporary) / "GrassOracle.dll"
            plugin.write_bytes(self.plugin_fixture())
            expected = hashlib.sha256(plugin.read_bytes()).hexdigest()
            for wrong in ("0" * 64, "not-a-sha256", "A" * 64):
                result = self.run_plugin_attestor(plugin, wrong)
                self.assertNotEqual(result.returncode, 0, wrong)
            self.assertIn("lowercase SHA-256", self.run_plugin_attestor(plugin, "not-a-sha256").stderr)

    def test_plugin_prelaunch_authentication_requires_each_compatibility_marker(self) -> None:
        all_markers = PLUGIN_ATTESTOR_MODULE.REQUIRED_MARKERS
        for missing in range(len(all_markers)):
            with self.subTest(missing=missing), tempfile.TemporaryDirectory() as temporary:
                plugin = Path(temporary) / "GrassOracle.dll"
                markers = tuple(marker for index, marker in enumerate(all_markers) if index != missing)
                plugin.write_bytes(self.plugin_fixture(markers=markers))
                expected = hashlib.sha256(plugin.read_bytes()).hexdigest()
                result = self.run_plugin_attestor(plugin, expected)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("compatibility marker", result.stderr)

    def test_plugin_prelaunch_authentication_rejects_empty_oversize_symlink_and_noncanonical(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            empty = root / "empty.dll"
            empty.touch()
            result = self.run_plugin_attestor(empty, hashlib.sha256(b"").hexdigest())
            self.assertNotEqual(result.returncode, 0)
            sparse = root / "sparse.dll"
            with sparse.open("wb") as stream:
                stream.truncate(PLUGIN_ATTESTOR_MODULE.MAX_PLUGIN_BYTES + 1)
            result = self.run_plugin_attestor(sparse, "0" * 64)
            self.assertNotEqual(result.returncode, 0)
            valid = root / "valid.dll"
            valid.write_bytes(self.plugin_fixture())
            link = root / "link.dll"
            link.symlink_to(valid)
            expected = hashlib.sha256(valid.read_bytes()).hexdigest()
            result = self.run_plugin_attestor(link, expected)
            self.assertNotEqual(result.returncode, 0)
            nested = root / "nested"
            nested.mkdir()
            noncanonical = nested / ".." / "valid.dll"
            result = self.run_plugin_attestor(noncanonical, expected)
            self.assertNotEqual(result.returncode, 0)

    def test_plugin_prelaunch_authentication_rejects_namespace_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            plugin = Path(temporary) / "GrassOracle.dll"
            plugin.write_bytes(self.plugin_fixture())
            expected = hashlib.sha256(plugin.read_bytes()).hexdigest()
            original_stat = os.stat(plugin, follow_symlinks=False)
            replacement_values = list(original_stat)
            replacement_values[1] += 1
            replacement_stat = os.stat_result(replacement_values)
            with mock.patch.object(
                PLUGIN_ATTESTOR_MODULE.os,
                "stat",
                side_effect=[original_stat, replacement_stat],
            ):
                with self.assertRaisesRegex(
                    PLUGIN_ATTESTOR_MODULE.PluginAttestationError, "identity changed"
                ):
                    PLUGIN_ATTESTOR_MODULE.attest_plugin(str(plugin), expected)

    def test_plugin_replacement_after_preflight_cannot_satisfy_staged_reviewed_digest(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "GrassOracle.dll"
            source.write_bytes(self.plugin_fixture())
            reviewed = hashlib.sha256(source.read_bytes()).hexdigest()
            self.assertEqual(
                PLUGIN_ATTESTOR_MODULE.attest_plugin(str(source), reviewed), reviewed
            )
            replacement = root / "replacement.dll"
            replacement.write_bytes(self.plugin_fixture() + b"replacement-after-preflight")
            os.replace(replacement, source)
            staged = root / "overlay" / "GrassOracle.dll"
            staged.parent.mkdir()
            staged.write_bytes(source.read_bytes())
            source_result = self.run_plugin_attestor(source, reviewed)
            staged_result = self.run_plugin_attestor(staged, reviewed)
            self.assertNotEqual(source_result.returncode, 0)
            self.assertNotEqual(staged_result.returncode, 0)

    def test_runner_keeps_reviewed_plugin_digest_authoritative_through_staging_and_launch(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        self.assertNotIn("oracle_dll_hash=", source)
        self.assertIn(
            '"$(sha256sum "${plugin_source}" | cut -d\' \' -f1)" == "${plugin_digest}"',
            source,
        )
        self.assertIn('local staged_plugin="${overlay_game}/Data/SKSE/Plugins/GrassOracle.dll"', source)
        self.assertIn(
            '"$(sha256sum "${staged_plugin}" | cut -d\' \' -f1)" == "${plugin_digest}"',
            source,
        )
        self.assertIn('expected-sha256 "${plugin_digest}"', source)
        self.assertNotIn('GRASS_ORACLE_PLUGIN_SHA256="${plugin_digest}"', source)
        self.assertNotIn("native expectations", source)
        self.assertGreaterEqual(source.count("verify_staged_plugin ||"), 4)
        self.assertLess(
            source.index('expected-sha256 "${plugin_digest}"'),
            source.index('gamescope_output="${runtime_root}/gamescope.log"'),
        )

    def test_plugin_auth_failure_does_not_create_private_capture_or_runtime_state(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            plugin = root / "GrassOracle.dll"
            plugin.write_bytes(self.plugin_fixture())
            capture = root / "capture"
            runtime = root / "runtime"
            capture.mkdir()
            runtime.mkdir()
            before = (tuple(capture.iterdir()), tuple(runtime.iterdir()))
            result = self.run_plugin_attestor(plugin, "0" * 64)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(before, (tuple(capture.iterdir()), tuple(runtime.iterdir())))

    def test_runner_rejects_unreviewed_override_before_private_setup(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            plugin = root / "GrassOracle.dll"
            plugin.write_bytes(self.plugin_fixture())
            environment = dict(os.environ)
            environment.pop("GRASS_ORACLE_PLUGIN_SOURCE", None)
            environment.pop("GRASS_ORACLE_PLUGIN_SHA256", None)
            environment["GRASS_ORACLE_PLUGIN_SOURCE"] = str(plugin)
            runtime_private = ROOT / "runtime" / "private"
            captures_private = ROOT / "captures" / "private"
            before_runtime = tuple(runtime_private.iterdir())
            before_captures = tuple(captures_private.iterdir())
            result = subprocess.run(
                ["bash", str(RUNNER), str(root / "not-created"), "a"],
                cwd=ROOT,
                env=environment,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("requires GRASS_ORACLE_PLUGIN_SHA256", result.stderr)
            self.assertEqual(before_runtime, tuple(runtime_private.iterdir()))
            self.assertEqual(before_captures, tuple(captures_private.iterdir()))

    def test_runner_authenticates_plugin_before_scope_runtime_or_capture_setup(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        auth = source.index('python3 "${plugin_attestor}"')
        self.assertLess(auth, source.index("observer_scope_bootstrap"))
        self.assertLess(auth, source.index('mkdir -m 700 -- "${capture_candidate}"'))
        self.assertLess(auth, source.index('runtime_id="large-ref-merge-'))
        self.assertIn("default_plugin_sha256=", source)
        self.assertIn("GRASS_ORACLE_PLUGIN_SHA256", source)
        self.assertIn("attest_oracle_plugin.py", source)
        self.assertNotIn('GRASS_ORACLE_PLUGIN_SOURCE:-', source)
        self.assertNotIn('GRASS_ORACLE_PLUGIN_SHA256:-', source)
        self.assertNotIn("grep -a -F", source)

    def test_runner_override_requires_explicit_reviewed_digest_before_private_setup(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        requirement = source.index("an overridden oracle plugin requires GRASS_ORACLE_PLUGIN_SHA256")
        auth = source.index('python3 "${plugin_attestor}"')
        self.assertLess(requirement, auth)
        self.assertIn("scope_environment", (ROOT / "scripts" / "observer-cgroup-scope.sh").read_text(encoding="utf-8"))

    def run_generator(self, directory: Path, order: str) -> None:
        result = subprocess.run(
            [sys.executable, str(GENERATOR), "--output-dir", str(directory), "--order", order, "--test-output"],
            cwd=ROOT,
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_fixture_is_deterministic_and_covers_all_cases(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            first = root / "first"
            second = root / "second"
            self.run_generator(first, "a")
            self.run_generator(second, "a")
            for name in ("MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp", "FixtureManifest.json"):
                self.assertEqual((first / name).read_bytes(), (second / name).read_bytes())
            manifest = json.loads((first / "FixtureManifest.json").read_text(encoding="ascii"))
            self.assertEqual(manifest["case_id"], "fixture-order-a")
            self.assertEqual(len(manifest["cases"]), 7)
            self.assertEqual(manifest["load_order"], ["MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp"])
            self.assertEqual(manifest["masters"], {
                "MergeMaster.esm": [],
                "MergeSiblingA.esp": ["MergeMaster.esm"],
                "MergeSiblingB.esp": ["MergeMaster.esm"],
            })
            self.assertEqual(
                manifest["runtime_load_order"],
                [
                    "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm",
                    "Dragonborn.esm", "MergeMaster.esm", "MergeSiblingA.esp",
                    "MergeSiblingB.esp",
                ],
            )
            self.assertEqual(manifest["worldspace_local_form_id"], "00000800")
            self.assertEqual(manifest["runtime_worldspace_form_id"], "05000800")
            self.assertEqual(manifest["plugins"][0]["sha256"], hashlib.sha256((first / "MergeMaster.esm").read_bytes()).hexdigest())
            validator = next((path for path in PARSER_VALIDATORS if path.exists()), None)
            self.assertIsNotNone(validator, "build production fixture parser validator before running focused tests")
            checked = subprocess.run(
                [str(validator), str(first)],
                cwd=ROOT,
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(checked.returncode, 0, checked.stderr + checked.stdout)

    def test_fixture_exterior_hierarchy_has_legal_groups_and_labels(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            fixture = root / "fixture"
            self.run_generator(fixture, "a")
            expected = {
                "MergeMaster.esm": (True, 16, 0xA08),
                "MergeSiblingA.esp": (False, 3, 0xA09),
                "MergeSiblingB.esp": (False, 5, 0xA0B),
            }
            for name in ("MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp"):
                validate_exterior_hierarchy(
                    (fixture / name).read_bytes(),
                    is_master=expected[name][0],
                    expected_records=expected[name][1],
                    expected_next_form_id=expected[name][2],
                )

    def test_reversed_sibling_order_is_legal_and_distinct(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.run_generator(root / "a", "a")
            self.run_generator(root / "b", "b")
            a = json.loads((root / "a" / "FixtureManifest.json").read_text(encoding="ascii"))
            b = json.loads((root / "b" / "FixtureManifest.json").read_text(encoding="ascii"))
            self.assertNotEqual(a["load_order"], b["load_order"])
            self.assertEqual(a["worldspace_local_form_id"], "00000800")
            self.assertEqual(b["worldspace_local_form_id"], "00000800")
            self.assertEqual(a["worldspace_local_form_id"], b["worldspace_local_form_id"])
            self.assertEqual(a["runtime_worldspace_form_id"], b["runtime_worldspace_form_id"])
            self.assertEqual(a["runtime_worldspace_form_id"], "05000800")
            self.assertEqual(a["runtime_plugin_indices"]["MergeMaster.esm"], 5)
            self.assertEqual(a["runtime_plugin_indices"]["MergeSiblingA.esp"], 6)
            self.assertEqual(a["runtime_plugin_indices"]["MergeSiblingB.esp"], 7)
            self.assertEqual(b["runtime_plugin_indices"]["MergeMaster.esm"], 5)
            self.assertEqual(b["runtime_plugin_indices"]["MergeSiblingA.esp"], 7)
            self.assertEqual(b["runtime_plugin_indices"]["MergeSiblingB.esp"], 6)
            self.assertEqual(a["cases"], b["cases"])
            validator = next((path for path in PARSER_VALIDATORS if path.exists()), None)
            self.assertIsNotNone(validator, "build production fixture parser validator before running focused tests")
            checked = subprocess.run(
                [str(validator), str(root / "b"), "b"],
                cwd=ROOT,
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(checked.returncode, 0, checked.stderr + checked.stdout)

    def test_generator_rejects_unscoped_output(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            result = subprocess.run(
                [sys.executable, str(GENERATOR), "--output-dir", str(Path(temporary) / "fixture"), "--order", "a"],
                cwd=ROOT,
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("runtime/private or captures/private", result.stderr)

    def test_summarizer_accepts_and_compares_repeats(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            record = valid_record()
            first = root / "first.log"
            second = root / "second.log"
            line = json.dumps(record, separators=(",", ":")) + "\n"
            first.write_text("noise\n" + line, encoding="utf-8")
            second.write_text(line, encoding="utf-8")
            result = subprocess.run(
                [sys.executable, str(SUMMARIZER), "compare", str(first), str(second), "--expected-worldspace", "00037EDF", "--allow-form-id", "60", "--allow-form-id", "61", "--allow-form-id", "229105"],
                cwd=ROOT,
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('"canonical_same":true', result.stdout)
            self.assertIn('"iteration_same":true', result.stdout)

    def test_summarizer_rejects_bad_order_and_identity(self) -> None:
        record = valid_record()
        with self.assertRaisesRegex(ValueError, "canonical"):
            bad = json.loads(json.dumps(record))
            bad["maps"]["full"]["canonical"].reverse()
            SUMMARIZER_MODULE.validate_record(bad)
        with self.assertRaisesRegex(ValueError, "identity"):
            bad = json.loads(json.dumps(record))
            bad["executable_sha256"] = "A" * 64
            SUMMARIZER_MODULE.validate_record(bad)
        with self.assertRaisesRegex(ValueError, "duplicate"):
            bad = json.loads(json.dumps(record))
            bad["maps"]["full"]["iteration"].append(
                {**bad["maps"]["full"]["iteration"][0], "iteration": 2}
            )
            bad["maps"]["full"]["canonical"].append(
                {**bad["maps"]["full"]["canonical"][0], "iteration": 2}
            )
            SUMMARIZER_MODULE.validate_record(bad)
        with self.assertRaisesRegex(ValueError, "canonical"):
            bad = json.loads(json.dumps(record))
            bad["maps"]["full"]["canonical"][0]["iteration"] = 99
            SUMMARIZER_MODULE.validate_record(bad)

    def test_runner_is_private_and_pidfd_cleanup_owned(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        self.assertIn('source "${project_root}/scripts/observer-process-lifecycle.sh"', source)
        self.assertIn('OBSERVER_PREFIX_INITIALIZED=0', source)
        self.assertIn('observer_finalize_runtime_root_retained', source)
        self.assertIn('GRASS_ORACLE_MODE=large-ref-merge', source)
        self.assertIn('large-ref-merge-admission', source)
        self.assertIn('validate_large_ref_admission.py', source)
        self.assertIn('validate_large_ref_root_trigger_identity.py', source)
        self.assertIn('observer_child_reaped_or_gone', source)
        self.assertIn('fixture_validator', source)
        self.assertIn('gamescope_bin', source)
        self.assertIn('launch-headless-fixture.sh', source)
        self.assertIn('Skyrim.ini', source)
        self.assertIn('Plugins.txt', source)
        self.assertIn('Skyrim.ccc', source)
        self.assertIn('cp --reflink=auto -- "${source_game}/SkyrimSE.exe"', source)
        self.assertIn('oracle plugin source must be an absolute canonical non-symlink file', source)
        self.assertIn('${project_root}/build/validation-win-release/GrassOracle.dll', source)
        self.assertIn('plugin_source_size=', source)
        self.assertIn('"${plugin_source_size}" -gt 536870912', source)
        attestor_source = PLUGIN_ATTESTOR.read_text(encoding="utf-8")
        self.assertIn("main-module-selected-proton-mapped-image-attested", attestor_source)
        self.assertIn("{\"schema\":3,\"event\":\"", attestor_source)
        self.assertIn("large-ref-merge-admission", source)
        self.assertNotIn('run ./skse64_loader.exe', source)
        self.assertNotIn("/home/luke/Games/Skyrim Modded", source)
        self.assertNotIn("pgrep", source)
        self.assertNotRegex(source, r"\bkill(?:\s|[-])")

    def test_root_trigger_refusal_is_descriptor_validated_and_non_promoting(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        validator_source = (ROOT / "tools" / "validate_large_ref_root_trigger_identity.py").read_text(encoding="utf-8")
        self.assertIn("root_trigger_validator", source)
        self.assertIn("RootTriggerIdentity.json", (ROOT / "tools" / "large_ref_root_census.py").read_text(encoding="utf-8"))
        self.assertIn("SHAPE_FILENAME = census.CMDLINE_SHAPE_FILENAME", validator_source)
        self.assertIn("_cross_validate_pair", validator_source)
        self.assertIn("_final_restat", validator_source)
        self.assertIn("--prefix-fd", source)
        trigger = source.index('python3 "${root_trigger_validator}"')
        refusal = source.index('cmdline_shape_refusal_found=1')
        self.assertLess(trigger, refusal)
        self.assertIn("release/ack prohibited", source)

    def test_runner_deadline_and_native_ack_are_required_for_fixture_success(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        self.assertIn("operation_deadline=", source)
        self.assertIn("--deadline-monotonic", source)
        self.assertIn("--ack-only", source)
        self.assertIn("--ack-name RootReleaseAck.json", source)
        self.assertIn("native root release acknowledgement was not accepted", source)
        self.assertLess(source.index("operation_deadline="), source.index("--deadline-monotonic"))
        self.assertLess(source.index("rendezvous_found=1"), source.index("ack_found=0"))

    def test_native_ack_and_protection_contract_is_separate_and_fail_closed(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        self.assertIn('kRootReleaseAckEvent =', source)
        self.assertIn('"large-ref-root-release-ack"', source)
        self.assertIn("BuildRootReleaseAckEvent", source)
        self.assertIn("[[nodiscard]] bool WaitForRootRelease", source)
        self.assertIn("bounded_hold_release_accepted", source)
        self.assertIn("if (WaitForRootRelease(*rendezvous))", source)
        begin = source.index("bool IsReadableProtection(")
        end = source.index("bool IsReadableRange(", begin)
        helper = source[begin:end]
        for token in (
            "PAGE_READONLY", "PAGE_READWRITE", "PAGE_WRITECOPY",
            "PAGE_EXECUTE_READ", "PAGE_EXECUTE_READWRITE",
            "PAGE_EXECUTE_WRITECOPY",
        ):
            self.assertIn(token, helper)
        self.assertIn("protection & ~static_cast<DWORD>(0xFFu)", helper)
        self.assertIn("IsReadableProtection(info.Protect)", source)
        self.assertIn("IsReadableProtection(region.Protect)", source)
        # Execute-only, PAGE_NOACCESS, guard, and unknown modifiers are not in
        # the allow-list; the helper must not regress into bit-test semantics.
        self.assertNotIn("PAGE_EXECUTE:\n", helper)
        self.assertIn("PAGE_GUARD", source)

    def test_native_main_module_attestation_is_exact_and_bounded(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        runner = RUNNER.read_text(encoding="utf-8")
        for token in (
            "GetModuleHandleW(nullptr)", "GetModuleFileNameW", "CreateFileW",
            "VirtualQuery", "MEM_IMAGE", "GetMappedFileNameW",
            "CreateFileMappingW", "SEC_IMAGE", "MapViewOfFile",
            "NtAreMappedFilesTheSame", "GetProcAddress", "comparisonStatus != 0",
            "UnmapViewOfFile", "CloseHandle(imageMapping)",
            "GetFinalPathNameByHandleW", "FILE_NAME_NORMALIZED",
            "VOLUME_NAME_DOS", "CompareStringOrdinal", "FILE_FLAG_OPEN_REPARSE_POINT",
            "GetFileInformationByHandle", "BCryptOpenAlgorithmProvider",
            "BCRYPT_SHA256_ALGORITHM", "BCryptHashData", "BCryptFinishHash",
            "BCryptDestroyHash", "BCryptCloseAlgorithmProvider",
            "GRASS_ORACLE_EXPECTED_MODULE_PATH", "GRASS_ORACLE_EXPECTED_MODULE_SIZE",
            "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID",
            "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256",
            "kSelectedProtonProfileId", "kSelectedProtonProfileSha256",
            "kNativeModuleAttestationFailed",
            "main-module-selected-proton-mapped-image-attested",
            "native-module-attestation-failed",
        ):
            self.assertIn(token, source)
        for token in (
            "kMaxModulePathCharacters", "kMaxAttestedModuleBytes",
            "kHashReadChunk", "FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE",
            "SameFileIdentity", "FinalDosPath", "DWORD propertyBytes = 0u",
            "reinterpret_cast<PUCHAR>(&hashObjectLength)",
            "propertyBytes != sizeof(hashObjectLength)",
            "reinterpret_cast<PUCHAR>(&hashLength)",
            "propertyBytes != sizeof(hashLength)",
        ):
            self.assertIn(token, source)
        hashing = source[source.index("bool ReadAndHashModule") : source.index("bool AttestExpectedMainModule")]
        self.assertIn("bool readFailed = false", hashing)
        self.assertIn("readFailed = true", hashing)
        self.assertIn("if (readFailed || remaining != 0u", hashing)
        normalization = source[source.index("bool NormalizeDosPath") : source.index("bool ReadEnvironmentWide")]
        for rejected in (
            "starts_with(L\"\\\\\\\\\")", "starts_with(L\"\\\\??\\\\\")",
            "component == L\"..\"", "component.back() == L'.'",
            "component.back() == L' '", "character == L'/'",
            "input.find(L'\\0')", "input.size() > kMaxModulePathCharacters",
        ):
            self.assertIn(rejected, normalization)
        self.assertIn('GRASS_ORACLE_EXPECTED_MODULE_PATH="${expected_module_path}"', runner)
        self.assertIn('GRASS_ORACLE_EXPECTED_MODULE_SIZE="${staged_module_size}"', runner)
        self.assertIn('staged_module_size="$(stat -Lc', runner)
        self.assertIn('overlay_game_canonical="$(realpath -e -- "${overlay_game}"', runner)
        self.assertIn('overlay_module_canonical="$(realpath -e -- "${overlay_game}/SkyrimSE.exe"', runner)
        self.assertIn("object_pairs_hook=no_duplicate_pairs", runner)
        self.assertIn('"--expected-module-size", str(expected_module_size)', runner)
        self.assertNotIn("expected_module_path", source[source.index("BuildAdmissionEvent") : source.index("void RunCapture")])

    def test_current_native_contract_rejects_historical_schema_and_overclaim(self) -> None:
        census = (ROOT / "tools" / "large_ref_root_census.py").read_text(encoding="utf-8")
        admission = (ROOT / "tools" / "validate_large_ref_admission.py").read_text(encoding="utf-8")
        refusal = (ROOT / "tools" / "validate_large_ref_refusal.py").read_text(encoding="utf-8")
        for source in (census, admission, refusal):
            self.assertIn("SCHEMA = 3", source)
        self.assertIn("ROOT_TRIGGER_SCHEMA = 3", census)
        self.assertIn("NATIVE_MODULE_RELATION", census)
        self.assertIn("linux-image-provenance-not-established", census)
        self.assertIn("native-module-attestation-failed", refusal)

    def test_historical_reported_path_contract_is_distinct_from_current_mapping(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        decision = (ROOT / "docs" / "decisions" / "0063-native-module-attestation-contract.md").read_text(encoding="utf-8")
        self.assertIn("main-module-selected-proton-mapped-image-attested", source)
        self.assertIn("Historical/superseded", decision)
        self.assertIn("ADR-0065", decision)
        self.assertIn("main-module-reported-path-current-file-attested", decision)
        self.assertIn("does not bind the already", source)
        self.assertIn("backing object", source)
        self.assertIn("loaded-image", decision)
        self.assertIn("Unknown", decision)
        self.assertNotIn("current-main-module-path-and-content-attested", source)
        self.assertNotIn("exact-staged-image", source)
        # The historical relation remains a held current-file path/hash fact;
        # the current selected-Proton mapping relation is a separate explicit
        # capability and must not be collapsed into that older wording.
        attestation = source[source.index("bool AttestExpectedMainModule") : source.index("void SetFailure")]
        self.assertIn("GetModuleFileNameW", attestation)
        self.assertIn("CreateFileW", attestation)
        self.assertNotIn("ReadProcessMemory", attestation)
        self.assertNotIn("GetModuleInformation", attestation)

    def test_native_mapping_success_requires_final_hash_revalidation(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        attestation = source[source.index("bool AttestExpectedMainModule") : source.index("void SetFailure")]
        compare = attestation.index("comparisonStatus != 0")
        final_hash = attestation.index("finalHashInitial", compare)
        final_identity = attestation.index("finalHashIdentity", final_hash)
        success = attestation.index("success = true", final_identity)
        self.assertLess(compare, final_hash)
        self.assertLess(final_hash, final_identity)
        self.assertLess(final_identity, success)
        self.assertGreaterEqual(attestation.count("ReadAndHashModule("), 2)
        self.assertIn("finalHashInitial.size != expectedSize", attestation)
        self.assertIn("finalAttestation.size != expectedSize", attestation)
        self.assertIn("SameFileIdentity(finalHashInitial, finalHashIdentity)", attestation)
        self.assertIn("FILE_SHARE_WRITE remains necessary", attestation)

    def test_runtime_mode_is_pretraversal_fail_closed_and_noexcept(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        self.assertIn('map-stability-unproven', source)
        self.assertIn('large-ref-merge-admission', source)
        self.assertIn('large-ref-merge-refusal', source)
        self.assertIn('large-ref-root-release-ack', source)
        self.assertIn('EmitRefusalEvent', source)
        for reason in (
            'kFullPluginCountMismatch', 'kLightPluginCountMismatch',
            'kPluginNameMismatch', 'kWorldspaceUnavailable',
            'kFixtureCellIdentityMismatch', 'kLargeRefDataUnreadable',
        ):
            self.assertIn(reason, source)
        self.assertIn('EmitAdmissionEvent', source)
        self.assertIn('void RunCapture() noexcept', source)
        self.assertIn('bool InstallLargeReferenceRuntimeCapture() noexcept', source)
        self.assertIn('IsReadableRange(', source)
        self.assertIn('FilenameEquals', source)
        self.assertNotIn('file->GetFilename()', source)
        self.assertIn('GetLoadedLightModCount()', source)
        self.assertLess(source.index('ValidateLoadedPlugins'), source.index('LookupByID<RE::TESWorldSpace>'))
        self.assertNotIn('ReadFullMap(', source)
        self.assertNotIn('for (const auto& entry : map)', source)

    def test_worldspace_token_parser_advances_once_per_hex_digit(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        begin = source.index("bool IsExactWorldspaceToken(")
        end = source.index("AdmissionPlan BuildAdmissionPlan", begin)
        parser = source[begin:end]
        self.assertIn("value.size() != 8u", parser)
        self.assertEqual(parser.count("parsed <<= 4u"), 1)
        self.assertIn("character >= '0' && character <= '9'", parser)

    def test_runtime_failure_fallback_is_literal_and_allocation_free(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        begin = source.index("void LogFailure(FailureReason reason) noexcept")
        end = source.index("void RunCapture() noexcept", begin)
        body = source[begin:end]
        self.assertIn("OutputDebugStringA", body)
        self.assertNotIn("SKSE::log", body)
        self.assertNotIn("fmt::", body)
        self.assertNotIn("std::string", body)
        self.assertNotIn("std::format", body)
        self.assertIn("FailureText(reason)", body)

    def test_map_gate_emits_admission_only_and_refusal_is_separate(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        map_gate = source.index("CommonLib's BSTHashMap")
        map_tail = source.index("} catch (const std::bad_alloc&)", map_gate)
        self.assertIn("EmitAdmissionEvent", source[map_gate:map_tail])
        self.assertNotIn("LogFailure(FailureReason::kMapStabilityUnproven)", source)
        refusal = source.index("BuildRefusalEvent")
        self.assertIn('expected_count', source[refusal:])
        self.assertIn('expected_index', source[refusal:])

    def test_root_release_path_is_exact_nonce_bound_before_win32_api(self) -> None:
        source = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        begin = source.index("bool IsReleasePath(")
        end = source.index("bool IsReadableProtection", begin)
        validator = source[begin:end]
        self.assertIn("std::string_view nonce", validator)
        self.assertIn("IsNonce(nonce)", validator)
        self.assertIn('constexpr std::string_view prefix = "root-release-"', validator)
        self.assertIn("component.starts_with(prefix)", validator)
        self.assertIn("component.empty()", validator)
        self.assertIn("component.back() == '.'", validator)
        self.assertIn("component.back() == ' '", validator)
        self.assertIn("componentBegin = separator + 1u", validator)
        self.assertNotIn('value.starts_with("Z:/")', validator)
        self.assertNotIn('find_first_of("\\\\/")', validator)
        self.assertIn("IsReleasePath(*releasePath, *nonce)", validator)
        self.assertIn('output.append(",\\\"windows_process_id\\\":");', source)

        runner = (ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh").read_text(encoding="utf-8")
        self.assertIn('release_name="root-release-${operation_nonce}"', runner)
        self.assertIn('GRASS_ORACLE_LARGE_REF_RELEASE_PATH="${release_path_windows}"', runner)
        self.assertIn("for _ in range(4):", runner)
        self.assertIn("os.lseek(fd, 0, os.SEEK_SET)", runner)
        self.assertIn('sleep "${OBSERVER_ROOT_RENDEZVOUS_SETTLE_SECONDS:-2}"', runner)
        launcher = (ROOT / "scripts" / "launch-headless-fixture.sh").read_text(encoding="utf-8")
        self.assertIn('exec python3 - "${profile_attestor}" "${profile_attestor_sha256}"', launcher)
        self.assertIn("O_NOFOLLOW", launcher)
        self.assertIn("O_CLOEXEC", launcher)
        self.assertNotIn('exec "${profile_attestor}"', launcher)
        self.assertNotIn("large-ref-merge-admission", launcher)

    def test_large_ref_profile_attestor_uses_pinned_in_memory_loader(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        helper = (ROOT / "scripts" / "observer-collision-prelaunch-setup.sh").read_text(
            encoding="utf-8"
        )
        expected = "d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd"
        self.assertIn(f'expected_profile_attestor_sha256="{expected}"', source)
        self.assertIn('profile_attestor_sha256="$(sha256sum "${profile_attestor}"', source)
        self.assertIn('profile_attestor_sha256}" != "${expected_profile_attestor_sha256}', source)
        self.assertIn("observer_collision_prelaunch_run_verified_profile", source)
        self.assertIn("observer_collision_prelaunch_child_capture_keep_fd", source)
        self.assertIn("O_NOFOLLOW | os.O_CLOEXEC", helper)
        self.assertNotIn('python3 "${profile_attestor}" --verify-only', source)
        self.assertNotIn('"${profile_attestor}" run cmd.exe /c exit', source)
        self.assertIn("bash -c", source)
        self.assertIn("OBSERVER_SENSITIVE_FDS=\"\"", source)

    def test_linux_census_is_test_only_oracle_infrastructure(self) -> None:
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        testing_gate = cmake.index("if(BUILD_TESTING)")
        self.assertNotIn("large_ref_root_census", cmake[:testing_gate])
        native = (ROOT / "src" / "LargeReferenceRuntimeCapture.cpp").read_text(encoding="utf-8")
        self.assertNotIn("large_ref_root_census", native)
        self.assertIn("add_test(", cmake[testing_gate:])
        self.assertIn("test_large_ref_root_census.py", cmake[testing_gate:])


if __name__ == "__main__":
    unittest.main()
