#!/usr/bin/env python3
"""Synthetic capture pairing and physical-payload tests; never launch Skyrim."""

from __future__ import annotations

import copy
import configparser
import importlib.util
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest import mock
from types import SimpleNamespace
import zlib

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("supplier_validator", ROOT / "tools/validate_land_supplier_v1.py")
V = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(V)
RUNNER_SPEC = importlib.util.spec_from_file_location("supplier_runner", ROOT / "tools/run_land_supplier_v1.py")
R = importlib.util.module_from_spec(RUNNER_SPEC)
RUNNER_SPEC.loader.exec_module(R)


def record(tag, payload, form_id=0, flags=0):
    return struct.pack("<4sIIIIHH", tag, len(payload), flags, form_id, 0, 44, 0) + payload


def steam_fixture(root):
    steam = root / "source-steam"
    pins = {}
    for arch in ("linux32", "linux64"):
        path = steam / arch / "steamclient.so"
        path.parent.mkdir(parents=True)
        path.write_bytes(b"synthetic Steam client " + arch.encode())
        pins[f"{arch}/steamclient.so"] = R.identity(path)["sha256"]
    return steam, pins


def fixture(*, requested=4, chunk=b"test", compressed=False, extended=False, case="-44,37"):
    cell, x, y = V.CASES[case]
    base = {"schema": 1, "mode": "land-supplier-v1", "contract": V.CONTRACT, "run_id": "synthetic-test", "target": {"worldspace_form_id": "0x0000003C", "cell_form_id": f"0x{cell:08X}", "x": x, "y": y}}
    def event(kind, **kwargs):
        return dict(copy.deepcopy(base), event=f"land-supplier-{kind}-v1", **kwargs)
    tes4 = record(b"TES4", b"")
    extension = struct.pack("<4sHI", b"XXXX", 4, len(chunk)) if extended else b""
    payload = extension + struct.pack("<4sH", b"VHGT", 0 if extended else len(chunk)) + chunk
    raw = struct.pack("<I", len(payload)) + zlib.compress(payload) if compressed else payload
    plugin = tes4 + record(b"LAND", raw, 0x28DF, 0x40000 if compressed else 0)
    land = {"pointer": "0x0000000000100000", "form_id": "0x000028DF", "data_flags": 1, "sources": [{"name": "Skyrim.esm"}]}
    file = {"pointer": "0x0000000000200000", "normalized_parent_name": "Skyrim.esm", "chunk_size": len(chunk), "form_offset": len(extension), "current_form": {"type": "LAND", "runtime_form_id": "0x000028DF"}}
    truncated = 0 < requested < len(chunk)
    copied = requested - 1 if truncated else len(chunk)
    start = event("start", original_image_sha256=V.IMAGE_SHA256, runtime_version="1.6.1170.0", plugins=[{"name": name} for name in V.STOCK_PLUGINS], code_windows=[{"rva": f"0x{rva:08X}", "size": size, "expected_sha256": digest, "actual_sha256": digest} for rva, (size, digest) in V.CODE_WINDOWS.items()])
    common = {"entry_id": 1, "thread_id": 10}
    seek = dict(common, seek_id=1, requested_offset=len(tes4), file=file)
    read = dict(common, read_id=1, callsite_rva="0x002A7F42", requested_size=requested, subrecord_tag="VHGT", file=file)
    events = [start, event("snapshot", reason="pre-visit", land=land), event("reader", phase="entry", ordinal=1, land=land, **common), event("seek", phase="entry", ordinal=2, **seek), event("seek", phase="return", ordinal=3, result=True, **seek), event("read", phase="entry", ordinal=4, **read), event("read", phase="return", ordinal=5, result=True, copied_size=copied, output_size=requested if truncated else copied, truncated=truncated, payload_sha256=V.hashlib.sha256(chunk[:copied]).hexdigest(), **read), event("reader", phase="return", ordinal=6, land=land, result=True, **common), event("snapshot", reason="attached", land=land), event("terminal", status="complete", reason="target-ready", reader_entries=1, reader_returns=1, seek_entries=1, seek_returns=1, read_entries=1, read_returns=1, successful_reads=1, overflow=False, logging_failure=False, active_target_readers=0)]
    events[-1]["observation_failure"] = False
    events[0]["cell_resolver_pin"] = copy.deepcopy(V.RESOLVER_PIN)
    events[-1]["cell_resolver_pin"] = copy.deepcopy(V.RESOLVER_PIN)
    events[-1]["cell_resolver"] = {"attempted": False, "invoked": False,
        "trigger": "typed-global-cell-lookup-null", "world_pointer": "0x0000000000000000",
        "tes_pointer": "0x0000000000000000", "returned_cell": None}
    for ordinal, item in enumerate(events, 1):
        item["ordinal"] = ordinal
    return [copy.deepcopy(item) for item in events], plugin


