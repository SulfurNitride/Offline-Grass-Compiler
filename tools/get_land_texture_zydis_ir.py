#!/usr/bin/env python3
"""Authenticate and analyze the bounded TES::GetLandTexture interval with Zydis.

This is a static-only, fail-closed boundary.  The caller supplies explicit
image, Address Library, and helper paths; the image interval is copied into a
sealed descriptor and the helper receives only inherited descriptors.  No
path, byte, operand text, pointer, or private input is emitted.
"""

from __future__ import annotations

import argparse
import contextlib
import hashlib
import io
import importlib.util
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
from typing import Any

try:
    import get_land_texture_static_ir as static_ir
except ModuleNotFoundError:  # python3 -I direct-script support
    _IR_PATH = Path(__file__).with_name("get_land_texture_static_ir.py")
    _IR_SPEC = importlib.util.spec_from_file_location(
        "get_land_texture_static_ir", _IR_PATH,
    )
    if _IR_SPEC is None or _IR_SPEC.loader is None:
        raise RuntimeError("static IR boundary unavailable")
    static_ir = importlib.util.module_from_spec(_IR_SPEC)
    sys.modules["get_land_texture_static_ir"] = static_ir
    _IR_SPEC.loader.exec_module(static_ir)


ROOT = Path(__file__).resolve().parents[1]
SCHEMA = 1
EVENT = "tes-get-land-texture-zydis-ir"
RUNTIME = static_ir.RUNTIME
MAX_RESULT_BYTES = 64 * 1024
MAX_HELPER_OUTPUT_BYTES = 64 * 1024
HELPER_TIMEOUT_SECONDS = 10.0
INTERVAL_SIZE = static_ir.TARGET_SIZE
INTERVAL_SHA256 = static_ir.TARGET_SHA256
HELPER_SIZE = 429_176
HELPER_SHA256 = "94d3cccdc39810200e3d1ae8c4e7ca4b24ac812bfef30af5757e092fd22c2831"
HELPER_MODE = 0o755
HELPER_LOGICAL_NAME = "offline_land_texture_zydis_helper"
ZYDIS_VERSION = "4.1.1"
ZYDIS_COMMIT = "a2278f1d254e492f6a6b39f6cb5d1f5d515659dc"
VCPKG_BASELINE = "ec62869cdd9f80413abb5e4c1d8b68688df932f4"
VCPKG_PORT_TREE = "6851f43c4942dfc1a44c43336e8f2febf1775138"
HEX_DIGEST = static_ir.HEX_DIGEST


class ZydisIrError(ValueError):
    """A supplied F-282 input or normalized result failed closed."""


def _pin(relative: str, lines: str, role: str) -> dict[str, str]:
    path = ROOT / relative
    if not path.is_file() or path.is_symlink():
        raise ZydisIrError("source pin unavailable")
    payload = static_ir.read_authenticated_file(
        path.absolute(), path.stat().st_size, None, "F-282 source",
    )
    return {
        "path": relative,
        "sha256": hashlib.sha256(payload).hexdigest(),
        "lines": lines,
        "role": role,
    }


def source_pins() -> dict[str, object]:
    return {
        "supervisor": _pin(
            "tools/get_land_texture_zydis_ir.py", "1-535",
            "authenticated sealed-input supervisor",
        ),
        "f281_authenticator": _pin(
            "tools/get_land_texture_static_ir.py", "1-1087",
            "authenticated PE/Address Library boundary",
        ),
        "helper_header": _pin(
            "offline/include/ogc/GetLandTextureZydis.h", "1-136",
            "bounded helper contract",
        ),
        "helper_source": _pin(
            "offline/src/GetLandTextureZydis.cpp", "1-830",
            "Zydis reachable CFG implementation",
        ),
        "helper_cli": _pin(
            "offline/tools/GetLandTextureZydis.cpp", "1-60",
            "descriptor-only helper entry point",
        ),
        "zydis": {
            "version": ZYDIS_VERSION,
            "commit": ZYDIS_COMMIT,
            "decoder_lines": "include/Zydis/Decoder.h:257-259",
            "instruction_lines": "include/Zydis/DecoderTypes.h:416-438,1066-1088",
            "operand_lines": "include/Zydis/SharedTypes.h:203-234",
        },
        "vcpkg": {
            "baseline": VCPKG_BASELINE,
            "port_tree": VCPKG_PORT_TREE,
            "port_version": 1,
        },
    }


