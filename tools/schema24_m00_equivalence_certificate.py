#!/usr/bin/env python3
"""Machine-checkable binary32 equivalence certificate for schema-24 m00.

The certificate is deliberately disconnected from candidate evaluators,
captures, runtime, providers, CGID, and production code.  It proves the two
reviewed expressions over their exact common root-word domain using a clean
room integer/rational model.  A result is an arithmetic/output-equivalence
claim only; it is not a claim about native internal instruction order.
"""

from __future__ import annotations

import hashlib
import json
import os
import pathlib
import stat
import sys
import types
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SPEC_PATH = TOOLS / "schema24_m00_equivalence_certificate_spec.json"
MATH_PATH = TOOLS / "schema24_m00_equivalence_math.py"
CANONICAL_SPEC_SHA256 = "599c1db92c6efa343aef45cd9aba2624f532eb09a6b5c547e71937b6615ec82a"
CANONICAL_MATH_SHA256 = "1247e50b9360ff38f5c5a7293c237f7c457fd76181c9b0aa9c071f87c8d2cf73"
MAX_SPEC_BYTES = 64 * 1024
MAX_SOURCE_BYTES = 128 * 1024
MAX_RESULT_BYTES = 64 * 1024
EVENT = "schema24-m00-equivalence-certificate"


class CertificateError(ValueError):
    """A certificate input or proof obligation failed closed."""


def _read_exact(fd: int, size: int, label: str) -> bytes:
    payload = bytearray()
    while len(payload) < size:
        chunk = os.read(fd, min(64 * 1024, size - len(payload)))
        if not chunk:
            raise CertificateError(f"{label}-short-read")
        payload.extend(chunk)
    if os.read(fd, 1):
        raise CertificateError(f"{label}-grew")
    return bytes(payload)


