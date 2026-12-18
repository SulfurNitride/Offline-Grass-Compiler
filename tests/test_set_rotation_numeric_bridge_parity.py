#!/usr/bin/env python3
"""Bounded tracked C++/Python parity harness for the numeric bridge.

The C++ probe and this harness share only the documented LCG seed/generator.
The expected side is the authenticated public numeric-domain module; the
independent Fraction vectors remain in the focused C++ test.  This file is
also a small protocol/parser unit-test module and does not invoke a probe
during normal unittest discovery.
"""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import pathlib
import re
import selectors
import stat
import subprocess
import sys
import time
import types
import unittest
from dataclasses import dataclass
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
NUMERIC_SOURCE_NAME = "set_rotation_numeric_domain.py"
NUMERIC_SOURCE_SHA256 = "2e7d98f0bd82d20d5b1ffa38c4574a1d758e2a7a975474b1a94206576e336bc0"
SEED = 0x13579BDF
VECTOR_COUNT = 500
BOUNDARY_VECTORS = (
    (0x00000000, 0x00000000, 0x00000000, 0x00000000),
    (0x80000000, 0x00000000, 0x80000000, 0x00000000),
    (0x3F800000, 0x00000000, 0x00000000, 0x00000000),
    (0x40000000, 0x00000000, 0x00000000, 0x00000000),
    (0xC0000000, 0x00000000, 0x00000000, 0x00000000),
    (0xBF800000, 0x3F800000, 0x00000000, 0x00000000),
    (0x00800000, 0x00800000, 0x00800000, 0x00800000),
    (0x1F800000, 0x00000000, 0x00000000, 0x00000000),
    (0x00000001, 0x00000000, 0x00000000, 0x00000000),
    (0x7F800000, 0x00000000, 0x00000000, 0x00000000),
)
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_RECORD_BYTES = 512
MAX_OUTPUT_BYTES = VECTOR_COUNT * MAX_RECORD_BYTES
PROBE_TIMEOUT_SECONDS = 10.0
WORD_RE = re.compile(r"^[0-9a-f]{8}$")
INDEX_RE = re.compile(r"^(?:0|[1-9][0-9]*)$")
STATUS_NAMES = {
    "numericReady",
    "inputWordInvalid",
    "inputNonFinite",
    "inputNonzeroSubnormal",
    "inputComponentOutOfSupportedDomain",
    "intermediateNonFinite",
    "intermediateNonzeroSubnormal",
    "arithmeticOverflow",
    "outputEnvelopeExceeded",
    "internalInvariantFailure",
}


class ParityRefusal(ValueError):
    """The bounded probe protocol or parity comparison failed closed."""


@dataclass(frozen=True)
class ProbeRecord:
    index: int
    status: str
    input_words: tuple[int, int, int, int]
    output_words: tuple[int, ...]


def generate_vectors() -> tuple[tuple[int, int, int, int], ...]:
    state = SEED
    vectors: list[tuple[int, int, int, int]] = []
    for words in BOUNDARY_VECTORS:
        vectors.append(words)
    for _ in range(VECTOR_COUNT - len(BOUNDARY_VECTORS)):
        words: list[int] = []
        for _ in range(4):
            state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
            exponent = 1 + (state % 127)
            state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
            words.append((state & 0x80000000) | (exponent << 23) | (state & 0x007FFFFF))
        vectors.append(tuple(words))  # type: ignore[arg-type]
    return tuple(vectors)


def _owner_directory(info: os.stat_result) -> None:
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise ParityRefusal("numeric-source-directory-refused")


def _owner_regular(info: os.stat_result) -> None:
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise ParityRefusal("numeric-source-file-refused")


