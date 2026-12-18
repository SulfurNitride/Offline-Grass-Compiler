#!/usr/bin/env python3
"""Prove and evaluate the disconnected SetRotation numeric safe domain.

This module is a public, diagnostic-only numeric seam.  It authenticates the
tracked normalized helper specification and a small numeric-domain artifact,
derives a magnitude envelope for every arithmetic region, and then delegates
the already authenticated clean-room bit model for one arbitrary input in the
declared operational domain.  It never reads captures and is not imported by
production, collision, provider, compile-plan, CLI, or CGID code.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import pathlib
import stat
import sys
import types
from typing import Any, Iterable


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_ARTIFACT_BYTES = 128 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
NUMERIC_SPEC_NAME = "set_rotation_numeric_domain_spec.json"
STATIC_SPEC_NAME = "set_rotation_static_ir_spec.json"
ADMISSION_SOURCE_NAME = "admit_set_rotation_semantics.py"
NUMERIC_SPEC_SHA256 = "f59ca23c8fd7f521349842ba582d01c48d28deaa3f4e23468b7a7eb70eab33de"
STATIC_SPEC_SHA256 = "68247b2184b5456552536f0d9165554946123a88c6342360509cdfb811400954"
ADMISSION_SOURCE_SHA256 = "406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d"
HELPER_INSTRUCTION_COUNT = 40
HELPER_TERMINAL_DELTA = 150
HELPER_SEMANTIC_SHA256 = "f1622b2cf4579cb6376bba937700050ec180b2bea4a14cb77b99f37be0a66139"
MAX_ABS_INPUT = 2
MAX_ABS_ENVELOPE = 17
ENVELOPE_CEILING = 32
CLASSES = (
    "sign-mask-vector-low-zero-high-sign",
    "scalar-one-vector",
    "sign-mask-vector-middle-zero",
)
EXPECTED_CONSTANTS = (
    (0, 0x80000000, 0x80000000, 0x80000000),
    (0x3F800000, 0, 0, 0),
    (0x80000000, 0, 0x80000000, 0x80000000),
)


class NumericDomainRefusal(ValueError):
    """The numeric certificate or operational input is not admissible."""


class DuplicateKeyError(ValueError):
    """A closed JSON object contains a duplicate member."""


def _pairs_without_duplicates(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    value: dict[str, Any] = {}
    for key, item in pairs:
        if key in value:
            raise DuplicateKeyError("duplicate JSON member")
        value[key] = item
    return value


def _owner_directory(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise NumericDomainRefusal(f"{label}-directory-refused")


def _owner_regular(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise NumericDomainRefusal(f"{label}-file-refused")


def _read_authenticated_file(name: str, expected_sha256: str, label: str) -> bytes:
    """Read one owner-only tracked tool artifact through held descriptors."""

    if "/" in name or not name or name in {".", ".."}:
        raise NumericDomainRefusal(f"{label}-path-refused")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    root_fd = -1
    tools_fd = -1
    source_fd = -1
    try:
        root_fd = os.open(ROOT, directory_flags)
        root_before = os.fstat(root_fd)
        _owner_directory(root_before, f"{label}-root")
        tools_fd = os.open("tools", directory_flags, dir_fd=root_fd)
        tools_before = os.fstat(tools_fd)
        _owner_directory(tools_before, f"{label}-tools")
        source_fd = os.open(name, flags, dir_fd=tools_fd)
        before = os.fstat(source_fd)
        _owner_regular(before, label)
        if before.st_size < 1 or before.st_size > MAX_ARTIFACT_BYTES:
            raise NumericDomainRefusal(f"{label}-size-refused")
        payload = bytearray()
        while len(payload) < before.st_size:
            chunk = os.read(source_fd, min(64 * 1024, before.st_size - len(payload)))
            if not chunk:
                raise NumericDomainRefusal(f"{label}-short-read")
            payload.extend(chunk)
        if os.read(source_fd, 1):
            raise NumericDomainRefusal(f"{label}-grew")
        after = os.fstat(source_fd)
        _owner_regular(after, label)
        identity = (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
        if identity != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)):
            raise NumericDomainRefusal(f"{label}-identity-changed")
        root_after = os.fstat(root_fd)
        tools_after = os.fstat(tools_fd)
        _owner_directory(root_after, f"{label}-root")
        _owner_directory(tools_after, f"{label}-tools")
        if (
            (root_before.st_dev, root_before.st_ino, stat.S_IMODE(root_before.st_mode))
            != (root_after.st_dev, root_after.st_ino, stat.S_IMODE(root_after.st_mode))
            or (tools_before.st_dev, tools_before.st_ino, stat.S_IMODE(tools_before.st_mode))
            != (tools_after.st_dev, tools_after.st_ino, stat.S_IMODE(tools_after.st_mode))
        ):
            raise NumericDomainRefusal(f"{label}-directory-changed")
        entry = os.stat(name, dir_fd=tools_fd, follow_symlinks=False)
        _owner_regular(entry, label)
        if (entry.st_dev, entry.st_ino, entry.st_size, stat.S_IMODE(entry.st_mode)) != identity:
            raise NumericDomainRefusal(f"{label}-entry-changed")
        digest = hashlib.sha256(payload).hexdigest()
        if digest != expected_sha256:
            raise NumericDomainRefusal(f"{label}-hash-mismatch")
        return bytes(payload)
    except OSError as error:
        raise NumericDomainRefusal(f"{label}-open-refused") from error
    finally:
        for fd in (source_fd, tools_fd, root_fd):
            if fd >= 0:
                os.close(fd)


def _read_json(name: str, expected_sha256: str, label: str) -> dict[str, Any]:
    payload = _read_authenticated_file(name, expected_sha256, label)
    try:
        value = json.loads(payload, object_pairs_hook=_pairs_without_duplicates)
    except Exception as error:
        raise NumericDomainRefusal(f"{label}-json-refused") from error
    if not isinstance(value, dict):
        raise NumericDomainRefusal(f"{label}-root-refused")
    return value


def _digest_json(value: Any) -> str:
    return hashlib.sha256(
        json.dumps(value, sort_keys=True, separators=(",", ":")).encode("ascii")
    ).hexdigest()


def _require_exact_keys(value: dict[str, Any], expected: set[str], label: str) -> None:
    if set(value) != expected:
        raise NumericDomainRefusal(f"{label}-keys-refused")


def _canonical_signature(instructions: list[list[Any]], window_size: int, terminal: int) -> str:
    return _digest_json(
        {
            "instruction_count": len(instructions),
            "window_size": window_size,
            "terminal_rva_delta": terminal,
            "instructions": instructions,
        }
    )


def _validate_graph(static_spec: dict[str, Any], numeric_spec: dict[str, Any]) -> dict[int, tuple[str, str]]:
    helper = static_spec.get("helper")
    if not isinstance(helper, dict):
        raise NumericDomainRefusal("numeric-helper-missing")
    instructions = helper.get("instructions")
    if (
        helper.get("instruction_count") != HELPER_INSTRUCTION_COUNT
        or helper.get("terminal_rva_delta") != HELPER_TERMINAL_DELTA
        or helper.get("semantic_sha256") != HELPER_SEMANTIC_SHA256
        or helper.get("window_size") != 151
        or not isinstance(instructions, list)
        or len(instructions) != HELPER_INSTRUCTION_COUNT
    ):
        raise NumericDomainRefusal("numeric-helper-identity-refused")
    if _canonical_signature(instructions, helper["window_size"], helper["terminal_rva_delta"]) != HELPER_SEMANTIC_SHA256:
        raise NumericDomainRefusal("numeric-helper-order-refused")
    by_delta: dict[int, tuple[str, str]] = {}
    previous_end = 0
    allowed = {
        "add", "addps", "addss", "movaps", "movhlps", "movss", "mulps",
        "mulss", "ret", "shufps", "sub", "subps", "subss", "xorps",
    }
    for item in instructions:
        if not isinstance(item, list) or len(item) != 4:
            raise NumericDomainRefusal("numeric-helper-instruction-refused")
        delta, size, mnemonic, operands = item
        if (
            isinstance(delta, bool) or not isinstance(delta, int)
            or isinstance(size, bool) or not isinstance(size, int)
            or not isinstance(mnemonic, str) or not isinstance(operands, str)
            or delta != previous_end or size <= 0 or mnemonic not in allowed
        ):
            raise NumericDomainRefusal("numeric-helper-instruction-refused")
        by_delta[delta] = (mnemonic, operands)
        previous_end = delta + size
    if previous_end != HELPER_TERMINAL_DELTA + 1 or by_delta.get(150) != ("ret", ""):
        raise NumericDomainRefusal("numeric-helper-coverage-refused")
    offsets = numeric_spec.get("operation_offsets")
    if not isinstance(offsets, dict):
        raise NumericDomainRefusal("numeric-operation-offsets-refused")
    expected_offsets = {
        "source_load": 20,
        "input_add": 29,
        "source_shuffles": [32, 39, 50, 54],
        "scalar_input_product": 43,
        "packed_products": [58, 61],
        "constant_loads": [4, 64],
        "constant_xor": [71, 92, 98],
        "scalar_add_subtract": [81, 88, 104, 111],
        "packed_subtract": [101, 108],
        "output_shuffles": [123, 127, 130],
        "output_stores": [120, 134, 142],
    }
    if offsets != expected_offsets:
        raise NumericDomainRefusal("numeric-operation-offsets-refused")
    exact_operations = {
        4: ("movaps", "constant-slot-0,%xmm2"),
        20: ("movaps", "(%rdx),%xmm7"),
        29: ("addps", "%xmm7,%xmm1"),
        32: ("shufps", "$0x41,%xmm7,%xmm0"),
        39: ("shufps", "$0xfe,%xmm7,%xmm7"),
        43: ("mulss", "%xmm1,%xmm4"),
        50: ("shufps", "$0xa5,%xmm1,%xmm6"),
        54: ("shufps", "$0x1a,%xmm1,%xmm1"),
        58: ("mulps", "%xmm1,%xmm7"),
        61: ("mulps", "%xmm0,%xmm6"),
        64: ("movaps", "constant-slot-1,%xmm0"),
        71: ("xorps", "constant-slot-2,%xmm7"),
        81: ("addss", "%xmm0,%xmm7"),
        88: ("subss", "%xmm4,%xmm5"),
        92: ("xorps", "%xmm2,%xmm3"),
        98: ("xorps", "%xmm2,%xmm7"),
        101: ("subps", "%xmm3,%xmm1"),
        104: ("movss", "%xmm4,%xmm3"),
        108: ("subps", "%xmm3,%xmm7"),
        111: ("subss", "%xmm6,%xmm5"),
        120: ("movaps", "%xmm1,(%rcx)"),
        123: ("shufps", "$0xb1,%xmm7,%xmm7"),
        127: ("movhlps", "%xmm7,%xmm1"),
        130: ("shufps", "$0x8d,%xmm5,%xmm1"),
        134: ("movaps", "%xmm7,0x10(%rcx)"),
        142: ("movaps", "%xmm1,0x20(%rcx)"),
    }
    if any(by_delta.get(delta) != value for delta, value in exact_operations.items()):
        raise NumericDomainRefusal("numeric-operation-identity-refused")
    return by_delta


def _derive_bounds(static_spec: dict[str, Any], numeric_spec: dict[str, Any]) -> list[dict[str, int | str]]:
    _validate_graph(static_spec, numeric_spec)
    # Each operation is a straight-line bound proof.  Shuffles and sign-XOR
    # preserve magnitude; the only growth steps are the explicitly listed
    # add/subtract/product nodes.  The arithmetic is over exact magnitudes,
    # before the per-instruction binary32 rounding seam.
    nodes = [
        ("input-lanes", 2),
        ("source-shuffles", 2),
        ("duplicated-input-add", 2 * 2),
        ("scalar-input-product", 2 * 4),
        ("packed-products", 8),
        ("sign-xor-products", 8),
        ("add-one-lane", 8 + 1),
        ("first-scalar-subtraction", 8 + 1),
        ("packed-column-subtractions", 9 + 8),
        ("second-scalar-subtraction", 9 + 8),
        ("output-shuffles", 17),
        ("three-output-stores", 17),
    ]
    declared = numeric_spec.get("bound_nodes")
    expected = [{"name": name, "bound": bound} for name, bound in nodes]
    if declared != expected:
        raise NumericDomainRefusal("numeric-bound-table-refused")
    if max(bound for _, bound in nodes) != MAX_ABS_ENVELOPE:
        raise NumericDomainRefusal("numeric-envelope-refused")
    if MAX_ABS_ENVELOPE > ENVELOPE_CEILING:
        raise NumericDomainRefusal("numeric-envelope-ceiling-refused")
    return expected


def _validate_artifact_contract(numeric_spec: dict[str, Any], static_spec: dict[str, Any]) -> None:
    _require_exact_keys(
        numeric_spec,
        {
            "schema", "event", "runtime", "static_ir_spec", "static_ir_spec_sha256",
            "helper_instruction_count", "helper_semantic_sha256", "domain", "bound_nodes",
            "operation_offsets", "production_integration", "native_semantics",
        },
        "numeric-spec",
    )
    if (
        numeric_spec["schema"] != 2
        or numeric_spec["event"] != "set-rotation-numeric-domain"
        or numeric_spec["runtime"] != "1.6.1170.0"
        or numeric_spec["static_ir_spec"] != "tools/set_rotation_static_ir_spec.json"
        or numeric_spec["static_ir_spec_sha256"] != STATIC_SPEC_SHA256
        or numeric_spec["helper_instruction_count"] != HELPER_INSTRUCTION_COUNT
        or numeric_spec["helper_semantic_sha256"] != HELPER_SEMANTIC_SHA256
        or numeric_spec["production_integration"] is not False
        or numeric_spec["native_semantics"] != "unknown-refused"
    ):
        raise NumericDomainRefusal("numeric-spec-identity-refused")
    domain = numeric_spec["domain"]
    if not isinstance(domain, dict):
        raise NumericDomainRefusal("numeric-domain-shape-refused")
    expected_domain = {
        "input_word_count": 4,
        "component_abs_max": 2,
        "component_abs_max_bits": 0x40000000,
        "signed_zero_allowed": True,
        "finite_only": True,
        "nonzero_subnormal_refused": True,
        "rounding": "binary32-nearest-even-per-arithmetic-instruction",
        "fma_or_reassociation": "forbidden",
        "max_abs_envelope": 17,
        "envelope_ceiling": 32,
        "execution_requirement": "every-intermediate-and-output-finite-normal-or-zero",
        "output_word_count": 12,
    }
    if domain != expected_domain:
        raise NumericDomainRefusal("numeric-domain-contract-refused")
    if (
        static_spec.get("schema") != 1
        or static_spec.get("event") != "set-rotation-static-helper-ir"
        or static_spec.get("runtime") != "1.6.1170.0"
    ):
        raise NumericDomainRefusal("numeric-static-spec-identity-refused")


def build_certificate() -> dict[str, Any]:
    numeric_spec = _read_json(NUMERIC_SPEC_NAME, NUMERIC_SPEC_SHA256, "numeric-spec")
    static_spec = _read_json(STATIC_SPEC_NAME, STATIC_SPEC_SHA256, "static-spec")
    _validate_artifact_contract(numeric_spec, static_spec)
    bounds = _derive_bounds(static_spec, numeric_spec)
    admission = _load_authenticated_admission()
    try:
        named_constants = admission._semantic_constants(CLASSES)
    except Exception as error:
        raise NumericDomainRefusal("admission-constant-contract-refused") from error
    if tuple(tuple(vector) for vector in named_constants) != EXPECTED_CONSTANTS:
        raise NumericDomainRefusal("admission-constant-contract-refused")
    certificate: dict[str, Any] = {
        "schema": 2,
        "event": "set-rotation-numeric-domain-certificate",
        "status": "numeric-domain-proven",
        "scope": "diagnostic-numeric-only",
        "input_domain": "finite-binary32-four-words-abs-component-at-most-two",
        "signed_zero": "allowed",
        "nonzero_subnormal": "refused-at-input-and-every-arithmetic-intermediate-or-output",
        "rounding": "binary32-nearest-even-per-arithmetic-instruction",
        "fma_reassociation": "forbidden",
        "max_abs_envelope": MAX_ABS_ENVELOPE,
        "envelope_ceiling": ENVELOPE_CEILING,
        "bound_nodes": bounds,
        "helper_instruction_count": HELPER_INSTRUCTION_COUNT,
        "helper_semantic_sha256": HELPER_SEMANTIC_SHA256,
        "named_constants": "positive-zero-binary32-one-sign-mask-vectors",
        "numeric_spec_sha256": NUMERIC_SPEC_SHA256,
        "static_ir_spec_sha256": STATIC_SPEC_SHA256,
        "admission_source_sha256": ADMISSION_SOURCE_SHA256,
        "execution_requirement": "successful-finite-normal-or-zero-execution-required",
        "native_ownership": "unknown-refused",
        "production_integration": False,
    }
    certificate["certificate_sha256"] = _digest_json(certificate)
    return certificate


def _validate_word(word: Any, index: int) -> int:
    if isinstance(word, bool) or not isinstance(word, int) or not 0 <= word <= 0xFFFFFFFF:
        raise NumericDomainRefusal(f"input-word-{index}-not-uint32")
    exponent = (word >> 23) & 0xFF
    fraction = word & 0x7FFFFF
    if exponent == 0xFF:
        raise NumericDomainRefusal(f"input-word-{index}-nonfinite")
    if exponent == 0 and fraction:
        raise NumericDomainRefusal(f"input-word-{index}-nonzero-subnormal")
    # abs(x) <= 2.0 is exactly the exponent/fraction condition below.  The
    # sign bit is deliberately ignored, so both +2 and -2 are admitted while
    # the next representable value on either side is refused.
    if exponent > 128 or (exponent == 128 and fraction != 0):
        raise NumericDomainRefusal(f"input-word-{index}-component-bound")
    return word


def validate_numeric_input(words: Iterable[Any]) -> tuple[int, int, int, int]:
    if isinstance(words, (str, bytes, bytearray)):
        raise NumericDomainRefusal("input-is-not-four-words")
    try:
        iterator = iter(words)
    except Exception:
        raise NumericDomainRefusal("input-is-not-iterable") from None
    values: list[Any] = []
    for _ in range(5):
        try:
            values.append(next(iterator))
        except StopIteration:
            break
        except Exception:
            raise NumericDomainRefusal("input-iteration-refused") from None
    if len(values) != 4:
        raise NumericDomainRefusal("input-is-not-four-words")
    return tuple(_validate_word(word, index) for index, word in enumerate(values))  # type: ignore[return-value]


def _word_is_normal_or_zero(word: Any) -> bool:
    return isinstance(word, int) and 0 <= word <= 0xFFFFFFFF and not (
        (word >> 23) & 0xFF == 0xFF
        or ((word >> 23) & 0xFF == 0 and word & 0x7FFFFF)
    )


def _word_abs_at_most_seventeen(word: int) -> bool:
    exponent = (word >> 23) & 0xFF
    fraction = word & 0x7FFFFF
    if exponent == 0:
        return fraction == 0
    unbiased = exponent - 127
    if unbiased < 4:
        return True
    if unbiased > 4:
        return False
    return ((1 << 23) | fraction) <= 17 * (1 << 19)


def _load_authenticated_admission() -> types.ModuleType:
    source = _read_authenticated_file(ADMISSION_SOURCE_NAME, ADMISSION_SOURCE_SHA256, "admission-source")
    module = types.ModuleType("authenticated_set_rotation_numeric_admission")
    module.__file__ = str(ROOT / "tools" / ADMISSION_SOURCE_NAME)
    try:
        sys.modules[module.__name__] = module
        code = compile(source, module.__file__, "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise NumericDomainRefusal("admission-source-compile-refused") from error
    return module


def evaluate_numeric_domain(words: Iterable[Any]) -> dict[str, Any]:
    """Evaluate one arbitrary word tuple within the authenticated numeric domain."""

    certificate = build_certificate()
    validated = validate_numeric_input(words)
    admission = _load_authenticated_admission()
    try:
        output = admission.evaluate_candidate(list(validated), CLASSES)
    except Exception as error:
        # The clean-room model refuses any non-normal/subnormal intermediate;
        # expose only the bounded operational category to callers.
        if error.__class__.__name__ == "ModelRefusal":
            raise NumericDomainRefusal("arithmetic-intermediate-refused") from None
        raise NumericDomainRefusal("numeric-evaluation-refused") from error
    if not isinstance(output, list) or len(output) != 12:
        raise NumericDomainRefusal("numeric-output-shape-refused")
    if any(not _word_is_normal_or_zero(word) for word in output):
        raise NumericDomainRefusal("numeric-output-nonfinite-or-subnormal")
    if any(not _word_abs_at_most_seventeen(word) for word in output):
        raise NumericDomainRefusal("numeric-output-envelope-refused")
    output_digest = hashlib.sha256(json.dumps(output, separators=(",", ":")).encode("ascii")).hexdigest()
    return {
        "schema": 2,
        "event": "set-rotation-numeric-diagnostic-evaluation",
        "status": "evaluated-diagnostic-numeric-domain",
        "scope": "diagnostic-numeric-only",
        "input_domain": "finite-binary32-four-words-abs-component-at-most-two",
        "output_words": tuple(output),
        "output_digest": output_digest,
        "certificate_sha256": certificate["certificate_sha256"],
        "production_integration": False,
    }


def _parse_word(value: str) -> int:
    try:
        parsed = int(value, 0)
    except ValueError as error:
        raise argparse.ArgumentTypeError("word must be an integer") from error
    if not 0 <= parsed <= 0xFFFFFFFF:
        raise argparse.ArgumentTypeError("word is outside uint32")
    return parsed


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--word", action="append", type=_parse_word, help="one binary32 word; provide exactly four for evaluation")
    args = parser.parse_args(argv)
    try:
        if args.word is None:
            result = build_certificate()
        else:
            if len(args.word) != 4:
                raise NumericDomainRefusal("exactly-four-input-words-required")
            result = evaluate_numeric_domain(args.word)
            result = {key: value for key, value in result.items() if key != "output_words"}
        encoded = json.dumps(result, sort_keys=True, separators=(",", ":"))
        if len(encoded.encode("ascii")) > MAX_ARTIFACT_BYTES:
            raise NumericDomainRefusal("numeric-result-size-refused")
        print(encoded)
        return 0
    except NumericDomainRefusal:
        print("numeric domain refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