def _clean_absolute(path: Path, label: str) -> None:
    if (not path.is_absolute() or "\x00" in str(path) or
            any(part in {".", ".."} for part in path.parts)):
        raise ZydisIrError(f"{label} path refused")


def _verify_helper_path(path: Path, fd: int, listed: os.stat_result) -> None:
    try:
        held = os.fstat(fd)
        current = os.lstat(path)
    except OSError as error:
        raise ZydisIrError("helper identity unavailable") from error
    for info in (held, current):
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != HELPER_MODE or
                info.st_size != HELPER_SIZE):
            raise ZydisIrError("helper identity refused")
    identity = (listed.st_dev, listed.st_ino, listed.st_size)
    if (held.st_dev, held.st_ino, held.st_size) != identity:
        raise ZydisIrError("helper descriptor replacement refused")
    if (current.st_dev, current.st_ino, current.st_size) != identity:
        raise ZydisIrError("helper path replacement refused")


def _open_authenticated_helper(path: Path) -> tuple[int, os.stat_result]:
    _clean_absolute(path, "helper")
    nofollow = getattr(os, "O_NOFOLLOW", None)
    if nofollow is None:
        raise ZydisIrError("helper no-follow unavailable")
    try:
        listed = os.lstat(path)
    except OSError as error:
        raise ZydisIrError("helper unavailable") from error
    if (not stat.S_ISREG(listed.st_mode) or listed.st_uid != os.getuid() or
            stat.S_IMODE(listed.st_mode) != HELPER_MODE or
            listed.st_size != HELPER_SIZE):
        raise ZydisIrError("helper identity refused")
    fd = -1
    try:
        fd = os.open(path, os.O_RDONLY | os.O_CLOEXEC | nofollow)
        opened = os.fstat(fd)
        if (opened.st_dev, opened.st_ino, opened.st_size) != (
                listed.st_dev, listed.st_ino, listed.st_size):
            raise ZydisIrError("helper replacement refused")
        digest = hashlib.sha256()
        remaining = opened.st_size
        while remaining:
            block = os.read(fd, min(64 * 1024, remaining))
            if not block:
                raise ZydisIrError("helper read refused")
            digest.update(block)
            remaining -= len(block)
        if os.read(fd, 1) or digest.hexdigest() != HELPER_SHA256:
            raise ZydisIrError("helper digest refused")
        _verify_helper_path(path, fd, listed)
        return fd, listed
    except BaseException:
        if fd >= 0:
            os.close(fd)
        raise


def _opaque(reason: str) -> dict[str, object]:
    return {
        "schema": 1,
        "event": EVENT,
        "runtime": RUNTIME,
        "interval_size": INTERVAL_SIZE,
        "interval_sha256": INTERVAL_SHA256,
        "status": "refused",
        "failure": {"reason": reason, "offset": None},
        "reachable": {
            "instruction_count": 0,
            "claimed_byte_count": 0,
            "unclaimed_byte_count": 0,
            "instructions": [],
            "edges": [],
            "direct_calls": [],
            "terminals": [],
        },
    }


def _parse_helper_output(payload: bytes) -> dict[str, object]:
    if len(payload) > MAX_HELPER_OUTPUT_BYTES:
        raise ZydisIrError("helper-output-overflow")
    try:
        value = json.loads(
            payload.decode("ascii"),
            object_pairs_hook=static_ir._reject_duplicate_json_keys,
        )
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ZydisIrError("helper-output-malformed") from error
    if not isinstance(value, dict):
        raise ZydisIrError("helper-output-malformed")
    return value