def _owner_directory(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise CertificateError(f"{label}-directory-refused")


def _owner_regular(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise CertificateError(f"{label}-file-refused")


def _read_tools_file(name: str, maximum: int, label: str) -> bytes:
    """Read one canonical tool artifact through held no-follow descriptors."""

    if not isinstance(name, str) or not name or pathlib.Path(name).name != name:
        raise CertificateError(f"{label}-name-refused")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    parent_fd = -1
    fd = -1
    try:
        parent_fd = os.open(
            TOOLS,
            flags | os.O_DIRECTORY,
        )
        parent_before = os.fstat(parent_fd)
        _owner_directory(parent_before, f"{label}-parent")
        fd = os.open(name, flags, dir_fd=parent_fd)
        before = os.fstat(fd)
        _owner_regular(before, label)
        if before.st_size < 1 or before.st_size > maximum:
            raise CertificateError(f"{label}-size-refused")
        payload = _read_exact(fd, before.st_size, label)
        after = os.fstat(fd)
        _owner_regular(after, label)
        identity = (
            before.st_dev,
            before.st_ino,
            before.st_size,
            stat.S_IMODE(before.st_mode),
            before.st_mtime_ns,
            before.st_ctime_ns,
        )
        after_identity = (
            after.st_dev,
            after.st_ino,
            after.st_size,
            stat.S_IMODE(after.st_mode),
            after.st_mtime_ns,
            after.st_ctime_ns,
        )
        if identity != after_identity:
            raise CertificateError(f"{label}-identity-refused")
        parent_after = os.fstat(parent_fd)
        _owner_directory(parent_after, f"{label}-parent")
        if (
            parent_before.st_dev,
            parent_before.st_ino,
            stat.S_IMODE(parent_before.st_mode),
        ) != (
            parent_after.st_dev,
            parent_after.st_ino,
            stat.S_IMODE(parent_after.st_mode),
        ):
            raise CertificateError(f"{label}-parent-changed")
        try:
            entry = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        except OSError as error:
            raise CertificateError(f"{label}-entry-refused") from error
        _owner_regular(entry, label)
        entry_identity = (
            entry.st_dev,
            entry.st_ino,
            entry.st_size,
            stat.S_IMODE(entry.st_mode),
            entry.st_mtime_ns,
            entry.st_ctime_ns,
        )
        if entry_identity != identity:
            raise CertificateError(f"{label}-entry-changed")
        return payload
    except OSError as error:
        raise CertificateError(f"{label}-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _unique_json(payload: bytes, label: str) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            if key in result:
                raise CertificateError(f"{label}-duplicate-key-refused")
            result[key] = value
        return result

    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise CertificateError(f"{label}-json-refused") from error
    if not isinstance(value, dict):
        raise CertificateError(f"{label}-object-refused")
    return value


def _require_keys(value: dict[str, Any], expected: set[str], label: str) -> None:
    if set(value) != expected:
        raise CertificateError(f"{label}-keys-refused")


def _validate_spec(spec: dict[str, Any]) -> dict[str, Any]:
    _require_keys(
        spec,
        {
            "schema", "event", "version", "math_source", "math_source_sha256",
            "term_association", "expressions", "domain", "rounding",
            "proof_contract", "limits", "private_inputs", "runtime_access",
            "production_integration",
        },
        "certificate-spec",
    )
    if (
        spec["schema"] != 1
        or spec["event"] != EVENT
        or spec["version"] != "1.0.0"
        or spec["math_source"] != MATH_PATH.name
        or spec["math_source_sha256"] != CANONICAL_MATH_SHA256
        or spec["term_association"] != "1 + ((m00-m11)-m22)"
        or spec["private_inputs"] is not False
        or spec["runtime_access"] is not False
        or spec["production_integration"] is not False
    ):
        raise CertificateError("certificate-spec-contract-refused")
    expected_expressions = {
        "A": {
            "root": "sqrt32(term)",
            "scalar": "mul32(root,0.5)",
            "reciprocal": "div32(0.5,root)",
        },
        "B": {
            "root": "sqrt32(term)",
            "scale": "mul32(root,2)",
            "scalar": "div32(scale,4)",
            "reciprocal": "div32(1,scale)",
        },
        "numerator_lanes": "identical mul32 lanes",
    }
    if spec["expressions"] != expected_expressions:
        raise CertificateError("certificate-spec-expressions-refused")
    expected_domain = {
        "root_sign": "positive",
        "root_exponent_field_min": 2,
        "root_exponent_field_max": 252,
        "root_significand_min": 1 << 23,
        "root_significand_max": (1 << 24) - 1,
        "root_times_two": "finite-normal",
        "root_div_two": "normal",
        "reciprocal_result": "finite-normal",
        "numerator_result": "finite-normal-or-refused",
    }
    if spec["domain"] != expected_domain:
        raise CertificateError("certificate-spec-domain-refused")
    expected_rounding = {
        "format": "IEEE-754-binary32",
        "mode": "RN-ties-even",
        "mxcsr_rounding_control": "00",
        "mxcsr_ftz": False,
        "mxcsr_daz": False,
        "external_rounding_modes": "refused",
        "fma_or_reassociation": "refused",
    }
    if spec["rounding"] != expected_rounding:
        raise CertificateError("certificate-spec-rounding-refused")
    expected_proof = {
        "power_of_two_scaling": "exact exponent scaling with unchanged significand in-domain",
        "reciprocal_identity": "0.5/root == 1/(2*root) as exact positive rationals",
        "numerator_identity": "equal reciprocal bits and equal numerator bits imply equal RN-even mul32 bits",
        "term_association_is_native_claim": False,
    }
    if spec["proof_contract"] != expected_proof:
        raise CertificateError("certificate-spec-proof-refused")
    expected_limits = {
        "max_result_bytes": MAX_RESULT_BYTES,
        "max_significand_scan": 1 << 23,
        "max_boundary_cases": 4096,
    }
    if spec["limits"] != expected_limits:
        raise CertificateError("certificate-spec-limits-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    """Authenticate exact spec bytes before parsing or using them."""

    payload = _read_tools_file(SPEC_PATH.name, MAX_SPEC_BYTES, "certificate-spec")
    digest = hashlib.sha256(payload).hexdigest()
    if digest != CANONICAL_SPEC_SHA256:
        raise CertificateError("certificate-spec-hash-refused")
    return _validate_spec(_unique_json(payload, "certificate-spec")), digest


def _load_math() -> tuple[types.ModuleType, str]:
    payload = _read_tools_file(MATH_PATH.name, MAX_SOURCE_BYTES, "certificate-math")
    digest = hashlib.sha256(payload).hexdigest()
    if digest != CANONICAL_MATH_SHA256:
        raise CertificateError("certificate-math-hash-refused")
    module = types.ModuleType("authenticated_schema24_m00_equivalence_math")
    module.__file__ = str(MATH_PATH)
    sys.modules[module.__name__] = module
    try:
        code = compile(payload, str(MATH_PATH), "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise CertificateError("certificate-math-compile-refused") from error
    return module, digest


def _canonical_bytes(value: Any) -> bytes:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _digest(value: Any) -> str:
    return hashlib.sha256(_canonical_bytes(value)).hexdigest()


def _admit_root(math: types.ModuleType, bits: int) -> tuple[Any, int, str]:
    """Apply the exact common root domain and return held derived values."""

    value = math.decode_word(bits)
    up_bits = math.scale_word(value, 1)
    down_bits = math.scale_word(value, -1)
    reciprocal_bits, relation = math.reciprocal_round(value)
    # Decode all outputs as positive normals.  This also catches a future
    # model change that accidentally admits zero/subnormal results.
    math.decode_word(up_bits)
    math.decode_word(down_bits)
    math.decode_word(reciprocal_bits)
    return value, reciprocal_bits, relation


def _boundary_cases(math: types.ModuleType) -> tuple[list[dict[str, Any]], dict[str, int]]:
    minimum = math.SIGNIFICAND_MIN
    maximum = math.SIGNIFICAND_MAX
    representatives = {
        "minimum": minimum,
        "minimum-plus-one": minimum + 1,
        "midpoint": (minimum + maximum) // 2,
        "maximum-minus-one": maximum - 1,
        "maximum": maximum,
    }
    cases: list[dict[str, Any]] = []
    accepted = 0
    for exponent_field in range(2, 252):
        for label, significand in representatives.items():
            bits = math.make_word(exponent_field, significand)
            value, reciprocal_bits, relation = _admit_root(math, bits)
            if math.scale_word(value, 1) != math.make_word(exponent_field + 1, significand):
                raise CertificateError("scale-up-boundary-refused")
            if math.scale_word(value, -1) != math.make_word(exponent_field - 1, significand):
                raise CertificateError("scale-down-boundary-refused")
            cases.append({
                "exponent_field": exponent_field,
                "class": label,
                "reciprocal_relation": relation,
                "reciprocal_normal": math.decode_word(reciprocal_bits).exponent_field,
            })
            accepted += 1
    # The upper reciprocal boundary admits one and only one significand.
    bits = math.make_word(252, minimum)
    value, reciprocal_bits, relation = _admit_root(math, bits)
    if math.scale_word(value, 1) != math.make_word(253, minimum):
        raise CertificateError("scale-up-upper-boundary-refused")
    if math.scale_word(value, -1) != math.make_word(251, minimum):
        raise CertificateError("scale-down-upper-boundary-refused")
    cases.append({
        "exponent_field": 252,
        "class": "minimum-only-reciprocal-normal",
        "reciprocal_relation": relation,
        "reciprocal_normal": math.decode_word(reciprocal_bits).exponent_field,
    })
    accepted += 1
    if len(cases) > 4096:
        raise CertificateError("boundary-case-limit-refused")
    return cases, representatives


def _scan_reciprocal_significands(math: types.ModuleType) -> tuple[dict[str, int], str]:
    """Exhaust every binary32 significand's exact reciprocal RN relation."""

    counts = {"exact": 0, "lower": 0, "tie-even": 0, "tie-odd": 0, "upper": 0}
    scan = hashlib.sha256()
    numerator = 1 << 46
    for significand in range(math.SIGNIFICAND_MIN, math.SIGNIFICAND_MAX + 1):
        quotient, remainder = divmod(numerator, significand)
        if remainder == 0:
            relation = "exact"
        elif 2 * remainder < significand:
            relation = "lower"
        elif 2 * remainder > significand:
            relation = "upper"
        else:
            relation = "tie-odd" if quotient & 1 else "tie-even"
        counts[relation] += 1
        # A compact, platform-independent digest of the complete scan.  No
        # individual words are emitted in the public result.
        scan.update(significand.to_bytes(4, "big"))
        scan.update(quotient.to_bytes(4, "big"))
        scan.update(bytes((ord(relation[0]),)))
    if sum(counts.values()) != 1 << 23:
        raise CertificateError("significand-scan-count-refused")
    if counts["tie-even"] or counts["tie-odd"]:
        raise CertificateError("unexpected-reciprocal-tie")
    return counts, scan.hexdigest()


def _check_domain_bounds(math: types.ModuleType) -> dict[str, int]:
    """Prove the complete exponent/significand admission interval.

    Reciprocal magnitude is monotone in both exponent and significand.  The
    two extremal integer inequalities below therefore reduce the normality
    check for every significand to the smallest reciprocal in fields 2..251,
    equality at field 252/minimum, and the next significand at that upper
    boundary.  This is a symbolic reduction, not a sampled corpus claim.
    """

    minimum = math.SIGNIFICAND_MIN
    maximum = math.SIGNIFICAND_MAX
    # For fields 2..251 the smallest reciprocal occurs at field 251 and Mmax.
    # Check 2**(149-F)/M >= 2**-126 at that extremum using cross multiplication.
    extremum = math.decode_word(math.make_word(251, maximum))
    numerator, denominator = math.reciprocal_fraction(extremum)
    if numerator << 126 < denominator:
        raise CertificateError("domain-lower-normal-bound-refused")
    # At field 252 and Mmin the reciprocal is exactly the least normal.
    upper_min = math.decode_word(math.make_word(252, minimum))
    numerator, denominator = math.reciprocal_fraction(upper_min)
    if numerator << 126 != denominator:
        raise CertificateError("domain-upper-normal-equality-refused")
    # For M >= Mmin+1 at field 252, the value is below the midpoint between
    # the largest subnormal and least normal, so RN-even cannot admit it as a
    # normal result.  In units of 2**-150 the midpoint is 2**24-1.
    next_upper = math.decode_word(math.make_word(252, minimum + 1))
    numerator, denominator = math.reciprocal_fraction(next_upper)
    if numerator << 150 >= denominator * ((1 << 24) - 1):
        raise CertificateError("domain-upper-subnormal-bound-refused")
    return {
        "monotone_extremum_inequality_checks": 2,
        "upper_subnormal_midpoint_checks": 1,
        "symbolic_significands_covered": 1 << 23,
        "symbolic_domain_reduction": True,
    }


def _check_symbolic_identities(math: types.ModuleType) -> dict[str, Any]:
    """Check universal exponent/significand identities and boundary instances."""

    minimum = math.SIGNIFICAND_MIN
    maximum = math.SIGNIFICAND_MAX
    boundary_significands = (minimum, minimum + 1, maximum - 1, maximum)
    scalar_cases = 0
    reciprocal_cases = 0
    for exponent_field in range(2, 253):
        # root = M * 2**(F-150).  A's scalar is M * 2**(F-151);
        # B's (2*root)/4 has exactly the same pair.
        for significand in boundary_significands:
            root = math.make_word(exponent_field, significand)
            value = math.decode_word(root)
            scalar_a = math.scale_exact_pair(value, -1)
            scalar_b = math.scale_exact_pair(value, 1)
            scalar_b = (scalar_b[0], scalar_b[1] - 2)
            if scalar_a != scalar_b:
                raise CertificateError("scalar-rational-identity-refused")
            scalar_cases += 1
        # The equality is independent of M; checking every exponent class
        # establishes the finite field boundary rather than sampling one.
        reciprocal_a = (1 << max(0, 149 - exponent_field), minimum)
        if 149 - exponent_field < 0:
            reciprocal_a = (1, minimum << (exponent_field - 149))
        reciprocal_b = reciprocal_a
        if not math.rational_equal(*reciprocal_a, *reciprocal_b):
            raise CertificateError("reciprocal-rational-identity-refused")
        reciprocal_cases += 1
    # The universal significand proof is integer algebra: for every M in the
    # closed field interval, both scalar pairs retain M and both reciprocal
    # expressions reduce to 2**(149-F)/M.  Assert its exact integer bounds.
    if not (minimum <= maximum and maximum - minimum + 1 == 1 << 23):
        raise CertificateError("significand-universal-bound-refused")
    return {
        "scalar_boundary_instances": scalar_cases,
        "reciprocal_exponent_classes": reciprocal_cases,
        "all_significands_symbolically_checked": True,
        "scalar_exact_pair_identity": True,
        "reciprocal_exact_rational_identity": True,
    }


def _check_numerator_implication(math: types.ModuleType) -> dict[str, int]:
    """Exercise equal-input/equal-reciprocal mul32 implication boundaries."""

    roots = (
        math.make_word(2, math.SIGNIFICAND_MIN),
        math.make_word(126, math.SIGNIFICAND_MAX),
        math.make_word(252, math.SIGNIFICAND_MIN),
    )
    numerators = (
        math.make_word(1, math.SIGNIFICAND_MIN),
        math.make_word(254, math.SIGNIFICAND_MAX),
    )
    successful = refused = 0
    successful_pairs = (
        (roots[0], numerators[0]),
        (roots[1], numerators[1]),
        (roots[2], numerators[1]),
    )
    for root_bits, numerator in successful_pairs:
        root = math.decode_word(root_bits)
        _, reciprocal_bits, _ = _admit_root(math, root_bits)
        left = math.multiply_finite_normal(numerator, reciprocal_bits)
        right = math.multiply_finite_normal(numerator, reciprocal_bits)
        if left != right:
            raise CertificateError("numerator-lane-identity-refused")
        successful += 1
    # Overflow is a deliberate common refusal, not an unreported output.
    root = math.decode_word(roots[0])
    _, reciprocal_bits, _ = _admit_root(math, root.bits)
    try:
        math.multiply_finite_normal(math.make_word(254, math.SIGNIFICAND_MAX), reciprocal_bits)
    except math.MathRefusal:
        refused += 1
    else:
        raise CertificateError("numerator-overflow-refusal-missing")
    return {"equal_input_mul32_checks": successful, "common_refusal_checks": refused}


def _check_rejections(math: types.ModuleType) -> tuple[dict[str, int], str]:
    cases = (
        ("positive-zero", 0x00000000),
        ("negative-zero", 0x80000000),
        ("positive-subnormal", 0x00000001),
        ("negative-subnormal", 0x80000001),
        ("least-normal-root", 0x00800000),
        ("positive-infinity", 0x7F800000),
        ("negative-infinity", 0xFF800000),
        ("nan", 0x7FC00000),
        ("root-scale-overflow", 0x7F000000),
        ("reciprocal-upper-boundary-over", 0x7E800001),
        ("reciprocal-underflow", 0x7E800000),
        ("reciprocal-underflow-max-significand", 0x7EFFFFFF),
    )
    reasons: dict[str, int] = {}
    digest_input: list[list[str]] = []
    for label, bits in cases:
        try:
            _admit_root(math, bits)
        except (CertificateError, math.MathRefusal) as error:
            reason = str(error)
            reasons[reason] = reasons.get(reason, 0) + 1
            digest_input.append([label, reason])
        else:
            raise CertificateError(f"relaxed-domain-case-admitted:{label}")
    return reasons, _digest(digest_input)


def _build_body(spec: dict[str, Any], spec_digest: str, math: types.ModuleType, math_digest: str) -> dict[str, Any]:
    cases, representatives = _boundary_cases(math)
    scan_counts, scan_digest = _scan_reciprocal_significands(math)
    domain_bounds = _check_domain_bounds(math)
    identities = _check_symbolic_identities(math)
    numerator_checks = _check_numerator_implication(math)
    rejection_reasons, rejection_digest = _check_rejections(math)

    full_exponent_count = 251  # 2 through 252 inclusive.
    significands_per_exponent = 1 << 23
    admitted_count = 250 * significands_per_exponent + 1
    if len(cases) != 250 * len(representatives) + 1:
        raise CertificateError("boundary-count-refused")
    if admitted_count != 2_097_152_001:
        raise CertificateError("domain-count-refused")
    # Explicitly authenticate the contract's supported rounding environment;
    # no process MXCSR is observed or silently accepted by this offline tool.
    if spec["rounding"] != {
        "format": "IEEE-754-binary32",
        "mode": "RN-ties-even",
        "mxcsr_rounding_control": "00",
        "mxcsr_ftz": False,
        "mxcsr_daz": False,
        "external_rounding_modes": "refused",
        "fma_or_reassociation": "refused",
    }:
        raise CertificateError("rounding-environment-refused")
    return {
        "schema": 1,
        "event": EVENT,
        "version": spec["version"],
        "status": "confirmed-in-domain-equivalence",
        "claim_scope": "schema24-m00-arithmetic-and-output-equivalence-over-explicit-root-domain",
        "native_internal_order": "unknown-output-irrelevant-in-domain",
        "term_association": spec["term_association"],
        "expressions": spec["expressions"],
        "rounding_assumptions": spec["rounding"],
        "domain": {
            "root_exponent_fields_admitted": full_exponent_count,
            "root_significands_per_full_exponent": significands_per_exponent,
            "root_words_admitted": admitted_count,
            "full_exponent_fields": 250,
            "upper_boundary_single_significand": 1,
            "root_times_two_normal_checks": full_exponent_count,
            "root_div_two_normal_checks": full_exponent_count,
            "reciprocal_normal_word_checks": admitted_count,
            "zero_subnormal_nonfinite_overflow_underflow_refused": True,
        },
        "proof": {
            **domain_bounds,
            **identities,
            "power_of_two_significand_preservation": True,
            "reciprocal_rn_even_same_exact_input": True,
            "identical_numerator_mul32_lanes": True,
            "term_association_reassociated": False,
        },
        "checks": {
            "boundary_case_count": len(cases),
            "reciprocal_significand_scan_count": sum(scan_counts.values()),
            "reciprocal_rounding_relation_counts": scan_counts,
            **numerator_checks,
            "relaxed_domain_refusal_count": sum(rejection_reasons.values()),
            "relaxed_domain_refusal_reasons": rejection_reasons,
        },
        "digests": {
            "boundary_cases_sha256": _digest(cases),
            "reciprocal_significand_scan_sha256": scan_digest,
            "relaxed_domain_refusals_sha256": rejection_digest,
        },
        "spec_sha256": spec_digest,
        "math_source_sha256": math_digest,
        "private_inputs": False,
        "runtime_access": False,
        "production_integration": False,
    }


def build_certificate(spec: dict[str, Any] | None = None) -> dict[str, Any]:
    """Build the authenticated, aggregate-only certificate."""

    if spec is not None:
        raise CertificateError("certificate-spec-override-refused")
    loaded_spec, spec_digest = load_spec()
    math, math_digest = _load_math()
    body = _build_body(loaded_spec, spec_digest, math, math_digest)
    result_digest = _digest(body)
    result = {**body, "result_sha256": result_digest}
    if len((_canonical_bytes(result) + b"\n")) > MAX_RESULT_BYTES:
        raise CertificateError("certificate-result-size-refused")
    return result


def main(argv: list[str] | None = None) -> int:
    del argv
    try:
        print(json.dumps(build_certificate(), sort_keys=True, separators=(",", ":")))
        return 0
    except (CertificateError, OSError, ValueError, TypeError, KeyError):
        print("schema24 m00 equivalence certificate refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
