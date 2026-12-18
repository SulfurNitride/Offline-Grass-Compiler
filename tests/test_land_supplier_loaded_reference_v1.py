#!/usr/bin/env python3
"""Synthetic arithmetic/domain/capture controls. No proprietary inputs or game."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("land_loaded_reference", ROOT / "tools/land_supplier_loaded_reference_v1.py")
R = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = R
SPEC.loader.exec_module(R)


def subrecord(tag, data, extended=False):
    prefix = struct.pack("<4sHI", b"XXXX", 4, len(data)) if extended else b""
    return prefix + struct.pack("<4sH", tag.encode(), 0 if extended else len(data)) + data


def vhgt(base=0.0, deltas=None):
    return struct.pack("<f1089b3x", base, *(deltas if deltas is not None else [0] * 1089))


def layer(tag="ATXT", quadrant=0, index=0, reserved=0):
    return subrecord(tag, struct.pack("<IBBH", 0, quadrant, reserved, index))


def vtxt(*entries):
    return subrecord("VTXT", b"".join(struct.pack("<HHI", position, 0, opacity_bits)
                                     for position, opacity_bits in entries))


def payload(*extra, flags=1, heights=None):
    return subrecord("DATA", struct.pack("<I", flags)) + subrecord("VHGT", heights or vhgt()) + b"".join(extra)


def record(tag, data, form_id=0, flags=0):
    if flags & 0x40000:
        data = struct.pack("<I", len(data)) + zlib.compress(data)
    return struct.pack("<4sIIIIHH", tag.encode(), len(data), flags, form_id, 0, 44, 0) + data


def unpack_float(bits):
    return struct.unpack("<f", struct.pack("<I", bits))[0]


def capture_fixture(data=None, data_flags=1, alpha_plane=None):
    """Flat zero heights/alpha expected independently of the implementation."""
    data = data if data is not None else payload()
    tes4 = record("TES4", b"")
    plugin = tes4 + record("LAND", data, 0x28DF)
    base = {"schema": 1, "mode": "land-supplier-v1", "contract": R.V.CONTRACT,
            "run_id": "synthetic-loaded-reference", "target": {"worldspace_form_id": "0x0000003C",
            "cell_form_id": "0x000018DF", "x": -44, "y": 37}}

    def event(kind, **kw):
        return dict(copy.deepcopy(base), event=f"land-supplier-{kind}-v1", **copy.deepcopy(kw))

    land = {"pointer": "0x0000000000100000", "form_id": "0x000028DF",
            "parent_cell": "0x0000000000300000", "loaded_data": "0x0000000000400000",
            "data_flags": f"0x{data_flags:08X}", "height_sha256": hashlib.sha256(bytes(4624)).hexdigest(),
            "alpha_sha256": hashlib.sha256(alpha_plane if alpha_plane is not None else bytes(6936)).hexdigest(),
            "height_offset_bits": "0x00000000"}
    cell = {"pointer": land["parent_cell"], "form_id": "0x000018DF", "state": 7}
    file = {"pointer": "0x0000000000200000", "normalized_parent_pointer": "0x0000000000200000",
            "normalized_parent_name": "Skyrim.esm", "file_offset": len(tes4), "form_offset": 0,
            "chunk_id": 0, "chunk_size": 0, "current_form": {"type": "LAND", "runtime_form_id": "0x000028DF"}}
    pair = {"entry_id": 1, "thread_id": 10}
    events = [event("start", original_image_sha256=R.V.IMAGE_SHA256, runtime_version="1.6.1170.0",
                    plugins=[{"name": name} for name in R.V.STOCK_PLUGINS],
                    code_windows=[{"rva": f"0x{rva:08X}", "size": size,
                                   "expected_sha256": sha, "actual_sha256": sha}
                                  for rva, (size, sha) in R.V.CODE_WINDOWS.items()]),
              event("snapshot", reason="pre-visit", cell=cell, land=land),
              event("reader", phase="entry", land={key: value for key, value in land.items()
                                                    if key not in ("height_sha256", "alpha_sha256", "height_offset_bits")},
                    initial_alpha_sha256=hashlib.sha256(bytes(6936)).hexdigest(), mxcsr="0x00001F80", **pair),
              event("seek", phase="entry", seek_id=2, requested_offset=len(tes4), file=file, **pair),
              event("seek", phase="return", seek_id=2, requested_offset=len(tes4), file=file, result=True, **pair)]
    count = 0
    sites = {"VHGT": 0x2A7F42, "BTXT": 0x2A87F1, "ATXT": 0x2A88F5, "VTXT": 0x2A874B}
    for offset, (tag, chunk) in R.V.chunks(data).items():
        if tag not in sites:
            continue
        count += 1
        current = dict(file, form_offset=offset, chunk_size=len(chunk), chunk_id=int.from_bytes(tag.encode(), "little"))
        common = dict(pair, read_id=2 + count, callsite_rva=f"0x{sites[tag]:08X}",
                      requested_size=len(chunk), subrecord_tag=tag, file=current)
        events += [event("read", phase="entry", **common),
                   event("read", phase="return", result=True, copied_size=len(chunk), output_size=len(chunk),
                         truncated=False, payload_sha256=hashlib.sha256(chunk).hexdigest(), **common)]
    events += [event("reader", phase="return", land=land, result=True, mxcsr="0x00001F80",
                     alpha_repair_called=False, **pair),
               event("snapshot", reason="attached", cell=cell, land=dict(land, data_flags=f"0x{data_flags | 8:08X}")),
               event("terminal", status="complete", reason="target-ready", reader_entries=1, reader_returns=1,
                     seek_entries=1, seek_returns=1, read_entries=count, read_returns=count, successful_reads=count,
                     overflow=False, logging_failure=False, observation_failure=False, active_target_readers=0)]
    for event in (events[0], events[-1]):
        event["cell_resolver_pin"] = copy.deepcopy(R.V.RESOLVER_PIN)
    events[-1]["cell_resolver"] = {
        "attempted": False, "invoked": False, "trigger": "typed-global-cell-lookup-null",
        "world_pointer": "0x0000000000000000", "tes_pointer": "0x0000000000000000", "returned_cell": None,
    }
    for ordinal, e in enumerate(events, 1):
        e["ordinal"] = ordinal
    return events, plugin


class HeightReferenceTests(unittest.TestCase):
    def test_flat_positive_and_negative_heights_center_to_exact_zero(self):
        for base in (0.0, -0.0, 100.0, -2311.0, float(R.MAX_ACCUMULATOR)):
            result = R.reconstruct_heights(vhgt(base))
            self.assertEqual(result.plane, bytes(4624))
            self.assertEqual(unpack_float(result.offset_bits), base * 8)
            self.assertEqual(unpack_float(result.minimum_bits), base * 8)
            self.assertEqual(result.minimum_bits, result.maximum_bits)

    def test_row_reset_uses_previous_row_first_height(self):
        deltas = [0] * 1089
        deltas[0], deltas[1], deltas[33] = 2, 3, 4
        result = R.reconstruct_heights(vhgt(100.0, deltas))
        values = struct.unpack("<1156f", result.plane)
        self.assertEqual(unpack_float(result.offset_bits), 832.0)
        self.assertEqual(values[0:2], (-16.0, 8.0))
        self.assertEqual(values[17], 16.0)

    def test_quadrant_order_and_duplicated_seams(self):
        # Absolute grid value before scaling = 2*row+column, maximum96.
        deltas = [1] * 1089
        for row in range(33):
            deltas[row * 33] = 2 if row else 0
        result = R.reconstruct_heights(vhgt(0.0, deltas))
        values = struct.unpack("<1156f", result.plane)
        self.assertEqual(unpack_float(result.offset_bits), 384.0)
        self.assertEqual([values[q * 289] for q in range(4)], [-384.0, -256.0, -128.0, 0.0])
        self.assertEqual(values[16], values[289])
        self.assertEqual(values[272], values[2 * 289])
        self.assertEqual(values[288], values[3 * 289])
        self.assertEqual(values[-1], 384.0)

    def test_ordered_extrema_are_not_independent_minimum_and_maximum(self):
        # Strictly decreasing entire33x33 grid: -index. The first q0 vertex
        # updates only minimum. First maximum update is q1/p0, absolute-128.
        deltas = [-1] * 1089
        for row in range(33):
            deltas[row * 33] = -33 if row else 0
        result = R.reconstruct_heights(vhgt(0.0, deltas))
        self.assertEqual(unpack_float(result.minimum_bits), -8704.0)
        self.assertEqual(unpack_float(result.maximum_bits), -128.0)
        self.assertEqual(unpack_float(result.offset_bits), -4416.0)
        self.assertEqual(struct.unpack_from("<f", result.plane)[0], 4416.0)

    def test_height_domain_refuses_fractional_nonfinite_oversize_and_accumulator_escape(self):
        for base in (0.5, -0.5, float("nan"), float("inf"), float("-inf"), 2.0 ** 28):
            with self.subTest(base=base), self.assertRaises(R.ReferenceRefusal):
                R.reconstruct_heights(vhgt(base))
        for data in (b"", vhgt()[:-1], vhgt() + b"x"):
            with self.assertRaisesRegex(R.ReferenceRefusal, "1096"):
                R.reconstruct_heights(data)
        delta = [0] * 1089
        delta[0] = 1
        with self.assertRaisesRegex(R.ReferenceRefusal, "accumulator"):
            R.reconstruct_heights(vhgt(float(R.MAX_ACCUMULATOR), delta))


class AlphaQuantizationTests(unittest.TestCase):
    def test_fixed_quantization_and_subnormal_controls(self):
        for bits, expected in ((0, 0), (0x80000000, 0), (1, 0), (0x007FFFFF, 0),
                               (0x3F000000, 127), (0x3F400000, 191), (0x3F800000, 255),
                               (0x3B808080, 0), (0x3B808081, 1),
                               (0x3F008080, 127), (0x3F008081, 128)):
            with self.subTest(bits=bits):
                self.assertEqual(R.quantize_alpha_bits(bits), expected)

    def test_rounding_boundaries_against_separate_host_binary32_control(self):
        # Each product has at most32 significand bits, so binary64 multiplication
        # is exact before the independent pack/unpack nearest-even barrier.
        for boundary in range(1, 255):
            center = struct.unpack("<I", struct.pack("<f", boundary / 255))[0]
            for bits in (center - 1, center, center + 1):
                product = struct.unpack("<f", struct.pack("<f", unpack_float(bits) * 255))[0]
                self.assertEqual(R.quantize_alpha_bits(bits), int(product))

    def test_alpha_nonfinite_negative_and_above_one_refused(self):
        for bits in (0x80000001, 0xBF000000, 0x3F800001, 0x7F800000, 0x7FC00000, 0xFF800000, -1, 2**32):
            with self.subTest(bits=bits), self.assertRaises(R.ReferenceRefusal):
                R.quantize_alpha_bits(bits)


class PayloadReferenceTests(unittest.TestCase):
    def test_exact_sparse_six_byte_stride_five_settable_layers_and_missing_alpha_zero(self):
        plain = R.predict_payload(payload())
        self.assertEqual(plain.alpha, bytes(6936))
        sparse = R.predict_payload(payload(layer(quadrant=3, index=1), vtxt((17, 0x3F400000)),
                                           layer(quadrant=3, index=4), vtxt((17, 0x3F800000)), flags=5))
        expected = bytearray(6936)
        expected[(3 * 289 + 17) * 6 + 1] = 191
        expected[(3 * 289 + 17) * 6 + 4] = 255
        self.assertEqual(sparse.alpha, bytes(expected))
        self.assertEqual(sparse.height.plane, bytes(4624))

    def test_required_shape_and_unsupported_fields_refused(self):
        cases = [b"", subrecord("VHGT", vhgt()), subrecord("DATA", struct.pack("<I", 1)),
                 payload(subrecord("DATA", struct.pack("<I", 1))), payload(subrecord("VHGT", vhgt())),
                 payload(subrecord("MPCD", b"unknown")), payload(flags=0), payload(flags=0x101),
                 payload(subrecord("VNML", b"short")), payload(subrecord("VCLR", b"short")),
                 subrecord("VHGT", vhgt()) + subrecord("DATA", struct.pack("<I", 1))]
        for data in cases:
            with self.subTest(length=len(data)), self.assertRaises((R.ReferenceRefusal, R.V.CaptureError)):
                R.predict_payload(data)

    def test_duplicate_or_noncanonical_alpha_refused(self):
        cases = [
            (layer("BTXT"), layer("BTXT")),
            (layer(), vtxt((0, 0)), layer(), vtxt((1, 0))),
            (layer(), vtxt((0, 0), (0, 0x3F800000))),
            (layer(), vtxt((0, 0)), vtxt((1, 0))),
            (layer(),), (vtxt((0, 0)),),
            (layer(index=5), vtxt((0, 0))), (layer(index=6), vtxt((0, 0))),
            (layer(quadrant=4), vtxt((0, 0))),
            (layer(reserved=1), vtxt((0, 0))), (layer(), vtxt((289, 0))),
            (layer(), vtxt((0, 0x7FC00000))),
        ]
        for parts in cases:
            with self.subTest(parts=parts), self.assertRaises(R.ReferenceRefusal):
                R.predict_payload(payload(*parts, flags=5))
        with self.assertRaisesRegex(R.ReferenceRefusal, "alpha bit clear"):
            R.predict_payload(payload(layer(), vtxt((0, 0))))

    def test_vtxt_unused_two_bytes_do_not_change_setter_inputs(self):
        expected = R.predict_payload(payload(layer(), vtxt((17, 0x3F400000)), flags=5))
        for unused in (1, 24, 2640, 65535):
            value = R.predict_payload(payload(layer(), subrecord("VTXT", struct.pack("<HHI", 17, unused, 0x3F400000)), flags=5))
            self.assertEqual(value.alpha, expected.alpha)

    def test_physical_binding_compression_extended_size_and_raw_header_refusal(self):
        data = subrecord("DATA", struct.pack("<I", 1)) + subrecord("VHGT", vhgt(), extended=True)
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "synthetic.esm"
            for flags in (0, 0x40000):
                path.write_bytes(record("LAND", data, 0x1234, flags))
                prediction = R.predict_record(path, 0, 0x1234)
                self.assertEqual(prediction["planes"]["height_sha256"], hashlib.sha256(bytes(4624)).hexdigest())
                self.assertEqual(prediction["source"]["raw_form_id"], "0x00001234")
                self.assertEqual(prediction["source"]["plugin_sha256"], hashlib.sha256(path.read_bytes()).hexdigest())
                with self.assertRaisesRegex(R.ReferenceRefusal, "FormID"):
                    R.predict_record(path, 0, 0x1235)
            for flags in (0x20, 0x1000, 0x4000):
                path.write_bytes(record("LAND", data, 0x1234, flags))
                with self.assertRaisesRegex(R.ReferenceRefusal, "physical LAND unsupported"):
                    R.predict_record(path, 0)


class CaptureComparisonTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        (self.root / "Data").mkdir()
        self.events, plugin = capture_fixture()
        (self.root / "Data/Skyrim.esm").write_bytes(plugin)

    def tearDown(self):
        self.temporary.cleanup()

    def test_validated_physical_reader_and_attached_arrays_match(self):
        result = R.compare_events(self.events, "-44,37", self.root)
        self.assertEqual(result["status"], "match")
        self.assertEqual(result["capture_validation"], "capture-consistency-and-physical-payload-match")
        self.assertEqual([c["snapshot"] for c in result["comparisons"]], ["reader-return", "attached"])

    def test_static_provenance_and_ordinary_data_read_boundary(self):
        prediction = R.predict_record(self.root / "Data/Skyrim.esm", 24, 0x28DF)
        comparison = R.compare_events(self.events, "-44,37", self.root)
        self.assertEqual(prediction["static_evidence"], comparison["static_evidence"])
        evidence = prediction["static_evidence"]
        self.assertEqual(evidence["reader_assembly"]["rea_evidence_id"], R.READER_ASSEMBLY)
        self.assertEqual(evidence["objdump_manifest_sha256"], R.ALPHA_STATIC_MANIFEST)
        self.assertEqual(evidence["alpha_zero_import"]["manifest_sha256"], R.ALPHA_ZERO_IMPORT_EVIDENCE)
        self.assertEqual([w["bytes_sha256"] for w in evidence["objdump_windows"]],
                         [R.ALPHA_INITIALIZATION_EVIDENCE, R.ALPHA_SETTER_EVIDENCE])
        scope = comparison["read_evidence_scope"]
        self.assertEqual(scope, prediction["read_evidence_scope"])
        self.assertIs(scope["ordinary_data_admission_observed"], False)
        self.assertIs(scope["ordinary_data_copy_observed"], False)
        self.assertEqual(scope["runtime_source_data_flags_equality_mask"], "0x00000007")
        self.assertEqual({e["subrecord_tag"] for e in self.events if "subrecord_tag" in e}, {"VHGT"})
        self.assertEqual(comparison["status"], "match")

    def test_sparse_alpha_match_requires_complete_header_and_position_reads(self):
        sparse = payload(layer(quadrant=2, index=4), vtxt((288, 0x3F400000)), flags=5)
        alpha = bytearray(6936)
        alpha[(2 * 289 + 288) * 6 + 4] = 191
        original, plugin = capture_fixture(sparse, data_flags=5, alpha_plane=bytes(alpha))
        (self.root / "Data/Skyrim.esm").write_bytes(plugin)
        self.assertEqual(R.compare_events(original, "-44,37", self.root)["status"], "match")
        for missing in ("ATXT", "VTXT"):
            events = [copy.deepcopy(e) for e in original if e.get("subrecord_tag") != missing]
            for ordinal, event in enumerate(events, 1):
                event["ordinal"] = ordinal
            for counter in ("read_entries", "read_returns", "successful_reads"):
                events[-1][counter] -= 1
            with self.subTest(missing=missing), self.assertRaisesRegex(R.ReferenceRefusal, "complete unique"):
                R.compare_events(events, "-44,37", self.root)

    def test_each_hash_and_offset_mismatch_is_reported_without_calibrating_prediction(self):
        for index in (-3, -2):
            for field, value in (("height_sha256", "0" * 64), ("alpha_sha256", "1" * 64),
                                 ("height_offset_bits", "0x80000000")):
                events = copy.deepcopy(self.events)
                events[index]["land"][field] = value
                result = R.compare_events(events, "-44,37", self.root)
                self.assertEqual(result["status"], "mismatch")
                self.assertEqual(result["expected"]["height_offset_bits"], "0x00000000")

    def test_identity_flags_missing_snapshot_and_failed_reader_refused(self):
        mutations = [
            lambda e: e[-2]["cell"].update(form_id="0x000018FD"),
            lambda e: e[-2]["cell"].update(state=6),
            lambda e: e[-2]["land"].update(loaded_data="0x0000000000500000"),
            lambda e: e[2]["land"].update(data_flags="0x00000009"),
            lambda e: e[2]["land"].update(data_flags="0x00000401"),
            lambda e: e[-2]["land"].update(form_id="0x00001234"),
            lambda e: e[-3].update(result=False),
            lambda e: e[-2].update(reason="pre-visit"),
            lambda e: e[-2]["land"].pop("height_offset_bits"),
            lambda e: e[-1].update(status="refused"),
        ]
        for mutation in mutations:
            events = copy.deepcopy(self.events)
            mutation(events)
            with self.assertRaises((R.ReferenceRefusal, R.V.CaptureError)):
                R.compare_events(events, "-44,37", self.root)

    def test_raw_payload_mismatch_and_partial_read_refused(self):
        events = copy.deepcopy(self.events)
        events[6]["payload_sha256"] = "0" * 64
        with self.assertRaisesRegex(R.V.CaptureError, "payload bytes differ"):
            R.compare_events(events, "-44,37", self.root)
        events = copy.deepcopy(self.events)
        events[5]["requested_size"] = events[6]["requested_size"] = 8
        events[6].update(copied_size=7, output_size=8, truncated=True,
                         payload_sha256=hashlib.sha256(vhgt()[:7]).hexdigest())
        with self.assertRaisesRegex(R.ReferenceRefusal, "complete unique VHGT"):
            R.compare_events(events, "-44,37", self.root)

    def test_mxcsr_sticky_flags_allowed_and_unobserved_or_unsupported_environment_refused(self):
        events = copy.deepcopy(self.events)
        events[2]["mxcsr"], events[-3]["mxcsr"] = "0x00001F81", "0x00001FBF"
        self.assertEqual(R.compare_events(events, "-44,37", self.root)["status"], "match")
        for index in (2, -3):
            for value in (None, "0x00003F80", "0x00005F80", "0x00007F80", "0x00001FC0",
                          "0x00009F80", "0x00001F00", "0x00011F80"):
                events = copy.deepcopy(self.events)
                if value is None:
                    events[index].pop("mxcsr")
                else:
                    events[index]["mxcsr"] = value
                with self.subTest(index=index, mxcsr=value), self.assertRaises((R.ReferenceRefusal, R.V.CaptureError)):
                    R.compare_events(events, "-44,37", self.root)

    def test_unobserved_or_nonzero_alpha_entry_and_repair_path_refused(self):
        mutations = [lambda e: e[2].pop("initial_alpha_sha256"),
                     lambda e: e[2].update(initial_alpha_sha256="1" * 64),
                     lambda e: e[-3].pop("alpha_repair_called"),
                     lambda e: e[-3].update(alpha_repair_called=True)]
        for mutation in mutations:
            events = copy.deepcopy(self.events)
            mutation(events)
            with self.assertRaisesRegex(R.ReferenceRefusal, "alpha"):
                R.compare_events(events, "-44,37", self.root)

    def test_cli_predict_compare_and_refusal_exit_codes(self):
        tool = ROOT / "tools/land_supplier_loaded_reference_v1.py"
        prediction = subprocess.run([sys.executable, str(tool), "predict", str(self.root / "Data/Skyrim.esm"),
                                     "--header-offset", "24", "--form-id", "0x28df"], capture_output=True, text=True)
        self.assertEqual(prediction.returncode, 0, prediction.stdout + prediction.stderr)
        self.assertEqual(json.loads(prediction.stdout)["status"], "prediction")
        log = self.root / "capture.log"
        log.write_text("\n".join(json.dumps(e) for e in self.events))
        command = [sys.executable, str(tool), "compare", str(log), "--case=-44,37", "--game-root", str(self.root)]
        comparison = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(comparison.returncode, 0, comparison.stdout + comparison.stderr)
        self.assertEqual(json.loads(comparison.stdout)["status"], "match")
        self.events[-2]["land"]["height_offset_bits"] = "0x80000000"
        log.write_text("\n".join(json.dumps(e) for e in self.events))
        comparison = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(comparison.returncode, 1)
        self.events[-1]["status"] = "refused"
        log.write_text("\n".join(json.dumps(e) for e in self.events))
        comparison = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(comparison.returncode, 2)


if __name__ == "__main__":
    unittest.main()