def _invoke_helper(helper: Path, interval: bytes) -> dict[str, object]:
    helper_fd = -1
    interval_fd = -1
    listed: os.stat_result | None = None
    try:
        helper_fd, listed = _open_authenticated_helper(helper)
        interval_fd, interval_identity = static_ir._create_sealed_memfd(
            interval, "GetLandTexture interval",
        )
        command = [
            f"/proc/self/fd/{helper_fd}", "--fd", str(interval_fd),
            "--size", str(INTERVAL_SIZE), "--sha256", INTERVAL_SHA256,
        ]
        stdout, _ = static_ir._run_bounded_decoder(
            command, pass_fds=(helper_fd, interval_fd),
            timeout_seconds=HELPER_TIMEOUT_SECONDS,
        )
        if listed is None:
            raise ZydisIrError("helper identity unavailable")
        _verify_helper_path(helper, helper_fd, listed)
        static_ir._verify_sealed_memfd(
            interval_fd, interval_identity, INTERVAL_SHA256, len(interval),
        )
        return _parse_helper_output(stdout)
    except static_ir.DecoderFailure as error:
        return _opaque(error.reason.replace("decoder", "helper", 1))
    except ZydisIrError as error:
        if str(error) in {"helper-output-overflow", "helper-output-malformed"}:
            return _opaque(str(error))
        return _opaque("helper-invocation-refused")
    except (OSError, ValueError, TypeError):
        return _opaque("helper-invocation-refused")
    finally:
        if interval_fd >= 0:
            with contextlib.suppress(OSError):
                os.close(interval_fd)
        if helper_fd >= 0:
            with contextlib.suppress(OSError):
                os.close(helper_fd)