class SupplierCaptureTests(unittest.TestCase):
    def test_resolver_pins_and_unused_outcome_are_required(self):
        for location in (0, -1):
            for field in (None, *V.RESOLVER_PIN):
                events, _ = fixture()
                if field is None:
                    del events[location]["cell_resolver_pin"]
                else:
                    events[location]["cell_resolver_pin"][field] = None
                with self.assertRaisesRegex(V.CaptureError, "resolver pin"):
                    V.validate_events(events, "-44,37")
        for key, value in (("invoked", True), ("world_pointer", "0x0000000000000001"),
                           ("returned_cell", {}), ("trigger", "arbitrary")):
            events, _ = fixture()
            events[-1]["cell_resolver"][key] = value
            with self.assertRaises(V.CaptureError):
                V.validate_events(events, "-44,37")

    def test_resolved_cell_must_match_visited_cell(self):
        events, _ = fixture()
        result = {"lookup_kind": "typed-cell", "candidate_pointer": "0x0000000000300000",
            "observed_at_tick": 1, "form_id": "0x000018DF", "x": -44, "y": 37,
            "coordinate_pointer": "0x0000000000400000", "world_pointer": "0x0000000000500000",
            "world_form_id": "0x0000003C", "cell_flags": 0, "cell_state": 0}
        for key in ("predicate_result", "form_id_readable", "form_id_matches", "coordinate_pointer_readable",
                    "coordinates_readable", "coordinates_match", "world_pointer_readable",
                    "world_form_id_readable", "world_form_id_matches"):
            result[key] = True
        events[-1]["cell_resolver"] = {"attempted": True, "invoked": True,
            "trigger": "typed-global-cell-lookup-null", "world_pointer": result["world_pointer"],
            "tes_pointer": "0x0000000000600000", "returned_cell": result}
        for e in events:
            if e["event"] == "land-supplier-snapshot-v1":
                e["cell"] = {"pointer": result["candidate_pointer"], "form_id": result["form_id"]}
        V.validate_events(events, "-44,37")
        for key, value in (("x", -43), ("world_form_id", "0x0000003D"),
                           ("candidate_pointer", "0x0000000000300010"), ("predicate_result", False)):
            changed = copy.deepcopy(events)
            changed[-1]["cell_resolver"]["returned_cell"][key] = value
            with self.assertRaises(V.CaptureError):
                V.validate_events(changed, "-44,37")

    def test_both_targets_and_prefixed_log(self):
        for case in V.CASES:
            events, _ = fixture(case=case)
            raw = ("unrelated log line\n" + "\n".join("[time] [info] " + json.dumps(e) for e in events)).encode()
            summary = V.validate_events(V.parse_log(raw), case)
            self.assertEqual(summary["suppliers"][0]["source_file"], "Skyrim.esm")
            self.assertEqual(summary["validation"], "capture-consistency-only")

    def test_does_not_treat_success_flags_as_payload_evidence(self):
        events, _ = fixture(chunk=b"")
        with self.assertRaisesRegex(V.CaptureError, "no selected LAND"):
            V.validate_events(events, "-44,37")
        events, _ = fixture()
        events[4]["result"] = False
        with self.assertRaisesRegex(V.CaptureError, "precedes a successful seek"):
            V.validate_events(events, "-44,37")
        events, _ = fixture()
        events[6]["result"] = False
        events[6]["payload_sha256"] = None
        events[-1]["successful_reads"] = 0
        with self.assertRaisesRegex(V.CaptureError, "no selected LAND"):
            V.validate_events(events, "-44,37")

    def test_copy_accounting_full_zero_and_truncated_requests(self):
        for requested in (0, 2, 4, 8):
            events, _ = fixture(requested=requested)
            summary = V.validate_events(events, "-44,37")
            read = summary["suppliers"][0]["successful_reads"][0]
            self.assertEqual(read["copied_size"], 1 if requested == 2 else 4)
        events, _ = fixture(requested=8)
        events[6]["copied_size"] = 8
        with self.assertRaisesRegex(V.CaptureError, "copy accounting"):
            V.validate_events(events, "-44,37")

    def test_rejects_missing_reordered_cross_thread_or_forged_counts(self):
        for index, field, value in ((4, "ordinal", 4), (6, "thread_id", 11), (7, "entry_id", 2), (-1, "read_returns", 2), (-1, "overflow", True), (-1, "logging_failure", True), (-1, "active_target_readers", 1), (-1, "status", "refused"), (6, "payload_sha256", "bad"), (6, "result", 1)):
            with self.subTest(index=index, field=field):
                events, _ = fixture()
                events[index][field] = value
                with self.assertRaises(V.CaptureError):
                    V.validate_events(events, "-44,37")
        events, _ = fixture()
        del events[5:7]
        with self.assertRaises(V.CaptureError):
            V.validate_events(events, "-44,37")

    def test_rejects_false_identity_or_non_land_selection(self):
        for mutation in (lambda e: e[0].update(original_image_sha256="0" * 64), lambda e: e[0]["plugins"].reverse(), lambda e: e[0]["code_windows"][0].update(actual_sha256="0" * 64), lambda e: e[0]["code_windows"].append(e[0]["code_windows"][0]), lambda e: e[4]["file"]["current_form"].update(type="CELL"), lambda e: e[4]["file"].update(normalized_parent_name="Unknown.esm"), lambda e: e[3].update(run_id="different"), lambda e: e[5].update(callsite_rva="0x00000001")):
            events, _ = fixture()
            mutation(events)
            with self.assertRaises(V.CaptureError):
                V.validate_events(events, "-44,37")

    def test_read_return_cannot_reassign_source_metadata(self):
        for field, value in (("form_offset", 6), ("file_offset", 123), ("chunk_id", 99), ("chunk_size", 5), ("normalized_parent_name", "Update.esm"), ("current_form", {"type": "LAND", "runtime_form_id": "0x000028FD"})):
            events, _ = fixture()
            events[6]["file"][field] = value
            with self.assertRaisesRegex(V.CaptureError, "metadata changed during payload"):
                V.validate_events(events, "-44,37")

    def test_duplicate_json_keys_and_missing_terminal(self):
        with self.assertRaises(V.CaptureError):
            V.parse_log(b'{"event":"land-supplier-start-v1","schema":1,"schema":2}')
        events, _ = fixture()
        with self.assertRaisesRegex(V.CaptureError, "terminal"):
            V.validate_events(events[:-1], "-44,37")

    def test_interleaved_threads_and_nested_same_thread_readers(self):
        for nested in (False, True):
            events, _ = fixture()
            first = copy.deepcopy(events[2:8])
            second = copy.deepcopy(first)
            for item in second:
                item["entry_id"] = 2
                item["thread_id"] = 10 if nested else 20
            middle = ([first[0], *second, *first[1:]] if nested else
                      [item for pair in zip(first, second) for item in pair])
            events = [events[0], events[1], *middle, events[-2], events[-1]]
            for ordinal, item in enumerate(events, 1):
                item["ordinal"] = ordinal
            for counter in ("reader_entries", "reader_returns", "seek_entries", "seek_returns", "read_entries", "read_returns", "successful_reads"):
                events[-1][counter] = 2
            summary = V.validate_events(events, "-44,37")
            self.assertEqual(len(summary["suppliers"]), 2)

    def test_exact_physical_payload_join_compressed_and_extended(self):
        for compressed in (False, True):
            for extended in (False, True):
                for requested in (0, 2, 8):
                    events, plugin = fixture(compressed=compressed, extended=extended, requested=requested)
                    with tempfile.TemporaryDirectory() as directory:
                        root = Path(directory)
                        (root / "Data").mkdir()
                        (root / "Data/Skyrim.esm").write_bytes(plugin)
                        summary = V.bind_payloads(V.validate_events(events, "-44,37"), root)
                        self.assertEqual(summary["suppliers"][0]["physical_record"]["matching_subrecord_reads"], 1)

    def test_physical_join_rejects_wrong_offset_payload_and_form_id(self):
        for mutation in (lambda s: s["suppliers"][0].update(requested_seek_offset=25), lambda s: s["suppliers"][0].update(selected_runtime_form_id="0x000028FD"), lambda s: s["suppliers"][0]["successful_reads"][0].update(sha256="a" * 64), lambda s: s["suppliers"][0]["successful_reads"][0].update(form_offset=1)):
            events, plugin = fixture(compressed=True)
            with tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / "Data").mkdir()
                (root / "Data/Skyrim.esm").write_bytes(plugin)
                summary = V.validate_events(events, "-44,37")
                mutation(summary)
                with self.assertRaises(V.CaptureError):
                    V.bind_payloads(summary, root)

    def test_malformed_compressed_and_extended_records(self):
        for payload in (b"abc", struct.pack("<I", 9) + zlib.compress(b"abc"), struct.pack("<I", 3) + zlib.compress(b"abc") + b"trailing", struct.pack("<I", 3) + zlib.compress(b"abcdef"), struct.pack("<I", 3000000)):
            with tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "bad.esm"
                path.write_bytes(record(b"LAND", payload, flags=0x40000))
                with self.assertRaises(V.CaptureError):
                    V.read_record(path, 0, b"LAND")
        for payload in (b"VHGT", struct.pack("<4sHI", b"XXXX", 4, 10), struct.pack("<4sH", b"VHGT", 10) + b"x"):
            with self.assertRaises(V.CaptureError):
                V.chunks(payload)


