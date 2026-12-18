#!/usr/bin/env python3
"""Verify the bounded, normalized SetRotation helper proof boundary.

The input is a tracked semantic specification generated from already reviewed
private code-window and schema-22 evidence.  This tool never reads executable
bytes, prints private paths, or treats the through-path experiment as an
arithmetic implementation.  The current proof is intentionally refused: the
held same-image constant bytes are authenticated only within the private
evidence boundary, while their semantic association and MXCSR/domain
evidence are not proven well enough for a clean-room evaluator.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SPEC = ROOT / "tools" / "set_rotation_static_ir_spec.json"
SCHEMA = 1
EVENT = "set-rotation-static-helper-ir"
MAX_SPEC_BYTES = 64 * 1024
MAX_RESULT_BYTES = 8 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
SAFE_COMPONENT = re.compile(r"^[A-Za-z0-9._-]+$")

HELPER_RVA = 0xA89B70
HELPER_END_RVA = 0xA89C07
HELPER_SIZE = 151
HELPER_SHA256 = "09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885"
HELPER_COUNT = 40
HELPER_TERMINAL_DELTA = 150
HELPER_SEMANTIC_SHA256 = "f1622b2cf4579cb6376bba937700050ec180b2bea4a14cb77b99f37be0a66139"

CALLER_RVA = 0xBE65D0
CALLER_END_RVA = 0xBE665B
CALLER_SIZE = 139
CALLER_SHA256 = "6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54"
CALLER_COUNT = 37
CALLER_TERMINAL_DELTA = 138
CALLER_SEMANTIC_SHA256 = "1efcc970f006362c72673d31d5851dbb3129e273ce94d547d2ba5fda0c481eaf"

CALL_RVA = 0xBE65FE
POST_CALL_RVA = 0xBE6603
CONSTANT_RVAS = (0x193B300, 0x193AF40, 0x193B310)

EXPECTED_EVIDENCE = {
    "capture_schema": 22,
    "pine04_runs": 3,
    "pine05_absence_verified": True,
    "range_evidence_sha256": "6d06357058aa08f00a984805ce7d5095b048847df0adfe9d015aeeaac4dbcad8",
    "normalized_summary_sha256": "4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154",
    "source_identity_sha256": "67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f",
    "corpus_validator": "tools/validate_collision_evidence_set.py",
    "corpus_validator_sha256": "07426a24bb61401e180feb1a32e7784c21de3e9500fc59192fc22fa23b4ce00b",
    "decoder": "tools/analyze_loaded_window.py",
    "decoder_sha256": "a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25",
}


@dataclass(frozen=True)
class SourceAttestation:
    digest: str
    size: int
    device: int
    inode: int


class DuplicateKeyError(ValueError):
    """A closed JSON object contains a duplicate member name."""


def _no_duplicate_pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    value: dict[str, Any] = {}
    for key, item in pairs:
        if key in value:
            raise DuplicateKeyError("duplicate JSON member")
        value[key] = item
    return value

ALLOWED_HELPER_MNEMONICS = {
    "add", "addps", "addss", "movaps", "movhlps", "movss", "mulps",
    "mulss", "ret", "shufps", "sub", "subps", "subss", "xorps",
}
ALLOWED_CALLER_MNEMONICS = {
    "add", "addps", "call", "mov", "movaps", "movl", "movss", "mulps",
    "pop", "push", "ret", "shufps", "sub", "xorps", "decoder-continuation",
}


class StaticProofError(ValueError):
    """The normalized proof does not satisfy the closed contract."""


def _reject_unknown(value: dict[str, Any], allowed: set[str], label: str) -> None:
    unknown = set(value) - allowed
    if unknown:
        raise StaticProofError(f"{label} contains unknown fields")


def _require(value: dict[str, Any], required: set[str], label: str) -> None:
    missing = required - set(value)
    if missing:
        raise StaticProofError(f"{label} is missing required fields")


def _uint(value: Any, label: str, *, maximum: int = 0xFFFFFFFF) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= maximum:
        raise StaticProofError(f"{label} is not a bounded unsigned integer")
    return value


def _digest(value: Any, label: str) -> str:
    if (
        not isinstance(value, str)
        or len(value) != 64
        or any(char not in "0123456789abcdef" for char in value)
    ):
        raise StaticProofError(f"{label} is not a lowercase SHA-256 digest")
    return value


def _owner_regular(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise StaticProofError(f"{label} is not an owner-only regular file")


def _owner_directory(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise StaticProofError(f"{label} is not an owner-only directory")


def _open_source_parent(root: Path, relative_name: str) -> tuple[int, str]:
    if not root.is_absolute() or not relative_name or "\x00" in relative_name:
        raise StaticProofError("referenced source path is not canonical")
    components = relative_name.split("/")
    if len(components) < 2 or any(
        not component or component in {".", ".."} or SAFE_COMPONENT.fullmatch(component) is None
        for component in components
    ):
        raise StaticProofError("referenced source path escapes the repository root")
    directory_flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        parent_fd = os.open(root, directory_flags)
    except OSError as error:
        raise StaticProofError("referenced source root cannot be opened") from error
    try:
        _owner_directory(os.fstat(parent_fd), "referenced source root")
        for component in components[:-1]:
            try:
                child_fd = os.open(component, directory_flags, dir_fd=parent_fd)
            except OSError as error:
                raise StaticProofError("referenced source directory cannot be opened") from error
            try:
                _owner_directory(os.fstat(child_fd), "referenced source directory")
            except Exception:
                os.close(child_fd)
                raise
            os.close(parent_fd)
            parent_fd = child_fd
        return parent_fd, components[-1]
    except Exception:
        os.close(parent_fd)
        raise


def _authenticate_source(root: Path, relative_name: str, expected_sha256: str, label: str) -> SourceAttestation:
    parent_fd, leaf = _open_source_parent(root, relative_name)
    source_fd = -1
    try:
        parent_before = os.fstat(parent_fd)
        _owner_directory(parent_before, f"{label} parent directory")
        source_flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
        try:
            source_fd = os.open(leaf, source_flags, dir_fd=parent_fd)
        except OSError as error:
            raise StaticProofError(f"{label} cannot be opened safely") from error
        before = os.fstat(source_fd)
        _owner_regular(before, label)
        if before.st_size < 1 or before.st_size > MAX_SOURCE_BYTES:
            raise StaticProofError(f"{label} exceeds its bound")
        digest = hashlib.sha256()
        remaining = before.st_size
        while remaining:
            chunk = os.read(source_fd, min(64 * 1024, remaining))
            if not chunk:
                raise StaticProofError(f"{label} became short")
            digest.update(chunk)
            remaining -= len(chunk)
        if os.read(source_fd, 1):
            raise StaticProofError(f"{label} grew during readback")
        after = os.fstat(source_fd)
        _owner_regular(after, label)
        if (
            (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
            != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode))
        ):
            raise StaticProofError(f"{label} changed during readback")
        try:
            entry = os.stat(leaf, dir_fd=parent_fd, follow_symlinks=False)
        except OSError as error:
            raise StaticProofError(f"{label} entry cannot be revalidated") from error
        _owner_regular(entry, label)
        if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, before.st_size):
            raise StaticProofError(f"{label} entry identity changed")
        parent_after = os.fstat(parent_fd)
        _owner_directory(parent_after, f"{label} parent directory")
        if (
            (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode))
            != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode))
        ):
            raise StaticProofError(f"{label} parent directory changed")
        actual = digest.hexdigest()
        if actual != expected_sha256:
            raise StaticProofError(f"{label} hash does not match its reviewed pin")
        return SourceAttestation(actual, before.st_size, before.st_dev, before.st_ino)
    finally:
        if source_fd >= 0:
            os.close(source_fd)
        os.close(parent_fd)


def _authenticate_referenced_sources(evidence: dict[str, Any], *, source_root: Path = ROOT) -> dict[str, SourceAttestation]:
    references = (
        ("decoder", "decoder_sha256", "decoder source"),
        ("corpus_validator", "corpus_validator_sha256", "corpus validator source"),
    )
    attestations: dict[str, SourceAttestation] = {}
    for name_field, digest_field, label in references:
        relative_name = evidence.get(name_field)
        expected_sha256 = evidence.get(digest_field)
        if relative_name != EXPECTED_EVIDENCE[name_field] or expected_sha256 != EXPECTED_EVIDENCE[digest_field]:
            raise StaticProofError(f"{label} pin is not canonical")
        attestations[name_field] = _authenticate_source(source_root, relative_name, expected_sha256, label)
    return attestations


def _read_spec(path: Path) -> tuple[dict[str, Any], bytes]:
    if not path.is_absolute() or "\x00" in str(path):
        raise StaticProofError("spec path is not canonical")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        fd = os.open(path, flags)
    except OSError as error:
        raise StaticProofError("spec cannot be opened safely") from error
    try:
        info = os.fstat(fd)
        if (
            not stat.S_ISREG(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) & 0o022
            or info.st_size < 2
            or info.st_size > MAX_SPEC_BYTES
        ):
            raise StaticProofError("spec is not a bounded owner-only regular file")
        payload = b""
        while len(payload) < info.st_size:
            chunk = os.read(fd, min(8192, info.st_size - len(payload)))
            if not chunk:
                raise StaticProofError("spec became short")
            payload += chunk
        if os.read(fd, 1):
            raise StaticProofError("spec grew during read")
        after = os.fstat(fd)
        if (after.st_dev, after.st_ino, after.st_size) != (info.st_dev, info.st_ino, info.st_size):
            raise StaticProofError("spec changed during read")
    finally:
        os.close(fd)
    try:
        entry = os.stat(path, follow_symlinks=False)
    except OSError as error:
        raise StaticProofError("spec identity cannot be revalidated") from error
    if (entry.st_dev, entry.st_ino, entry.st_size) != (info.st_dev, info.st_ino, info.st_size):
        raise StaticProofError("spec entry identity changed")
    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=_no_duplicate_pairs)
    except (UnicodeDecodeError, json.JSONDecodeError, DuplicateKeyError) as error:
        raise StaticProofError("spec is not canonical JSON") from error
    if not isinstance(value, dict):
        raise StaticProofError("spec root is not an object")
    return value, payload


def _canonical_signature(instructions: list[list[Any]], window_size: int, terminal: int) -> str:
    value = {
        "window_size": window_size,
        "instruction_count": len(instructions),
        "terminal_rva_delta": terminal,
        "instructions": instructions,
    }
    encoded = json.dumps(value, sort_keys=True, separators=(",", ":")).encode("ascii")
    return hashlib.sha256(encoded).hexdigest()


def _validate_instructions(
    value: Any,
    *,
    label: str,
    window_size: int,
    count: int,
    terminal: int,
    allowed: set[str],
    semantic_sha256: str,
) -> list[list[Any]]:
    if not isinstance(value, list) or len(value) != count:
        raise StaticProofError(f"{label} instruction count is not exact")
    previous_end = 0
    normalized: list[list[Any]] = []
    for index, item in enumerate(value):
        if not isinstance(item, list) or len(item) != 4:
            raise StaticProofError(f"{label} instruction {index} is malformed")
        delta = _uint(item[0], f"{label} instruction delta", maximum=window_size - 1)
        size = _uint(item[1], f"{label} instruction size", maximum=15)
        mnemonic, operands = item[2], item[3]
        if not isinstance(mnemonic, str) or mnemonic not in allowed:
            raise StaticProofError(f"{label} contains an unsupported instruction")
        if not isinstance(operands, str) or len(operands) > 128:
            raise StaticProofError(f"{label} instruction operands are malformed")
        if mnemonic == "decoder-continuation" and (
            label != "caller" or delta != 23 or size != 1 or operands != "continuation-of-previous-instruction"
        ):
            raise StaticProofError(f"{label} decoder continuation is not exact")
        if index == 0 and delta != 0:
            raise StaticProofError(f"{label} does not begin at its pinned RVA")
        if delta != previous_end or size == 0 or delta + size > window_size:
            raise StaticProofError(f"{label} instruction coverage is not contiguous")
        previous_end = delta + size
        normalized.append([delta, size, mnemonic, operands])
    if previous_end != window_size or normalized[-1][0] != terminal:
        raise StaticProofError(f"{label} does not terminate at the pinned boundary")
    if normalized[-1][2:] != ["ret", ""]:
        raise StaticProofError(f"{label} terminal instruction is not ret")
    if _canonical_signature(normalized, window_size, terminal) != semantic_sha256:
        raise StaticProofError(f"{label} semantic digest mismatch")
    return normalized


def _validate_range(value: Any, *, label: str, rva: int, end: int, size: int, digest: str) -> list[list[Any]]:
    if not isinstance(value, dict):
        raise StaticProofError(f"{label} is not an object")
    _require(value, {"rva", "end_rva", "window_size", "window_sha256", "instruction_count", "terminal_rva_delta", "semantic_sha256", "instructions"}, label)
    _reject_unknown(value, {"rva", "end_rva", "window_size", "window_sha256", "instruction_count", "terminal_rva_delta", "semantic_sha256", "instructions"}, label)
    if value["rva"] != rva or value["end_rva"] != end or value["window_size"] != size:
        raise StaticProofError(f"{label} range does not match the pinned image")
    if value["window_sha256"] != digest:
        raise StaticProofError(f"{label} byte identity does not match the pinned image")
    _uint(value["rva"], f"{label} RVA")
    _uint(value["end_rva"], f"{label} end RVA")
    _uint(value["window_size"], f"{label} size", maximum=MAX_SPEC_BYTES)
    _digest(value["window_sha256"], f"{label} window digest")
    _uint(value["instruction_count"], f"{label} instruction count", maximum=256)
    _uint(value["terminal_rva_delta"], f"{label} terminal delta", maximum=size - 1)
    semantic = _digest(value["semantic_sha256"], f"{label} semantic digest")
    allowed = ALLOWED_HELPER_MNEMONICS if label == "helper" else ALLOWED_CALLER_MNEMONICS
    return _validate_instructions(value["instructions"], label=label, window_size=size, count=value["instruction_count"], terminal=value["terminal_rva_delta"], allowed=allowed, semantic_sha256=semantic)


def validate_spec(spec: dict[str, Any], *, source_root: Path = ROOT) -> dict[str, Any]:
    _require(spec, {"schema", "event", "runtime", "evidence", "helper", "caller", "boundary", "constant_association", "data_flow", "proof"}, "spec")
    _reject_unknown(spec, {"schema", "event", "runtime", "evidence", "helper", "caller", "boundary", "constant_association", "data_flow", "proof"}, "spec")
    if spec["schema"] != SCHEMA or spec["event"] != EVENT or spec["runtime"] != "1.6.1170.0":
        raise StaticProofError("spec schema/event/runtime is unsupported")
    evidence = spec["evidence"]
    if not isinstance(evidence, dict):
        raise StaticProofError("evidence is not an object")
    _reject_unknown(evidence, set(EXPECTED_EVIDENCE), "evidence")
    _require(evidence, set(EXPECTED_EVIDENCE), "evidence")
    if evidence != EXPECTED_EVIDENCE:
        raise StaticProofError("evidence identity or decoder pin changed")
    source_attestations = _authenticate_referenced_sources(evidence, source_root=source_root)
    helper = _validate_range(spec["helper"], label="helper", rva=HELPER_RVA, end=HELPER_END_RVA, size=HELPER_SIZE, digest=HELPER_SHA256)
    caller = _validate_range(spec["caller"], label="caller", rva=CALLER_RVA, end=CALLER_END_RVA, size=CALLER_SIZE, digest=CALLER_SHA256)
    if spec["helper"]["instruction_count"] != HELPER_COUNT or spec["helper"]["terminal_rva_delta"] != HELPER_TERMINAL_DELTA or spec["helper"]["semantic_sha256"] != HELPER_SEMANTIC_SHA256:
        raise StaticProofError("helper structural pin changed")
    if spec["caller"]["instruction_count"] != CALLER_COUNT or spec["caller"]["terminal_rva_delta"] != CALLER_TERMINAL_DELTA or spec["caller"]["semantic_sha256"] != CALLER_SEMANTIC_SHA256:
        raise StaticProofError("caller structural pin changed")
    if [item[3] for item in helper if "constant-slot-" in item[3]] != ["constant-slot-0,%xmm2", "constant-slot-1,%xmm0", "constant-slot-2,%xmm7"]:
        raise StaticProofError("constant read order or destination changed")
    if [item[3] for item in caller if item[2] == "call"] != ["helper-rva-0xa89b70"]:
        raise StaticProofError("caller helper call is not exact")
    if helper[0][2:] != ["sub", "$0x28,%rsp"] or helper[-2][2:] != ["add", "$0x28,%rsp"]:
        raise StaticProofError("helper stack boundary is not exact")
    if [item[3] for item in helper if item[2] == "shufps"] != ["$0x41,%xmm7,%xmm0", "$0xfe,%xmm7,%xmm7", "$0xa5,%xmm1,%xmm6", "$0x1a,%xmm1,%xmm1", "$0xb1,%xmm7,%xmm7", "$0x8d,%xmm5,%xmm1"]:
        raise StaticProofError("helper shuffle sequence changed")
    if [item[3] for item in caller if item[2] == "shufps"] != ["$0x55,%xmm1,%xmm2", "$0x0,%xmm1,%xmm0", "$0xaa,%xmm1,%xmm1"]:
        raise StaticProofError("caller shuffle sequence changed")
    stores = [item[3] for item in helper if item[2] == "movaps" and "%rcx" in item[3]]
    if stores != ["%xmm1,(%rcx)", "%xmm7,0x10(%rcx)", "%xmm1,0x20(%rcx)"]:
        raise StaticProofError("helper result stores are incomplete")

    expected_data_flow = {
        "helper": {
            "source_pointer": "RDX",
            "destination_pointer": "RCX",
            "source_load_register": "XMM7",
            "preserved_registers": ["XMM6", "XMM7"],
            "constant_consumers": [
                ["constant-slot-0", "XMM2", "packed-intermediate", "unknown"],
                ["constant-slot-1", "XMM0", "packed-add-subtract-intermediate", "unknown"],
                ["constant-slot-2", "XMM7", "packed-sign-xor", "unknown"],
            ],
            "result_stores": [["XMM1", 0], ["XMM7", 16], ["XMM1", 32]],
            "source_shuffle_masks": [65, 254, 165, 26],
            "result_shuffle_masks": [177, 141],
        },
        "caller": {
            "original_object_pointer": "RCX",
            "original_object_alias": "RBX",
            "workspace_pointer": "R8",
            "helper_workspace_argument": "RCX=R8",
            "helper_source_argument": "RDX",
            "source_workspace_offsets": [96, 112],
            "post_call_result_offsets": [0, 16, 32],
            "post_call_shuffle_masks": [85, 0, 170],
            "post_call_store_offsets": [64, 80],
            "ownership_status": "path-local-only",
        },
    }
    if spec["data_flow"] != expected_data_flow:
        raise StaticProofError("normalized ownership or data-flow graph changed")

    boundary = spec["boundary"]
    _reject_unknown(boundary, {"direct_helper_call_rva", "post_call_rva"}, "boundary")
    _require(boundary, {"direct_helper_call_rva", "post_call_rva"}, "boundary")
    if boundary != {"direct_helper_call_rva": CALL_RVA, "post_call_rva": POST_CALL_RVA}:
        raise StaticProofError("call/post-call boundary changed")
    association = spec["constant_association"]
    _reject_unknown(association, {"operand_rvas", "authenticated_target_bytes", "tracked_target_words", "authentication_boundary", "semantic_association", "operation_roles"}, "constant association")
    _require(association, {"operand_rvas", "authenticated_target_bytes", "tracked_target_words", "authentication_boundary", "semantic_association", "operation_roles"}, "constant association")
    if (
        association["operand_rvas"] != list(CONSTANT_RVAS)
        or association["authenticated_target_bytes"] is not True
        or association["tracked_target_words"] is not False
        or association["authentication_boundary"] != "schema22-private-held-same-image"
        or association["semantic_association"] != "unknown"
        or association["operation_roles"] != "unknown"
    ):
        raise StaticProofError("constant association was promoted or its authentication boundary changed")
    proof = spec["proof"]
    expected_proof = {
        "control_flow": "complete-straight-line-helper-single-call-caller",
        "register_memory_ownership": "path-local-only",
        "all_three_result_stores": True,
        "unknown_instruction_or_side_effect": False,
        "mxcsr_preconditions": "unknown",
        "safe_domain": "unproven",
        "candidate_comparison": "not-admitted",
        "evaluator_admissible": False,
        "production_integration": False,
        "status": "structural-only-refused",
        "refusal_reason": "constant-semantic-association-and-mxcsr-domain-unproven",
    }
    if proof != expected_proof:
        raise StaticProofError("proof status is not the fail-closed structural boundary")
    return {
        "schema": SCHEMA,
        "event": "set-rotation-static-helper-proof",
        "status": proof["status"],
        "helper_rva": HELPER_RVA,
        "helper_end_rva": HELPER_END_RVA,
        "helper_instruction_count": len(helper),
        "helper_semantic_sha256": spec["helper"]["semantic_sha256"],
        "caller_rva": CALLER_RVA,
        "caller_end_rva": CALLER_END_RVA,
        "caller_instruction_count": len(caller),
        "caller_semantic_sha256": spec["caller"]["semantic_sha256"],
        "direct_helper_call_rva": CALL_RVA,
        "post_call_rva": POST_CALL_RVA,
        "constant_operand_rvas": list(CONSTANT_RVAS),
        "normalized_summary_sha256": evidence["normalized_summary_sha256"],
        "source_identity_sha256": evidence["source_identity_sha256"],
        "decoder_source_sha256": source_attestations["decoder"].digest,
        "corpus_validator_source_sha256": source_attestations["corpus_validator"].digest,
        "evaluator_admissible": False,
        "production_integration": False,
        "refusal_reason": proof["refusal_reason"],
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, default=DEFAULT_SPEC)
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        spec, payload = _read_spec(args.spec)
        result = validate_spec(spec)
        result["spec_sha256"] = hashlib.sha256(payload).hexdigest()
        encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        if len(encoded) > MAX_RESULT_BYTES:
            raise StaticProofError("proof result exceeds its bound")
    except (OSError, StaticProofError, ValueError) as error:
        print(f"static SetRotation proof refused: {error}", file=sys.stderr)
        return 2
    print(encoded.decode("ascii"), end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