def _validate_helper_result(value: object) -> None:
    root_fields = {
        "schema", "event", "runtime", "interval_size", "interval_sha256",
        "status", "failure", "reachable",
    }
    if not isinstance(value, dict) or set(value) != root_fields:
        raise ZydisIrError("helper result shape refused")
    if (value["schema"] != 1 or value["event"] != EVENT or
            value["runtime"] != RUNTIME or value["interval_size"] != INTERVAL_SIZE or
            value["interval_sha256"] != INTERVAL_SHA256):
        raise ZydisIrError("helper identity refused")
    if value["status"] not in {"complete", "refused"}:
        raise ZydisIrError("helper status refused")
    failure = value["failure"]
    if value["status"] == "complete":
        if failure is not None:
            raise ZydisIrError("complete failure refused")
    else:
        if (not isinstance(failure, dict) or set(failure) != {"reason", "offset"} or
                not isinstance(failure["reason"], str) or
                (not isinstance(failure["offset"], (int, type(None))) or
                 (isinstance(failure["offset"], int) and
                  (isinstance(failure["offset"], bool) or
                   not 0 <= failure["offset"] <= INTERVAL_SIZE)))):
            raise ZydisIrError("refusal shape refused")
        allowed = {
            "input-size", "expected-hash", "input-not-sealed", "input-read",
            "decoder-initialization", "instruction-cap", "worklist-cap",
            "decode-failed", "instruction-overlap", "branch-overflow",
            "branch-out-of-range", "branch-target-not-boundary", "indirect-call",
            "far-call", "indirect-jump", "far-jump", "unresolved-transfer",
            "privileged-transfer", "transaction-instruction", "unsupported-control-flow",
            "helper-invocation-refused", "helper-output-overflow", "helper-timeout-refused",
            "helper-output-malformed",
        }
        if failure["reason"] not in allowed:
            raise ZydisIrError("unknown refusal reason")
    reachable = value["reachable"]
    fields = {
        "instruction_count", "claimed_byte_count", "unclaimed_byte_count",
        "instructions", "edges", "direct_calls", "terminals",
    }
    if not isinstance(reachable, dict) or set(reachable) != fields:
        raise ZydisIrError("reachable shape refused")
    for key in fields - {"instruction_count", "claimed_byte_count", "unclaimed_byte_count"}:
        if not isinstance(reachable[key], list) or len(reachable[key]) > 1024:
            raise ZydisIrError("reachable bound refused")
    for key in ("instruction_count", "claimed_byte_count", "unclaimed_byte_count"):
        value_int = reachable[key]
        if isinstance(value_int, bool) or not isinstance(value_int, int) or not 0 <= value_int <= INTERVAL_SIZE:
            raise ZydisIrError("reachable count refused")
    if value["status"] == "refused":
        if (reachable["instruction_count"] != 0 or reachable["claimed_byte_count"] != 0 or
                reachable["unclaimed_byte_count"] != 0 or
                any(reachable[key] for key in ("instructions", "edges", "direct_calls", "terminals"))):
            raise ZydisIrError("refusal contains semantic facts")
        return
    instructions = reachable["instructions"]
    if not instructions or instructions[0].get("offset") != 0:
        raise ZydisIrError("entry instruction refused")
    previous_end = -1
    boundaries: set[int] = set()
    claimed = 0
    for item in instructions:
        if (not isinstance(item, dict) or set(item) != {"offset", "length", "category", "operand_kinds"}):
            raise ZydisIrError("instruction shape refused")
        offset, length = item["offset"], item["length"]
        if (isinstance(offset, bool) or not isinstance(offset, int) or
                isinstance(length, bool) or not isinstance(length, int) or
                not 0 <= offset < INTERVAL_SIZE or not 1 <= length <= 15 or
                offset <= previous_end or offset + length > INTERVAL_SIZE):
            raise ZydisIrError("instruction bounds refused")
        if item["category"] not in {"ordinary", "conditional-branch", "unconditional-branch", "direct-call", "near-return"}:
            raise ZydisIrError("instruction category refused")
        if (not isinstance(item["operand_kinds"], list) or
                len(item["operand_kinds"]) > 8 or
                any(kind not in {"register", "memory", "pointer", "immediate"} for kind in item["operand_kinds"])):
            raise ZydisIrError("operand kinds refused")
        boundaries.add(offset)
        previous_end = offset + length - 1
        claimed += length
    if reachable["instruction_count"] != len(instructions) or reachable["claimed_byte_count"] != claimed:
        raise ZydisIrError("instruction count refused")
    if reachable["unclaimed_byte_count"] != INTERVAL_SIZE - claimed:
        raise ZydisIrError("unclaimed count refused")
    for edge in reachable["edges"]:
        if (not isinstance(edge, list) or len(edge) != 3 or
                isinstance(edge[0], bool) or isinstance(edge[1], bool) or
                not isinstance(edge[0], int) or not isinstance(edge[1], int) or
                edge[0] not in boundaries or edge[1] not in boundaries or
                edge[2] not in {"conditional-taken", "fallthrough", "unconditional-target", "call-target", "call-fallthrough"}):
            raise ZydisIrError("CFG edge refused")
    edge_keys = {tuple(edge) for edge in reachable["edges"]}
    if len(edge_keys) != len(reachable["edges"]):
        raise ZydisIrError("duplicate CFG edge refused")
    for call in reachable["direct_calls"]:
        if (not isinstance(call, dict) or set(call) != {"offset", "length", "target_offset", "in_range"} or
                call["offset"] not in boundaries or
                isinstance(call["length"], bool) or not isinstance(call["length"], int) or
                not 1 <= call["length"] <= 15 or
                isinstance(call["target_offset"], bool) or not isinstance(call["target_offset"], int) or
                not isinstance(call["in_range"], bool)):
            raise ZydisIrError("direct call refused")
        if call["in_range"] != (0 <= call["target_offset"] < INTERVAL_SIZE):
            raise ZydisIrError("direct call range refused")
        item = next(item for item in instructions if item["offset"] == call["offset"])
        if item["category"] != "direct-call" or item["length"] != call["length"]:
            raise ZydisIrError("direct call instruction mismatch")
    for terminal in reachable["terminals"]:
        if (not isinstance(terminal, dict) or set(terminal) != {"offset", "kind", "target_offset"} or
                terminal["offset"] not in boundaries or
                terminal["kind"] not in {"near-return", "external-tail-jump"} or
                isinstance(terminal["target_offset"], bool) or
                not isinstance(terminal["target_offset"], int)):
            raise ZydisIrError("terminal refused")
        if (terminal["kind"] == "near-return" and terminal["target_offset"] != 0) or (
                terminal["kind"] == "external-tail-jump" and
                0 <= terminal["target_offset"] < INTERVAL_SIZE):
            raise ZydisIrError("terminal target refused")
        item = next(item for item in instructions if item["offset"] == terminal["offset"])
        expected_category = "near-return" if terminal["kind"] == "near-return" else "unconditional-branch"
        if item["category"] != expected_category:
            raise ZydisIrError("terminal instruction mismatch")
    edges_by_from: dict[int, list[list[object]]] = {item["offset"]: [] for item in instructions}
    for edge in reachable["edges"]:
        edges_by_from[edge[0]].append(edge)
    if (len({call["offset"] for call in reachable["direct_calls"]}) !=
            len(reachable["direct_calls"]) or
            len({terminal["offset"] for terminal in reachable["terminals"]}) !=
            len(reachable["terminals"])):
        raise ZydisIrError("duplicate control-flow record refused")
    calls_by_offset = {call["offset"]: call for call in reachable["direct_calls"]}
    terminals_by_offset = {terminal["offset"]: terminal for terminal in reachable["terminals"]}
    for item in instructions:
        offset = item["offset"]
        end = offset + item["length"]
        outgoing = edges_by_from[offset]
        kinds = {edge[2] for edge in outgoing}
        if item["category"] == "near-return":
            if offset not in terminals_by_offset or outgoing:
                raise ZydisIrError("return control flow refused")
        elif item["category"] == "conditional-branch":
            if kinds != {"conditional-taken", "fallthrough"} or len(outgoing) != 2:
                raise ZydisIrError("conditional control flow refused")
        elif item["category"] == "unconditional-branch":
            if offset in terminals_by_offset:
                if terminals_by_offset[offset]["kind"] != "external-tail-jump" or outgoing:
                    raise ZydisIrError("tail control flow refused")
            elif kinds != {"unconditional-target"} or len(outgoing) != 1:
                raise ZydisIrError("unconditional control flow refused")
        elif item["category"] == "direct-call":
            call = calls_by_offset.get(offset)
            if call is None or "call-fallthrough" not in kinds:
                raise ZydisIrError("call control flow refused")
            if call["in_range"] and "call-target" not in kinds:
                raise ZydisIrError("in-range call target refused")
            if not call["in_range"] and "call-target" in kinds:
                raise ZydisIrError("external call target refused")
            if len(outgoing) != (2 if call["in_range"] else 1):
                raise ZydisIrError("call edge count refused")
        else:
            if end >= INTERVAL_SIZE or kinds != {"fallthrough"} or len(outgoing) != 1:
                raise ZydisIrError("ordinary control flow refused")
    # Every emitted instruction must be reachable from entry through an
    # emitted edge.  This catches hand-authored or partially copied CFGs even
    # when their byte ranges happen to be ordered and non-overlapping.
    adjacency: dict[int, set[int]] = {item["offset"]: set() for item in instructions}
    for edge in reachable["edges"]:
        adjacency[edge[0]].add(edge[1])
    reached = {0}
    pending = [0]
    while pending:
        current = pending.pop()
        for destination in adjacency[current]:
            if destination not in reached:
                reached.add(destination)
                pending.append(destination)
    if reached != boundaries:
        raise ZydisIrError("unreachable instruction refused")


