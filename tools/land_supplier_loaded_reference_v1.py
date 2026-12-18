#!/usr/bin/env python3
"""Bounded LAND loaded-plane reference; neither supplier policy nor a compiler.

Predict one physical LAND record, or compare predictions to a completed supplier
capture after validating its call pairs and source-bound plane-contributing
subrecord reads. Runtime DATA flag bits0..2 must equal the source DATA bits;
ordinary-reader DATA admission/copy is not observed. Output contains hashes
and scalar metadata, never game-derived byte arrays.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import struct
import sys


_SPEC = importlib.util.spec_from_file_location(
    "_land_supplier_capture_validator_v1", Path(__file__).with_name("validate_land_supplier_v1.py"))
V = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(V)

REFERENCE = "ogc-land-supplier-loaded-reference-v1"
DOMAIN = "integral-vhgt-canonical-alpha-v1"
LIMIT = 2 * 1024 * 1024
HEIGHT_COUNT = 4 * 289
ALPHA_COUNT = HEIGHT_COUNT * 6
# Restrict every accumulator and its *8 value to exactly representable binary32
# integers, also well inside the native CVTTSS2SI/SHL signed-int32 domain.
MAX_ACCUMULATOR = 1 << 21
READER_ASSEMBLY = "ev_d12191f88c8e7842558c7ed530f4955922712553510cff23b07d5cb8b637ad4b"
# Independent GNU objdump 2.47 instruction windows on the same REA-derived PE,
# SHA256 d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b.
# These are static byte-window digests, not REA IDs or runtime observations.
# Retained manifest: captures/private/20261009-land-supplier-probe/
# loaded-planes-objdump-evidence.json, SHA256 below.
ALPHA_STATIC_MANIFEST = "396b1c634ed1710bedc81bfbb02459ea1cef91db0bf3b780622249736f813bce"
ALPHA_INITIALIZATION_EVIDENCE = "ccb323e472c7721833d5f1ce3b9508704ba0b1eb8b62b8841c523864beb7a634"
ALPHA_SETTER_EVIDENCE = "25cb020fd620c85f5096d667305485853dff7b70fec93643fb22dcbb73aad486"
# alpha-zero-import.json maps thunk153CF48 -> IAT174F9F8 ->
# VCRUNTIME140.dll!memset on the same pinned image.
ALPHA_ZERO_IMPORT_EVIDENCE = "e2e0f32463427104ad3fd29863f4870c5f06f51094e0dea1e302931e689a1290"


def static_evidence():
    """Keep static instruction/import pins distinct from captured observations."""
    return {
        "authority": "static-analysis-of-pinned-derived-image",
        "derived_image_sha256": "d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b",
        "reader_assembly": {"rva": "0x002A7A70", "rea_evidence_id": READER_ASSEMBLY},
        "objdump_manifest_sha256": ALPHA_STATIC_MANIFEST,
        "objdump_windows": [
            {"name": "loaded_initializer", "rva_start": "0x002ACF00", "rva_end_exclusive": "0x002AD0D7",
             "bytes_sha256": ALPHA_INITIALIZATION_EVIDENCE},
            {"name": "alpha_setter", "rva_start": "0x002A56C0", "rva_end_exclusive": "0x002A5729",
             "bytes_sha256": ALPHA_SETTER_EVIDENCE},
        ],
        "alpha_zero_import": {"manifest_sha256": ALPHA_ZERO_IMPORT_EVIDENCE,
                              "thunk_rva": "0x0153CF48", "iat_rva": "0x0174F9F8",
                              "module": "VCRUNTIME140.dll", "symbol": "memset"},
    }


def read_evidence_scope():
    return {
        "required_source_bound_reads_when_present": ["VHGT", "BTXT", "ATXT", "nonempty VTXT"],
        "runtime_source_data_flags_equality_mask": "0x00000007",
        "ordinary_data_admission_observed": False,
        "ordinary_data_copy_observed": False,
    }


class ReferenceRefusal(ValueError):
    pass


def require(condition, message):
    if not condition:
        raise ReferenceRefusal(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_digest(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def f32(value):
    """Binary32 barrier; all admitted height operations are exactly representable."""
    return struct.unpack("<f", struct.pack("<f", value))[0]


def float_bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def bits_text(value):
    return f"0x{value:08X}"


def _round_shift_even(value, shift):
    if shift <= 0:
        return value << -shift
    whole, remainder = divmod(value, 1 << shift)
    half = 1 << (shift - 1)
    return whole + (remainder > half or (remainder == half and whole & 1))


def _positive_dyadic_f32_bits(significand, exponent):
    """Round an exact nonnegative significand*2**exponent to binary32, ties-even."""
    if not significand:
        return 0
    top = significand.bit_length() - 1
    unbiased = top + exponent
    if unbiased < -126:
        # A rounded subnormal may become the smallest normal, with the same
        # integer bit pattern. No floating arithmetic is used for this step.
        return _round_shift_even(significand, -149 - exponent)
    rounded = _round_shift_even(significand, top - 23)
    if rounded == 1 << 24:
        rounded >>= 1
        unbiased += 1
    require(unbiased <= 127, "binary32 product overflow")
    return ((unbiased + 127) << 23) | (rounded & 0x7FFFFF)


def quantize_alpha_bits(bits):
    """Native-domain uint8(trunc(binary32(opacity * 255))), independent of host FP."""
    require(type(bits) is int and 0 <= bits <= 0xFFFFFFFF, "invalid opacity bits")
    magnitude = bits & 0x7FFFFFFF
    require((bits >> 31 == 0 or magnitude == 0) and magnitude <= 0x3F800000,
            "alpha opacity outside finite 0..1 domain")
    encoded_exponent = magnitude >> 23
    significand = magnitude & 0x7FFFFF
    exponent = -149
    if encoded_exponent:
        significand |= 1 << 23
        exponent = encoded_exponent - 127 - 23
    product = _positive_dyadic_f32_bits(significand * 255, exponent)
    encoded_exponent = product >> 23
    if not encoded_exponent:
        return 0
    significand = (product & 0x7FFFFF) | (1 << 23)
    exponent = encoded_exponent - 127 - 23
    value = significand << exponent if exponent >= 0 else significand >> -exponent
    require(0 <= value <= 255, "alpha quantization outside byte domain")
    return value


@dataclass(frozen=True)
class HeightReference:
    plane: bytes
    offset_bits: int
    minimum_bits: int
    maximum_bits: int

    def summary(self):
        return {
            "height_sha256": digest(self.plane), "height_byte_count": len(self.plane),
            "height_offset_bits": bits_text(self.offset_bits),
            "tracked_minimum_bits": bits_text(self.minimum_bits),
            "tracked_maximum_bits": bits_text(self.maximum_bits),
        }


def reconstruct_heights(vhgt):
    require(len(vhgt) == 1096, "VHGT must contain 1096 bytes")
    base = struct.unpack_from("<f", vhgt)[0]
    require(math.isfinite(base) and base == math.trunc(base) and abs(base) <= MAX_ACCUMULATOR,
            "VHGT base outside bounded integral finite binary32 domain")
    deltas = struct.unpack_from("<1089b", vhgt, 4)
    unscaled = []
    row_start = base
    for row in range(33):
        height = f32(row_start + deltas[row * 33])
        row_start = height
        for column in range(33):
            if column:
                height = f32(height + deltas[row * 33 + column])
            require(math.isfinite(height) and height == math.trunc(height)
                    and abs(height) <= MAX_ACCUMULATOR,
                    "VHGT accumulator outside bounded exact integer domain")
            unscaled.append(height)

    # Reader assembly: 2A7F5F/2A7F69 initializes tracked extents to +/-FLT_MAX;
    # 2A81D0..2A857D visits q=0..3, p=0..288 in order. q bits select x/y
    # offsets16, and p//17,p%17 select the 33x33 grid, duplicating seam vertices.
    # 2A820D..2A821D is CVTTSS2SI, SHL3, CVTDQ2PS. 2A8224..2A8240 updates
    # min, ELSE max: do not replace this with two independent reductions.
    minimum = struct.unpack("<f", struct.pack("<I", 0x7F7FFFFF))[0]
    maximum = -minimum
    scattered = []
    for quadrant in range(4):
        for position in range(289):
            row = position // 17 + (quadrant >> 1) * 16
            column = position % 17 + (quadrant & 1) * 16
            integral = math.trunc(unscaled[row * 33 + column])
            require(-(1 << 28) <= integral < (1 << 28), "native signed shift domain refused")
            absolute = f32(integral * 8)
            if absolute < minimum:
                minimum = absolute
            elif absolute > maximum:
                maximum = absolute
            scattered.append(absolute)
    require(abs(minimum) <= 8 * MAX_ACCUMULATOR and abs(maximum) <= 8 * MAX_ACCUMULATOR,
            "native tracked extrema remain uninitialized")
    # 2A858F ADDSS; 2A8597 MULSS(.5); 2A859B stores +49C0.
    # 2A85CA..2A8695 subtracts that offset from every scattered float.
    center = f32(f32(maximum + minimum) * 0.5)
    centered = [f32(height - center) for height in scattered]
    return HeightReference(struct.pack("<1156f", *centered), float_bits(center),
                           float_bits(minimum), float_bits(maximum))


@dataclass(frozen=True)
class LoadedReference:
    height: HeightReference
    alpha: bytes
    data_flags: int
    required_reads: tuple

    def summary(self):
        return dict(self.height.summary(), alpha_sha256=digest(self.alpha),
                    alpha_byte_count=len(self.alpha), serialized_data_flags=bits_text(self.data_flags))


def predict_payload(payload):
    require(len(payload) <= LIMIT, "LAND payload exceeds reference bound")
    subrecords = V.chunks(payload)
    allowed = {"DATA", "VHGT", "VNML", "VCLR", "BTXT", "ATXT", "VTXT"}
    require(all(tag in allowed for tag, _ in subrecords.values()), "unsupported LAND subrecord")
    singleton = {}
    for tag, data in subrecords.values():
        if tag in {"DATA", "VHGT", "VNML", "VCLR"}:
            require(tag not in singleton, f"duplicate {tag} subrecord")
            singleton[tag] = data
    require("DATA" in singleton and len(singleton["DATA"]) == 4, "exactly one four-byte DATA required")
    flags = struct.unpack("<I", singleton["DATA"])[0]
    require(flags & ~0x1F == 0 and flags & 1, "DATA flags outside explicit-height reference domain")
    require("VHGT" in singleton, "exactly one VHGT required")
    for tag in ("VNML", "VCLR"):
        require(tag not in singleton or len(singleton[tag]) == 3267, f"unsupported {tag} size")
    require(next(iter(subrecords.values()))[0] == "DATA", "DATA must precede materialized subrecords")
    height = reconstruct_heights(singleton["VHGT"])

    # 2AD036..2AD049 clears +1230..+2D48 on fresh initialization. Existing
    # loadedData can bypass initialization (2ACF53..2ACF64), so comparison must
    # independently observe zero alpha at entry. Setter 2A570F..2A5724 writes
    # zero for nonpositive opacity; positive values use MULSS by exact255 and
    # CVTTSS2SI, storing AL. Invalid texture resolution may call 2A5730 and
    # rewrite/compact alpha; that repair path is deliberately unsupported.
    alpha = bytearray(ALPHA_COUNT)
    bases, layers, positions = set(), set(), set()
    pending = None
    required = []
    for offset, (tag, data) in subrecords.items():
        if pending is not None:
            require(tag == "VTXT", "ATXT must have one immediately following VTXT")
        if tag == "VHGT":
            required.append((offset, tag, len(data)))
        elif tag in ("BTXT", "ATXT"):
            require(flags & 4, "texture declarations with DATA alpha bit clear")
            require(len(data) == 8, f"{tag} must contain eight bytes")
            _, quadrant, reserved, layer = struct.unpack("<IBBH", data)
            require(quadrant < 4 and reserved == 0, "noncanonical texture quadrant/reserved byte")
            if tag == "BTXT":
                require(quadrant not in bases, "duplicate BTXT quadrant")
                bases.add(quadrant)
            else:
                # The loaded plane has a six-byte stride, but native setter
                # 2A56D4..2A56D9 admits only layer indices below five.
                require(layer < 5, "alpha layer outside native setter domain 0..4")
                require((quadrant, layer) not in layers, "duplicate ATXT quadrant/layer")
                layers.add((quadrant, layer))
                pending = quadrant, layer
            required.append((offset, tag, len(data)))
        elif tag == "VTXT":
            require(pending is not None and len(data) % 8 == 0, "VTXT requires fresh ATXT and eight-byte entries")
            quadrant, layer = pending
            for index in range(0, len(data), 8):
                # Reader 2A877C..2A879B loads position+0 and opacity+4, then
                # advances eight. The unused +2..3 bytes are not a zero-value
                # requirement; stock records contain nonzero values there.
                position, _, opacity = struct.unpack_from("<HHI", data, index)
                require(position < 289, "alpha position outside 0..288")
                key = quadrant, layer, position
                require(key not in positions, "duplicate alpha quadrant/layer/position")
                positions.add(key)
                alpha[(quadrant * 289 + position) * 6 + layer] = quantize_alpha_bits(opacity)
            if data:
                required.append((offset, tag, len(data)))
            pending = None
    require(pending is None, "ATXT without following VTXT")
    return LoadedReference(height, bytes(alpha), flags, tuple(required))


def _record(path, header_offset, expected_form_id=None):
    path = Path(path)
    require(type(header_offset) is int and 0 <= header_offset <= 0xFFFFFFFF,
            "physical header offset outside native uint32 domain")
    header, payload, form_id = V.read_record(path, header_offset, b"LAND")
    require(expected_form_id is None or form_id == expected_form_id, "unexpected physical LAND FormID")
    flags = struct.unpack_from("<I", header, 8)[0]
    require(flags & (0x20 | 0x1000 | 0x4000) == 0, "deleted/ignored/partial physical LAND unsupported")
    reference = predict_payload(payload)
    metadata = {
        "plugin": Path(path).name, "plugin_sha256": file_digest(path),
        "header_offset": header_offset, "raw_form_id": bits_text(form_id),
        "header_flags": bits_text(flags), "header_sha256": digest(header),
        "decompressed_payload_sha256": digest(payload),
    }
    return reference, metadata


def predict_record(path, header_offset, expected_form_id=None):
    reference, metadata = _record(path, header_offset, expected_form_id)
    return {
        "schema": 1, "reference": REFERENCE, "domain": DOMAIN, "status": "prediction",
        "source": metadata, "planes": reference.summary(),
        "static_evidence": static_evidence(), "read_evidence_scope": read_evidence_scope(),
        "arithmetic": "binary32 nearest-even; bounded exact integral height arithmetic",
        "conditions": ["The reader enters with a zero-filled 6936-byte alpha plane.",
                       "The reader does not invoke alpha repair 0x002A5730.",
                       "Complete source-bound reads of plane-contributing and texture-context subrecords present in the selected record are required.",
                       "Runtime DATA flag bits0..2 must equal source DATA bits; ordinary mode and supported MXCSR are required."],
        "limitations": ["Source-derived prediction only; no runtime array was observed.",
                        "Ordinary-reader DATA admission/copy is not observed; runtime flag equality does not establish its provenance.",
                        "No general LAND supplier or grass-publication policy is inferred."],
    }


def _u32(value, label):
    result = V.hex_integer(value, label)
    require(result <= 0xFFFFFFFF, f"{label} exceeds uint32")
    return result


def compare_events(events, case, game_root):
    validation = V.bind_payloads(V.validate_events(events, case), Path(game_root))
    require(validation["counters"]["reader_entries"] == 1 and len(validation["suppliers"]) == 1,
            "reference supports exactly one supplier reader")
    supplier = validation["suppliers"][0]
    require(supplier["reader_result"] is True, "native reader did not succeed")
    require(validation["counters"]["seek_entries"] == 1, "reference supports one selected seek")
    require(all(e.get("result") is True for e in events
                if e["event"] in {"land-supplier-read-v1", "land-supplier-seek-v1"}
                and e.get("phase") == "return"), "failed native read/seek cannot establish loaded arrays")
    path = Path(game_root) / "Data" / supplier["source_file"]
    reference, source = _record(path, supplier["requested_seek_offset"],
                                _u32(supplier["physical_record"]["raw_form_id"], "physical LAND ID"))
    reads = supplier["successful_reads"]
    # DATA is checked on disk and against runtime low flag bits below. The
    # reader's DATA ReadData call2A7EEF is inherited-path-only; ordinary DATA
    # admission/copy is outside these observations and is not a required read.
    for offset, tag, size in reference.required_reads:
        observed = [r for r in reads if r["form_offset"] == offset and r["tag"] == tag]
        require(len(observed) == 1 and observed[0]["copied_size"] == size and not observed[0]["truncated"],
                f"missing complete unique {tag} read at offset {offset}")
    readers = [e for e in events if e["event"] == "land-supplier-reader-v1"]
    for event in readers:
        # Preserve the scalar SSE environment modeled below. Sticky exception
        # flags may change during the reader, but rounding/FTZ/DAZ/masks may not.
        mxcsr = _u32(event.get("mxcsr"), f"reader {event['phase']} MXCSR")
        require(mxcsr & ~0x3F == 0x1F80,
                "reader MXCSR outside masked nearest-even gradual-underflow domain")
    before_reader = next(e for e in readers if e["phase"] == "entry")
    before = before_reader["land"]
    returned_reader = next(e for e in readers if e["phase"] == "return")
    returned = returned_reader["land"]
    require(returned_reader.get("alpha_repair_called") is False,
            "alpha repair is unobserved or outside the reference domain")
    attached_events = [e for e in events if e["event"] == "land-supplier-snapshot-v1" and e.get("reason") == "attached"]
    require(len(attached_events) == 1, "one attached snapshot required")
    attached_event = attached_events[0]
    attached = attached_event.get("land", {})
    cell = attached_event.get("cell", {})
    require(all(isinstance(value, dict) for value in (before, returned, attached, cell)),
            "missing structured reader/attached snapshots")
    require(before_reader.get("initial_alpha_sha256") == digest(bytes(ALPHA_COUNT)),
            "reader entry alpha plane is unobserved or not zero-initialized")
    cell_id = V.CASES[case][0]
    require(_u32(cell.get("form_id"), "attached CELL ID") == cell_id and cell.get("state") == 7,
            "attached CELL identity/state mismatch")
    parent = V.hex_integer(cell.get("pointer"), "attached CELL pointer")
    require(parent != 0, "null attached CELL")
    selected_id = _u32(supplier["selected_runtime_form_id"], "selected LAND ID")
    for label, land in (("entry", before), ("return", returned), ("attached", attached)):
        require(_u32(land.get("form_id"), f"{label} LAND ID") == selected_id,
                "ordinary selected LAND identity differs from object")
        require(V.hex_integer(land.get("parent_cell"), "LAND parent pointer") == parent,
                "LAND parent differs from attached CELL")
        require(land.get("pointer") == before.get("pointer") and land.get("loaded_data") == before.get("loaded_data")
                and V.hex_integer(land.get("loaded_data"), "loadedData pointer") != 0,
                "LAND or loadedData object changed")
        flags = _u32(land.get("data_flags"), "runtime LAND data flags")
        require(flags & 0x400 == 0 and flags & 7 == reference.data_flags & 7,
                "runtime flags outside ordinary matching source domain")
        if label == "entry":
            require(flags & 8 == 0, "reader entered with already-loaded mask")
    expected = reference.summary()
    comparisons = []
    for label, land in (("reader-return", returned), ("attached", attached)):
        require(V.digest(land.get("height_sha256")) and V.digest(land.get("alpha_sha256")), "snapshot plane hash missing")
        offset_bits = _u32(land.get("height_offset_bits"), "loaded height offset bits")
        observed = {"height_sha256": land["height_sha256"], "alpha_sha256": land["alpha_sha256"],
                    "height_offset_bits": bits_text(offset_bits)}
        matches = {field: observed[field] == expected[field] for field in observed}
        comparisons.append({"snapshot": label, "observed": observed, "matches": matches})
    matched = all(all(c["matches"].values()) for c in comparisons)
    return {
        "schema": 1, "reference": REFERENCE, "domain": DOMAIN, "status": "match" if matched else "mismatch",
        "case": case, "run_id": validation["run_id"], "entry_id": supplier["entry_id"],
        "source": source, "expected": expected, "comparisons": comparisons,
        "capture_validation": validation["validation"],
        "static_evidence": static_evidence(), "read_evidence_scope": read_evidence_scope(),
        "limitations": ["Capture producer authentication and full runtime/input identity rely on retained runner manifests.",
                        "Complete source-bound plane-contributing/texture-context reads and runtime DATA flag equality are checked; ordinary DATA admission/copy is not observed.",
                        "Comparison is confined to the admitted ordinary-reader and input domain.",
                        "Array agreement does not establish general supplier precedence or native grass output."],
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    predict = commands.add_parser("predict", help="predict one exact physical LAND record")
    predict.add_argument("plugin", type=Path)
    predict.add_argument("--header-offset", type=lambda x: int(x, 0), required=True)
    predict.add_argument("--form-id", type=lambda x: int(x, 0))
    compare = commands.add_parser("compare", help="validate capture/source evidence, then compare loaded arrays")
    compare.add_argument("log", type=Path)
    compare.add_argument("--case", required=True, choices=V.CASES)
    compare.add_argument("--game-root", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        if args.command == "predict":
            result = predict_record(args.plugin, args.header_offset, args.form_id)
        else:
            require(args.log.stat().st_size <= V.MAX_LOG_BYTES, "log exceeds bound")
            raw = args.log.read_bytes()
            result = compare_events(V.parse_log(raw), args.case, args.game_root)
            result["log_sha256"] = digest(raw)
        print(json.dumps(result, indent=2, sort_keys=True, allow_nan=False))
        return 1 if result["status"] == "mismatch" else 0
    except (ReferenceRefusal, V.CaptureError, OSError, UnicodeError, ValueError, KeyError, TypeError, struct.error) as error:
        print(json.dumps({"schema": 1, "reference": REFERENCE, "status": "refused", "reason": str(error)}))
        return 2


if __name__ == "__main__":
    sys.exit(main())