def _read_authenticated_numeric_source() -> bytes:
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    root_fd = tools_fd = source_fd = -1
    try:
        root_fd = os.open(ROOT, directory_flags)
        root_before = os.fstat(root_fd)
        _owner_directory(root_before)
        tools_fd = os.open("tools", directory_flags, dir_fd=root_fd)
        tools_before = os.fstat(tools_fd)
        _owner_directory(tools_before)
        source_fd = os.open(NUMERIC_SOURCE_NAME, flags, dir_fd=tools_fd)
        source_before = os.fstat(source_fd)
        _owner_regular(source_before)
        if source_before.st_size < 1 or source_before.st_size > MAX_SOURCE_BYTES:
            raise ParityRefusal("numeric-source-size-refused")
        payload = bytearray()
        while len(payload) < source_before.st_size:
            chunk = os.read(source_fd, min(65536, source_before.st_size - len(payload)))
            if not chunk:
                raise ParityRefusal("numeric-source-short-read")
            payload.extend(chunk)
        if os.read(source_fd, 1):
            raise ParityRefusal("numeric-source-grew")
        source_after = os.fstat(source_fd)
        _owner_regular(source_after)
        identity = (source_before.st_dev, source_before.st_ino, source_before.st_size, stat.S_IMODE(source_before.st_mode))
        if identity != (source_after.st_dev, source_after.st_ino, source_after.st_size, stat.S_IMODE(source_after.st_mode)):
            raise ParityRefusal("numeric-source-identity-changed")
        root_after = os.fstat(root_fd)
        tools_after = os.fstat(tools_fd)
        _owner_directory(root_after)
        _owner_directory(tools_after)
        if (root_before.st_dev, root_before.st_ino, stat.S_IMODE(root_before.st_mode)) != (root_after.st_dev, root_after.st_ino, stat.S_IMODE(root_after.st_mode)):
            raise ParityRefusal("numeric-source-root-changed")
        if (tools_before.st_dev, tools_before.st_ino, stat.S_IMODE(tools_before.st_mode)) != (tools_after.st_dev, tools_after.st_ino, stat.S_IMODE(tools_after.st_mode)):
            raise ParityRefusal("numeric-source-tools-changed")
        entry = os.stat(NUMERIC_SOURCE_NAME, dir_fd=tools_fd, follow_symlinks=False)
        _owner_regular(entry)
        if (entry.st_dev, entry.st_ino, entry.st_size, stat.S_IMODE(entry.st_mode)) != identity:
            raise ParityRefusal("numeric-source-entry-changed")
        if hashlib.sha256(payload).hexdigest() != NUMERIC_SOURCE_SHA256:
            raise ParityRefusal("numeric-source-hash-mismatch")
        return bytes(payload)
    except OSError as error:
        raise ParityRefusal("numeric-source-open-refused") from error
    finally:
        for fd in (source_fd, tools_fd, root_fd):
            if fd >= 0:
                os.close(fd)


