#!/usr/bin/env python3
"""Authenticate and compare the schema-22 SetRotation corpus through C++.

This is a development-only, compare-only seam.  It authenticates the existing
four-root admission transaction, keeps the 39 private source/output records in
memory, and sends them through a separately authenticated owned C++ bridge
probe.  It never writes capture data and never connects to production,
collision, provider, compile-plan, CLI, or CGID code.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
import pathlib
import selectors
import stat
import subprocess
import types
import sys
import time
from dataclasses import dataclass
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_FILE_BYTES = 32 * 1024 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_PROTOCOL_BYTES = 39 * 512
MAX_OUTPUT_BYTES = 16 * 1024
PROBE_TIMEOUT_SECONDS = 10.0
RECORD_COUNT = 39
SAMPLES_PER_RUN = 13
WORDS_PER_INPUT = 4
WORDS_PER_OUTPUT = 12
LANE_COUNT = RECORD_COUNT * WORDS_PER_OUTPUT

ADMISSION_SOURCE_SHA256 = "406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d"
BRIDGE_HEADER_SHA256 = "77fb54a46c908f703e434935b60bf89aa350da4a8bcf42b6e1489bfe1f80596b"
BRIDGE_SOURCE_SHA256 = "2ffc1ef2510f450a10258dd802e91a40e491810bbef3773bd5c2d7f58b5da082"
NUMERIC_SPEC_SHA256 = "f59ca23c8fd7f521349842ba582d01c48d28deaa3f4e23468b7a7eb70eab33de"
NUMERIC_CERTIFICATE_SHA256 = "f406691ab8035ff047512258832040b274ed215e994ea9fb9636adf86605374e"
STATIC_SPEC_SHA256 = "68247b2184b5456552536f0d9165554946123a88c6342360509cdfb811400954"
NUMERIC_SOURCE_SHA256 = "2e7d98f0bd82d20d5b1ffa38c4574a1d758e2a7a975474b1a94206576e336bc0"
PROBE_SOURCE_SHA256 = "d096509b7be955f05677ce56d80c05555568903ce156f8672258351f65d70428"
PINNED_PROBE_SHA256 = "29a50d2cb22e14ff05bf9c50aaf19aeacd7bfc427e6b9114a4f8eb58b24e8858"
ADMISSION_PROOF_SHA256 = "ea7eb5d213f15a37dac6339a1980c0de722d86f27fa02bd6787db5b7017eddf7"
SET_DIGEST = "4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154"
SOURCE_IDENTITY = "67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f"
RANGE_EVIDENCE = "schema22-exact-13-source16-destination48-pre13-post13-zero-rejects"


BRIDGE_STATUS_NAMES = (
    "inputWordInvalid", "inputNonFinite", "inputNonzeroSubnormal",
    "inputComponentOutOfSupportedDomain", "intermediateNonFinite",
    "intermediateNonzeroSubnormal", "arithmeticOverflow",
    "outputEnvelopeExceeded", "internalInvariantFailure",
)


class CompareRefusal(ValueError):
    """An authenticated source, protocol, or comparison gate refused."""


def _owner_directory(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise CompareRefusal(f"{label}-directory-refused")


def _owner_regular(info: os.stat_result, label: str, *, executable: bool = False) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or (executable and not (info.st_mode & stat.S_IXUSR))
    ):
        raise CompareRefusal(f"{label}-file-refused")


def _identity(info: os.stat_result) -> tuple[int, int, int, int]:
    return (info.st_dev, info.st_ino, info.st_size, stat.S_IMODE(info.st_mode))


def _safe_relative_parts(relative: str) -> tuple[str, ...]:
    path = pathlib.PurePosixPath(relative)
    if path.is_absolute() or not relative or any(part in {"", ".", ".."} for part in path.parts):
        raise CompareRefusal("source-path-refused")
    return tuple(path.parts)


def _read_project_file(relative: str, expected_sha256: str, label: str, *, max_bytes: int) -> bytes:
    """Read a tracked source through a held no-follow directory chain."""

    parts = _safe_relative_parts(relative)
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    fds: list[int] = []
    try:
        fd = os.open(ROOT, directory_flags)
        fds.append(fd)
        root_before = os.fstat(fd)
        _owner_directory(root_before, f"{label}-root")
        directory_before: list[os.stat_result] = [root_before]
        for part in parts[:-1]:
            fd = os.open(part, directory_flags, dir_fd=fds[-1])
            fds.append(fd)
            info = os.fstat(fd)
            _owner_directory(info, f"{label}-directory")
            directory_before.append(info)
        source_fd = os.open(parts[-1], flags, dir_fd=fds[-1])
        fds.append(source_fd)
        before = os.fstat(source_fd)
        _owner_regular(before, label)
        if before.st_size < 1 or before.st_size > max_bytes:
            raise CompareRefusal(f"{label}-size-refused")
        payload = bytearray()
        while len(payload) < before.st_size:
            chunk = os.read(source_fd, min(64 * 1024, before.st_size - len(payload)))
            if not chunk:
                raise CompareRefusal(f"{label}-short-read")
            payload.extend(chunk)
        if os.read(source_fd, 1):
            raise CompareRefusal(f"{label}-grew")
        after = os.fstat(source_fd)
        _owner_regular(after, label)
        if _identity(before) != _identity(after):
            raise CompareRefusal(f"{label}-identity-changed")
        for before_directory, directory_fd in zip(directory_before, fds[:-1]):
            after_directory = os.fstat(directory_fd)
            _owner_directory(after_directory, f"{label}-directory")
            if _identity(before_directory) != _identity(after_directory):
                raise CompareRefusal(f"{label}-directory-changed")
        entry = os.stat(parts[-1], dir_fd=fds[-2], follow_symlinks=False)
        _owner_regular(entry, label)
        if _identity(entry) != _identity(before):
            raise CompareRefusal(f"{label}-entry-changed")
        digest = hashlib.sha256(payload).hexdigest()
        if digest != expected_sha256:
            raise CompareRefusal(f"{label}-hash-mismatch")
        return bytes(payload)
    except OSError as error:
        raise CompareRefusal(f"{label}-open-refused") from error
    finally:
        for fd in reversed(fds):
            try:
                os.close(fd)
            except OSError:
                pass


@dataclass
class ProbeHandle:
    fd: int
    parent_fd: int
    name: str
    identity: tuple[int, int, int, int]
    parent_identity: tuple[int, int, int, int]

    def close(self) -> None:
        for name in ("fd", "parent_fd"):
            value = getattr(self, name)
            if value >= 0:
                os.close(value)
                setattr(self, name, -1)


def _authenticate_probe(path: str, expected_sha256: str | None = None) -> tuple[ProbeHandle, str]:
    if not isinstance(path, str) or not os.path.isabs(path):
        raise CompareRefusal("probe-path-refused")
    if expected_sha256 is not None and expected_sha256 != PINNED_PROBE_SHA256:
        raise CompareRefusal("probe-hash-argument-refused")
    probe_path = pathlib.Path(path)
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    parent_fd = -1
    probe_fd = -1
    try:
        parent_fd = os.open(probe_path.parent, directory_flags)
        parent_before = os.fstat(parent_fd)
        _owner_directory(parent_before, "probe-parent")
        probe_fd = os.open(probe_path.name, flags, dir_fd=parent_fd)
        before = os.fstat(probe_fd)
        _owner_regular(before, "probe", executable=True)
        if before.st_size < 1 or before.st_size > MAX_FILE_BYTES:
            raise CompareRefusal("probe-size-refused")
        digest = hashlib.sha256()
        remaining = before.st_size
        while remaining:
            chunk = os.read(probe_fd, min(64 * 1024, remaining))
            if not chunk:
                raise CompareRefusal("probe-short-read")
            digest.update(chunk)
            remaining -= len(chunk)
        if os.read(probe_fd, 1):
            raise CompareRefusal("probe-grew")
        after = os.fstat(probe_fd)
        _owner_regular(after, "probe", executable=True)
        parent_after = os.fstat(parent_fd)
        _owner_directory(parent_after, "probe-parent")
        if _identity(before) != _identity(after) or _identity(parent_before) != _identity(parent_after):
            raise CompareRefusal("probe-identity-changed")
        entry = os.stat(probe_path.name, dir_fd=parent_fd, follow_symlinks=False)
        _owner_regular(entry, "probe", executable=True)
        if _identity(entry) != _identity(before):
            raise CompareRefusal("probe-entry-changed")
        actual = digest.hexdigest()
        if actual != PINNED_PROBE_SHA256:
            raise CompareRefusal("probe-hash-mismatch")
        handle = ProbeHandle(
            probe_fd,
            parent_fd,
            probe_path.name,
            _identity(before),
            _identity(parent_before),
        )
        probe_fd = -1
        parent_fd = -1
        return handle, actual
    except OSError as error:
        raise CompareRefusal("probe-open-refused") from error
    finally:
        for fd in (probe_fd, parent_fd):
            if fd >= 0:
                os.close(fd)


def _revalidate_probe(handle: ProbeHandle) -> None:
    before = os.fstat(handle.fd)
    _owner_regular(before, "probe", executable=True)
    parent = os.fstat(handle.parent_fd)
    _owner_directory(parent, "probe-parent")
    if _identity(before) != handle.identity or _identity(parent) != handle.parent_identity:
        raise CompareRefusal("probe-post-exec-identity-changed")
    entry = os.stat(handle.name, dir_fd=handle.parent_fd, follow_symlinks=False)
    _owner_regular(entry, "probe", executable=True)
    if _identity(entry) != handle.identity:
        raise CompareRefusal("probe-post-exec-entry-changed")


def _parse_uint32(value: Any) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xFFFFFFFF:
        raise CompareRefusal("corpus-word-refused")
    return value


def _records_to_protocol(records: list[dict[str, Any]]) -> bytes:
    if not isinstance(records, list) or len(records) != 3:
        raise CompareRefusal("corpus-run-count-refused")
    lines: list[str] = []
    baseline_inputs: tuple[int, ...] | None = None
    baseline_outputs: tuple[int, ...] | None = None
    for run, record in enumerate(records):
        if not isinstance(record, dict):
            raise CompareRefusal("corpus-record-refused")
        raw_inputs = record.get("native_rigid_motion_set_rotation_experiment_input_quaternion_bits")
        raw_outputs = record.get("native_rigid_motion_set_rotation_experiment_output_matrix_bits")
        if not isinstance(raw_inputs, list) or not isinstance(raw_outputs, list):
            raise CompareRefusal("corpus-record-shape-refused")
        if len(raw_inputs) != 52 or len(raw_outputs) != 156:
            raise CompareRefusal("corpus-record-shape-refused")
        all_inputs = tuple(_parse_uint32(value) for value in raw_inputs)
        all_outputs = tuple(_parse_uint32(value) for value in raw_outputs)
        if baseline_inputs is None:
            baseline_inputs, baseline_outputs = all_inputs, all_outputs
        elif all_inputs != baseline_inputs or all_outputs != baseline_outputs:
            raise CompareRefusal("corpus-runs-disagree")
        for sample in range(SAMPLES_PER_RUN):
            inputs = all_inputs[sample * 4:sample * 4 + 4]
            outputs = all_outputs[sample * 12:sample * 12 + 12]
            index = run * SAMPLES_PER_RUN + sample
            lines.append(
                f"{index} " + " ".join(f"{word:08x}" for word in inputs + outputs) + "\n"
            )
    payload = "".join(lines).encode("ascii")
    if len(payload) > MAX_PROTOCOL_BYTES or any(len(line) > 512 for line in lines):
        raise CompareRefusal("compare-protocol-too-large")
    return payload


def parse_probe_output(payload: bytes) -> dict[str, int]:
    if not isinstance(payload, bytes) or len(payload) > MAX_OUTPUT_BYTES:
        raise CompareRefusal("probe-output-too-large")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise CompareRefusal("probe-output-encoding-refused") from error
    lines = text.splitlines()
    if len(lines) != RECORD_COUNT + 1 or not text.endswith("\n"):
        raise CompareRefusal("probe-output-record-count-refused")
    statuses = {"matched", "output-mismatch"} | {
        f"refused-{name}" for name in BRIDGE_STATUS_NAMES
    }
    for expected_index, line in enumerate(lines[:RECORD_COUNT]):
        parts = line.split(" ")
        if len(parts) != 2 or parts[0] != str(expected_index) or parts[1] not in statuses:
            raise CompareRefusal("probe-output-record-refused")
    summary = lines[-1].split(" ")
    if len(summary) != 4 or summary[0] != "summary":
        raise CompareRefusal("probe-output-summary-refused")
    values: dict[str, int] = {}
    for item, name in zip(summary[1:], ("matched_lanes", "refused_records", "mismatched_records")):
        key, separator, raw = item.partition("=")
        if separator != "=" or key != name or not raw.isdigit():
            raise CompareRefusal("probe-output-summary-refused")
        values[name] = int(raw)
    record_statuses = [line.split(" ")[1] for line in lines[:RECORD_COUNT]]
    expected = {
        "matched_lanes": 12 * record_statuses.count("matched"),
        "refused_records": sum(status.startswith("refused-") for status in record_statuses),
        "mismatched_records": record_statuses.count("output-mismatch"),
    }
    if values != expected:
        raise CompareRefusal("probe-output-summary-inconsistent")
    values["matched_records"] = record_statuses.count("matched")
    values["refusal_categories"] = {
        name: record_statuses.count(f"refused-{name}")
        for name in BRIDGE_STATUS_NAMES
        if f"refused-{name}" in record_statuses
    }
    return values


def _run_probe(handle: ProbeHandle, payload: bytes) -> bytes:
    if len(payload) > MAX_PROTOCOL_BYTES:
        raise CompareRefusal("compare-protocol-too-large")
    proc_path = f"/proc/self/fd/{handle.fd}"
    if not os.path.exists(proc_path):
        raise CompareRefusal("probe-descriptor-exec-unavailable")
    try:
        process = subprocess.Popen(
            [proc_path],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            close_fds=True,
            pass_fds=(handle.fd,),
        )
    except (OSError, ValueError) as error:
        raise CompareRefusal("probe-exec-refused") from error
    assert process.stdin is not None and process.stdout is not None
    try:
        try:
            process.stdin.write(payload)
            process.stdin.close()
        except OSError as error:
            process.kill()
            process.wait()
            raise CompareRefusal("probe-input-write-refused") from error
        output = bytearray()
        selector = selectors.DefaultSelector()
        selector.register(process.stdout, selectors.EVENT_READ)
        deadline = time.monotonic() + PROBE_TIMEOUT_SECONDS
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                process.kill()
                process.wait()
                raise CompareRefusal("probe-timeout")
            events = selector.select(remaining)
            if events:
                chunk = os.read(process.stdout.fileno(), 4096)
                if chunk:
                    output.extend(chunk)
                    if len(output) > MAX_OUTPUT_BYTES:
                        process.kill()
                        process.wait()
                        raise CompareRefusal("probe-output-too-large")
                else:
                    selector.unregister(process.stdout)
                    break
            if process.poll() is not None and not events:
                break
        returncode = process.wait(timeout=max(0.1, deadline - time.monotonic()))
        if returncode != 0:
            raise CompareRefusal("probe-nonzero")
        return bytes(output)
    except subprocess.TimeoutExpired as error:
        process.kill()
        process.wait()
        raise CompareRefusal("probe-timeout") from error
    finally:
        try:
            selector.close()
        except UnboundLocalError:
            pass
        process.stdout.close()


def _load_admission() -> types.ModuleType:
    source_path = ROOT / "tools" / "admit_set_rotation_semantics.py"
    payload = _read_project_file(
        "tools/admit_set_rotation_semantics.py", ADMISSION_SOURCE_SHA256,
        "admission-source", max_bytes=MAX_SOURCE_BYTES,
    )
    module = types.ModuleType("authenticated_compare_admission")
    module.__file__ = str(source_path)
    module.__file__ = str(source_path)
    try:
        sys.modules[module.__name__] = module
        exec(compile(payload, str(source_path), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise CompareRefusal("admission-source-compile-refused") from error
    return module


def _validate_admission(result: Any, context: Any) -> list[dict[str, Any]]:
    if not isinstance(result, dict) or not isinstance(context, dict):
        raise CompareRefusal("admission-result-refused")
    required = {
        "status": "semantic-admission-corpus-bounded",
        "evaluator_admissible": True,
        "scope": "schema22-exact-13-corpus-only",
        "capture_schema": 22,
        "pine04_runs": 3,
        "normalized_summary_sha256": SET_DIGEST,
        "source_identity_sha256": SOURCE_IDENTITY,
        "range_evidence": RANGE_EVIDENCE,
        "model_lane_matches": 468,
        "model_lane_total": 468,
        "proof_digest": ADMISSION_PROOF_SHA256,
        "refusal_reason": "none",
    }
    if any(result.get(key) != value for key, value in required.items()):
        raise CompareRefusal("admission-proof-refused")
    records = context.get("records")
    if not isinstance(records, list) or len(records) != 3:
        raise CompareRefusal("admission-context-refused")
    return records


def compare_admitted_corpus(
    pine04: list[str], pine05: str, adapter_window_log: str, probe: str,
    expected_probe_sha256: str | None = None,
) -> dict[str, object]:
    if not isinstance(pine04, list) or len(pine04) != 3 or not isinstance(pine05, str):
        raise CompareRefusal("exact-four-roots-required")
    if not isinstance(adapter_window_log, str) or not adapter_window_log:
        raise CompareRefusal("adapter-proof-required")
    admission = _load_admission()
    try:
        admitted, context = admission.admit_set(
            pine04, pine05, adapter_window_log, _return_context=True
        )
    except Exception as error:
        raise CompareRefusal("authenticated-admission-refused") from error
    records = _validate_admission(admitted, context)
    payload = _records_to_protocol(records)
    # Bind the public source chain before executing any private-word comparison.
    _read_project_file("offline/include/ogc/SetRotationNumericBridge.h", BRIDGE_HEADER_SHA256, "bridge-header", max_bytes=MAX_SOURCE_BYTES)
    _read_project_file("offline/src/SetRotationNumericBridge.cpp", BRIDGE_SOURCE_SHA256, "bridge-source", max_bytes=MAX_SOURCE_BYTES)
    _read_project_file("offline/tests/SetRotationNumericBridgeCompareProbe.cpp", PROBE_SOURCE_SHA256, "probe-source", max_bytes=MAX_SOURCE_BYTES)
    _read_project_file("tools/set_rotation_numeric_domain_spec.json", NUMERIC_SPEC_SHA256, "numeric-spec", max_bytes=MAX_SOURCE_BYTES)
    numeric_source = _read_project_file("tools/set_rotation_numeric_domain.py", NUMERIC_SOURCE_SHA256, "numeric-source", max_bytes=MAX_SOURCE_BYTES)
    numeric_module = types.ModuleType("authenticated_compare_numeric_domain")
    numeric_module.__file__ = str(ROOT / "tools" / "set_rotation_numeric_domain.py")
    try:
        exec(compile(numeric_source, "set_rotation_numeric_domain.py", "exec", dont_inherit=True), numeric_module.__dict__)
        certificate = numeric_module.build_certificate()
    except Exception as error:
        raise CompareRefusal("numeric-certificate-refused") from error
    if not isinstance(certificate, dict) or certificate.get("certificate_sha256") != NUMERIC_CERTIFICATE_SHA256:
        raise CompareRefusal("numeric-certificate-mismatch")
    handle, probe_digest = _authenticate_probe(probe, expected_probe_sha256)
    try:
        output = _run_probe(handle, payload)
        summary = parse_probe_output(output)
        _revalidate_probe(handle)
    finally:
        handle.close()
    comparison_accepted = (
        summary["matched_lanes"] == LANE_COUNT
        and summary["refused_records"] == 0
        and summary["mismatched_records"] == 0
    )
    comparison_digest = hashlib.sha256(
        json.dumps(
            {"records": RECORD_COUNT, "matched_lanes": summary["matched_lanes"],
             "refused_records": summary["refused_records"],
             "mismatched_records": summary["mismatched_records"]},
            sort_keys=True, separators=(",", ":")
        ).encode("ascii")
    ).hexdigest()
    return {
        "schema": 1,
        "event": "set-rotation-schema22-owned-bridge-compare",
        "status": "compare-only-mapped" if comparison_accepted else "compare-only-refused",
        "capture_schema": 22,
        "runs": 3,
        "samples": RECORD_COUNT,
        "lanes": LANE_COUNT,
        "matched_lanes": summary["matched_lanes"],
        "refused_records": summary["refused_records"],
        "mismatched_records": summary["mismatched_records"],
        "admission_proof_sha256": ADMISSION_PROOF_SHA256,
        "probe_sha256": probe_digest,
        "bridge_header_sha256": BRIDGE_HEADER_SHA256,
        "bridge_source_sha256": BRIDGE_SOURCE_SHA256,
        "numeric_spec_sha256": NUMERIC_SPEC_SHA256,
        "numeric_certificate_sha256": NUMERIC_CERTIFICATE_SHA256,
        "numeric_source_sha256": NUMERIC_SOURCE_SHA256,
        "probe_source_sha256": PROBE_SOURCE_SHA256,
        "admission_source_sha256": ADMISSION_SOURCE_SHA256,
        "static_spec_sha256": STATIC_SPEC_SHA256,
        "normalized_summary_sha256": SET_DIGEST,
        "source_identity_sha256": SOURCE_IDENTITY,
        "comparison_sha256": comparison_digest,
        "refusal_reason": "none" if comparison_accepted else "bridge-corpus-comparison-refused",
        "refusal_categories": summary["refusal_categories"],
        "production_integration": False,
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pine04", action="append", required=True)
    parser.add_argument("--pine05", required=True)
    parser.add_argument("--adapter-window-log", required=True)
    parser.add_argument("--probe", required=True)
    parser.add_argument(
        "--expected-probe-sha256",
        help="deprecated assertion; the controller uses its internally pinned probe digest",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        result = compare_admitted_corpus(
            args.pine04, args.pine05, args.adapter_window_log,
            args.probe, args.expected_probe_sha256,
        )
    except CompareRefusal:
        print("compare refused: bounded-validation-failure", file=sys.stderr)
        return 2
    except Exception:
        print("compare refused: bounded-validation-failure", file=sys.stderr)
        return 2
    encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    if len(encoded) > 8192:
        print("compare refused: bounded-result-failure", file=sys.stderr)
        return 2
    sys.stdout.buffer.write(encoded)
    return 0 if result["status"] == "compare-only-mapped" else 2


if __name__ == "__main__":
    raise SystemExit(main())