def analyze_inputs(image: Path, address_library: Path, helper: Path) -> dict[str, object]:
    image_data = static_ir.read_authenticated_file(
        image, static_ir.IMAGE_SIZE, static_ir.IMAGE_SHA256, "Skyrim image",
    )
    address_data = static_ir.read_authenticated_file(
        address_library, static_ir.ADDRESS_LIBRARY_SIZE,
        static_ir.ADDRESS_LIBRARY_SHA256, "Address Library",
    )
    target_offset, _, pe_metadata = static_ir._pe_target_file_offset(image_data)
    try:
        pdata = static_ir.check_pe_runtime_functions.parse_pe_runtime_functions(
            image_data, static_ir.TARGET_RVA,
            static_ir.TARGET_RVA, static_ir.TARGET_END_RVA,
        )
    except (ValueError, static_ir.check_pe_runtime_functions.PeFormatError) as error:
        raise ZydisIrError("PE runtime-function interval refused") from error
    version, mappings = static_ir.addresslib_lookup.decode(io.BytesIO(address_data))
    if (version != (1, 6, 1170, 0) or
            mappings.get(static_ir.TARGET_FORM_ID) != static_ir.TARGET_RVA or
            mappings.get(static_ir.ADJACENT_FORM_ID) != static_ir.ADJACENT_RVA):
        raise ZydisIrError("Address Library mapping refused")
    interval = image_data[target_offset:target_offset + INTERVAL_SIZE]
    if (len(interval) != INTERVAL_SIZE or
            hashlib.sha256(interval).hexdigest() != INTERVAL_SHA256):
        raise ZydisIrError("interval digest refused")
    helper_result = _invoke_helper(helper, interval)
    _validate_helper_result(helper_result)
    return {
        "schema": SCHEMA,
        "event": EVENT,
        "runtime": RUNTIME,
        "target": {
            "abi_symbol": "TES::GetLandTexture",
            "address_library_id": static_ir.TARGET_FORM_ID,
            "adjacent_address_library_id": static_ir.ADJACENT_FORM_ID,
            "target_rva": static_ir.TARGET_RVA,
            "end_rva": static_ir.TARGET_END_RVA,
            "adjacent_rva": static_ir.ADJACENT_RVA,
            "window_size": INTERVAL_SIZE,
            "image_size": pe_metadata["image_size"],
            "image_sha256": static_ir.IMAGE_SHA256,
            "address_library_size": static_ir.ADDRESS_LIBRARY_SIZE,
            "address_library_sha256": static_ir.ADDRESS_LIBRARY_SHA256,
            "interval_sha256": INTERVAL_SHA256,
            "pdata_exception_directory_rva": pdata["exception_directory_rva"],
            "pdata_exception_directory_size": pdata["exception_directory_size"],
            "pdata_entries": pdata["pdata_entries"],
            "pdata_covering_entries": pdata["covering_entries"],
        },
        "helper": {
            "logical_name": HELPER_LOGICAL_NAME,
            "size": HELPER_SIZE,
            "sha256": HELPER_SHA256,
            "mode": HELPER_MODE,
            "owner_policy": "current-user",
        },
        "source_pins": source_pins(),
        "zydis": helper_result,
        "semantic_boundary": {
            "status": "structural-only-refused",
            "selection": "not-admitted",
            "selection_admitted": False,
            "production_integration": False,
            "refusal_reason": (
                helper_result["failure"]["reason"]
                if isinstance(helper_result.get("failure"), dict)
                else "selector-semantics-unproven"
            ),
            "next_decisive_helper": "on-disk-to-loaded-code-correspondence-audit",
            "v7_content_bridge": "provenance-only-gate-not-selection",
        },
    }


def _json(value: object) -> bytes:
    encoded = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(encoded) > MAX_RESULT_BYTES:
        raise ZydisIrError("result bound refused")
    return encoded


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--address-library", type=Path, required=True)
    parser.add_argument("--helper", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        result = analyze_inputs(
            args.image.absolute(), args.address_library.absolute(), args.helper.absolute(),
        )
        output = _json(result)
    except (OSError, ZydisIrError, static_ir.StaticIrError, ValueError, TypeError, KeyError, subprocess.SubprocessError):
        print("TES::GetLandTexture Zydis IR refused: bounded-evidence-failure", file=sys.stderr)
        return 2
    sys.stdout.buffer.write(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