def _load_authenticated_numeric_module() -> types.ModuleType:
    source = _read_authenticated_numeric_source()
    module = types.ModuleType("authenticated_set_rotation_numeric_domain")
    module.__file__ = str(ROOT / "tools" / NUMERIC_SOURCE_NAME)
    try:
        sys.modules[module.__name__] = module
        code = compile(source, module.__file__, "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise ParityRefusal("numeric-source-compile-refused") from error
    return module


def _parse_word(token: str) -> int:
    if not WORD_RE.fullmatch(token):
        raise ParityRefusal("probe-word-shape-refused")
    return int(token, 16)


def parse_probe_output(payload: bytes | str, *, expected_count: int = VECTOR_COUNT) -> tuple[ProbeRecord, ...]:
    if isinstance(payload, bytes):
        if len(payload) > expected_count * MAX_RECORD_BYTES:
            raise ParityRefusal("probe-output-oversize")
        try:
            text = payload.decode("ascii")
        except UnicodeDecodeError as error:
            raise ParityRefusal("probe-output-encoding-refused") from error
    elif isinstance(payload, str):
        if len(payload.encode("ascii", errors="ignore")) > expected_count * MAX_RECORD_BYTES:
            raise ParityRefusal("probe-output-oversize")
        text = payload
    else:
        raise ParityRefusal("probe-output-type-refused")
    lines = text.splitlines()
    if len(lines) > expected_count:
        raise ParityRefusal("probe-output-too-many-records")
    if len(lines) != expected_count:
        raise ParityRefusal("probe-output-record-count-refused")
    records: list[ProbeRecord] = []
    seen: set[int] = set()
    for line in lines:
        if not line or len(line.encode("ascii", errors="ignore")) > MAX_RECORD_BYTES:
            raise ParityRefusal("probe-record-size-refused")
        if "\t" in line or "  " in line:
            raise ParityRefusal("probe-record-whitespace-refused")
        tokens = line.split(" ")
        if len(tokens) < 6 or not INDEX_RE.fullmatch(tokens[0]) or tokens[1] not in STATUS_NAMES:
            raise ParityRefusal("probe-record-shape-refused")
        index = int(tokens[0])
        if index in seen or index < 0 or index >= expected_count:
            raise ParityRefusal("probe-record-index-refused")
        seen.add(index)
        input_words = tuple(_parse_word(token) for token in tokens[2:6])
        if tokens[1] == "numericReady":
            if len(tokens) != 18:
                raise ParityRefusal("probe-ready-output-shape-refused")
            output_words = tuple(_parse_word(token) for token in tokens[6:])
        else:
            if len(tokens) != 6:
                raise ParityRefusal("probe-refusal-output-shape-refused")
            output_words = ()
        records.append(ProbeRecord(index, tokens[1], input_words, output_words))
    if seen != set(range(expected_count)):
        raise ParityRefusal("probe-record-index-set-refused")
    records.sort(key=lambda record: record.index)
    return tuple(records)


def _expected_status(module: types.ModuleType, words: tuple[int, int, int, int]) -> tuple[str, tuple[int, ...]]:
    try:
        result = module.evaluate_numeric_domain(words)
        output = result.get("output_words")
        if not isinstance(output, tuple) or len(output) != 12:
            raise ParityRefusal("python-output-shape-refused")
        return "numericReady", tuple(int(word) for word in output)
    except module.NumericDomainRefusal as error:
        reason = str(error)
        if "input-word" in reason and "nonfinite" in reason:
            return "inputNonFinite", ()
        if "input-word" in reason and "nonzero-subnormal" in reason:
            return "inputNonzeroSubnormal", ()
        if "input-word" in reason and "component-bound" in reason:
            return "inputComponentOutOfSupportedDomain", ()
        if reason in {"arithmetic-intermediate-refused", "numeric-output-nonfinite-or-subnormal"}:
            return "intermediateNonzeroSubnormal", ()
        if reason == "numeric-output-envelope-refused":
            return "outputEnvelopeExceeded", ()
        if reason == "numeric-evaluation-refused":
            return "internalInvariantFailure", ()
        raise ParityRefusal("python-refusal-mapping-unknown") from error


def _canonical_records(records: tuple[ProbeRecord, ...]) -> bytes:
    value = [
        {
            "index": record.index,
            "status": record.status,
            "input": list(record.input_words),
            "output": list(record.output_words),
        }
        for record in records
    ]
    return json.dumps(value, separators=(",", ":"), sort_keys=True).encode("ascii")


def _summary_digests(records: tuple[ProbeRecord, ...]) -> tuple[str, str, str]:
    corpus = json.dumps([list(record.input_words) for record in records], separators=(",", ":")).encode("ascii")
    statuses = json.dumps([[record.index, record.status] for record in records], separators=(",", ":")).encode("ascii")
    outputs = json.dumps([[record.index, list(record.output_words)] for record in records if record.status == "numericReady"], separators=(",", ":")).encode("ascii")
    return hashlib.sha256(corpus).hexdigest(), hashlib.sha256(statuses).hexdigest(), hashlib.sha256(outputs).hexdigest()


def compare_records(expected: tuple[ProbeRecord, ...], actual: tuple[ProbeRecord, ...]) -> None:
    if len(expected) != len(actual):
        raise ParityRefusal("parity-record-count-mismatch")
    for left, right in zip(expected, actual):
        if left.index != right.index or left.input_words != right.input_words or left.status != right.status:
            raise ParityRefusal(f"parity-record-mismatch-{left.index}")
        if left.status == "numericReady" and left.output_words != right.output_words:
            raise ParityRefusal(f"parity-output-mismatch-{left.index}")


def _run_probe(probe: str) -> bytes:
    try:
        process = subprocess.Popen(
            [probe], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL
        )
    except OSError as error:
        raise ParityRefusal("probe-start-refused") from error
    assert process.stdout is not None
    selector = selectors.DefaultSelector()
    selector.register(process.stdout, selectors.EVENT_READ)
    payload = bytearray()
    deadline = time.monotonic() + PROBE_TIMEOUT_SECONDS
    try:
        while selector.get_map():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                process.kill()
                raise ParityRefusal("probe-timeout")
            events = selector.select(remaining)
            if not events:
                process.kill()
                raise ParityRefusal("probe-timeout")
            for key, _ in events:
                chunk = os.read(key.fd, min(65536, MAX_OUTPUT_BYTES + 1 - len(payload)))
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                payload.extend(chunk)
                if len(payload) > MAX_OUTPUT_BYTES:
                    process.kill()
                    raise ParityRefusal("probe-output-oversize")
        try:
            status = process.wait(timeout=1)
        except subprocess.TimeoutExpired as error:
            process.kill()
            raise ParityRefusal("probe-exit-timeout") from error
        if status != 0:
            raise ParityRefusal("probe-exit-refused")
        return bytes(payload)
    finally:
        selector.close()
        if process.poll() is None:
            process.kill()
            process.wait()


def run_parity(probe: str) -> int:
    try:
        module = _load_authenticated_numeric_module()
        try:
            module.build_certificate()
        except Exception as error:
            raise ParityRefusal("numeric-certificate-refused") from error
        vectors = generate_vectors()
        expected_records = tuple(
            ProbeRecord(
                index,
                status,
                words,
                output,
            )
            for index, words in enumerate(vectors)
            for status, output in (_expected_status(module, words),)
        )
        actual_records = parse_probe_output(_run_probe(probe))
        compare_records(expected_records, actual_records)
        corpus_digest, status_digest, output_digest = _summary_digests(actual_records)
        accepted = sum(record.status == "numericReady" for record in actual_records)
        refused = VECTOR_COUNT - accepted
        print(
            "set-rotation-cpp-python-parity "
            f"schema=1 seed=0x{SEED:08x} count={VECTOR_COUNT} "
            f"accepted={accepted} refused={refused} "
            f"corpus_sha256={corpus_digest} "
            f"status_sha256={status_digest} output_sha256={output_digest}"
        )
        return 0
    except ParityRefusal as error:
        print(f"set-rotation-cpp-python-parity refused: {error}", file=sys.stderr)
        return 2


class ProtocolTests(unittest.TestCase):
    def _ready_line(self) -> str:
        return "0 numericReady 00000000 00000000 00000000 00000000 " + " ".join(["3f800000"] + ["00000000"] * 11)

    def test_parser_accepts_bounded_ready_record(self) -> None:
        records = parse_probe_output(self._ready_line(), expected_count=1)
        self.assertEqual(records[0].status, "numericReady")
        self.assertEqual(len(records[0].output_words), 12)

    def test_parser_rejects_malformed_and_truncated(self) -> None:
        with self.assertRaises(ParityRefusal):
            parse_probe_output("0 unknownStatus 00000000 00000000 00000000 00000000", expected_count=1)
        with self.assertRaises(ParityRefusal):
            parse_probe_output("0 numericReady 00000000 00000000 00000000 00000000", expected_count=1)
        with self.assertRaises(ParityRefusal):
            parse_probe_output("0 numericReady 100000000 00000000 00000000 00000000 " + " ".join(["00000000"] * 12), expected_count=1)

    def test_parser_rejects_oversize_and_too_many_records(self) -> None:
        with self.assertRaises(ParityRefusal):
            parse_probe_output(self._ready_line() + "x" * MAX_RECORD_BYTES, expected_count=1)
        with self.assertRaises(ParityRefusal):
            parse_probe_output(self._ready_line() + "\n" + self._ready_line().replace("0 ", "1 ", 1), expected_count=1)

    def test_comparator_rejects_one_bit_output_change(self) -> None:
        expected = parse_probe_output(self._ready_line(), expected_count=1)
        changed = self._ready_line().replace("3f800000", "3f800001", 1)
        actual = parse_probe_output(changed, expected_count=1)
        with self.assertRaises(ParityRefusal):
            compare_records(expected, actual)

    def test_generator_is_exactly_bounded(self) -> None:
        vectors = generate_vectors()
        self.assertEqual(len(vectors), VECTOR_COUNT)
        self.assertEqual(vectors[0], BOUNDARY_VECTORS[0])
        self.assertEqual(vectors[7], BOUNDARY_VECTORS[7])


if __name__ == "__main__":
    if "--probe" in sys.argv:
        if len(sys.argv) != 3 or sys.argv[1] != "--probe":
            print("set-rotation-cpp-python-parity refused: probe-argument-refused", file=sys.stderr)
            raise SystemExit(2)
        probe_path = sys.argv[2]
        raise SystemExit(run_parity(probe_path))
    unittest.main()