class SupplierRunnerConfigTests(unittest.TestCase):
    def test_private_sdk_paths_require_exact_pinned_readonly_source_links(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "home").mkdir(mode=0o700)
            steam, pins = steam_fixture(root)
            with mock.patch.object(R, "STEAM", steam), mock.patch.object(R, "STEAM_PINS", pins):
                records = R.stage_steam_sdk_links(root)
                self.assertEqual({r["path"] for r in records}, {"home/.steam/sdk32/steamclient.so", "home/.steam/sdk64/steamclient.so"})
                R.verify_steam_sdk_links(root, records)
                with self.assertRaises(R.Refusal):
                    R.verify_steam_sdk_links(root, records + [records[0]])
                entry = records[0]
                link = root / entry["path"]
                original = Path(entry["source"])
                self.assertTrue(link.is_symlink())
                link.unlink()
                link.write_bytes(original.read_bytes())
                with self.assertRaises(R.Refusal):
                    R.verify_steam_sdk_links(root, records)
                link.unlink()
                alternate = root / "other-client.so"
                alternate.write_bytes(original.read_bytes())
                link.symlink_to(alternate)
                with self.assertRaises(R.Refusal):
                    R.verify_steam_sdk_links(root, records)
                link.unlink()
                link.symlink_to(original)
                original.write_bytes(b"changed synthetic client")
                with self.assertRaises(R.Refusal):
                    R.verify_steam_sdk_links(root, records)

    def test_only_absent_patch_reference_is_removed(self):
        original = (ROOT / "config/test/Skyrim.ini").read_bytes()
        derived, facts = R.experiment_ini(original, set(R.ARCHIVES), False)
        self.assertEqual(derived, original.replace(b", Skyrim - Patch.bsa", b"", 1))
        self.assertEqual(facts["removed_archives"], ["Skyrim - Patch.bsa"])
        self.assertEqual(R.archive_names(derived.decode()), set(R.ARCHIVES))
        unchanged, facts = R.experiment_ini(derived, set(R.ARCHIVES), False)
        self.assertEqual(unchanged, derived)
        self.assertEqual(facts["removed_archives"], [])
        with self.assertRaises(R.Refusal):
            R.experiment_ini(original, set(R.ARCHIVES), True)

    def test_missing_extra_and_unexpected_archive_configuration_is_rejected(self):
        original = (ROOT / "config/test/Skyrim.ini").read_bytes()
        for archive_set in (set(R.ARCHIVES[1:]), set(R.ARCHIVES) | {"Extra.bsa"}):
            with self.assertRaises(R.Refusal):
                R.experiment_ini(original, archive_set, False)
        with self.assertRaises(R.Refusal):
            R.experiment_ini(original.replace(b", Skyrim - Patch.bsa", b",Skyrim - Patch.bsa"), set(R.ARCHIVES), False)
        with self.assertRaises((R.Refusal, configparser.Error)):
            R.experiment_ini(b"not an INI", set(R.ARCHIVES), False)

    def test_stage_applies_and_verifies_derived_config_without_launching(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            private = root / "private"
            private.mkdir(mode=0o700)
            game = root / "source-game"
            (game / "Data").mkdir(parents=True)
            for name in R.ARCHIVES:
                path = game / "Data" / name
                path.write_bytes(b"synthetic archive placeholder")
            masters = {}
            for name in R.MASTERS:
                path = game / "Data" / name
                path.write_bytes(b"synthetic master " + name.encode())
                masters[name] = R.identity(path)["sha256"]
            dll, address = root / "probe.dll", root / "address.bin"
            dll.write_bytes(b"synthetic probe placeholder")
            address.write_bytes(b"synthetic address library placeholder")
            args = SimpleNamespace(run_root=private / "synthetic-config", case="18df", game_root=game, timeout=150, prefix_timeout=90, dll=dll, dll_sha256=R.identity(dll)["sha256"], address_library=address)
            steam, steam_pins = steam_fixture(root)
            original = (ROOT / "config/test/Skyrim.ini").read_bytes()
            with mock.patch.object(R, "PRIVATE", private), mock.patch.object(R, "host_inputs", return_value=[]), mock.patch.object(R, "RUNTIME_FILES", {}), mock.patch.object(R, "MASTERS", masters), mock.patch.object(R, "ADDRESS_SHA", R.identity(address)["sha256"]), mock.patch.object(R, "STEAM", steam), mock.patch.object(R, "STEAM_PINS", steam_pins), mock.patch.object(R.subprocess, "Popen", side_effect=AssertionError("test must never launch a process")):
                result = R.stage(args)
                self.assertFalse(result["runtime_launched"])
                staged = args.run_root / "config/Skyrim.ini"
                self.assertNotIn("Skyrim - Patch.bsa", R.archive_names(staged.read_text()))
                R.verify_stage(args.run_root)
                staged.write_bytes(original)
                with self.assertRaises(R.Refusal):
                    R.verify_stage(args.run_root)
            self.assertEqual((ROOT / "config/test/Skyrim.ini").read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
