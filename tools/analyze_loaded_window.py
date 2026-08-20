#!/usr/bin/env python3
"""Bound and summarize a private x86-64 loaded-code observation window.

The input is private runner output. Only normalized instruction semantics and
digests are emitted; instruction bytes and input paths are never printed.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path


MAX_WINDOW_BYTES = 4096
MAX_DISASSEMBLY_BYTES = 1 * 1024 * 1024
NEAR_RETURNS = {"ret", "retq", "retn"}
FAR_RETURNS = {"retf", "lret", "lretq", "lretw", "lretf"}
CONDITIONAL_BRANCHES = {
    "ja",
    "jae",
    "jb",
    "jbe",
    "jc",
    "jcxz",
    "je",
    "jecxz",
    "jg",
    "jge",
    "jl",
    "jle",
    "jna",
    "jnae",
    "jnb",
    "jnbe",
    "jnc",
    "jne",
    "jng",
    "jnge",
    "jnl",
    "jnle",
    "jno",
    "jnp",
    "jns",
    "jnz",
    "jo",
    "jp",
    "jpe",
    "jpo",
    "js",
    "jrcxz",
    "jz",
    "loop",
    "loope",
    "loopne",
    "loopnz",
    "loopz",
}
SYSTEM_TRANSFERS = {
    "hlt",
    "into",
    "int",
    "iret",
    "iretd",
    "iretq",
    "syscall",
    "sysenter",
    "sysexit",
    "sysret",
    "sysretq",
    "vmcall",
    "vmlaunch",
    "vmresume",
    "vmexit",
    "monitor",
    "mwait",
    "xbegin",
}
FALLTHROUGH_EXACT = {
    "cbw",
    "cdq",
    "cdqe",
    "cqo",
    "cwd",
    "cwde",
    "endbr32",
    "endbr64",
    "leave",
    "nop",
    "nopl",
    "nopq",
    "nopw",
}
CONDITION_CODES = (
    "a", "ae", "b", "be", "c", "e", "g", "ge", "l", "le",
    "na", "nae", "nb", "nbe", "nc", "ne", "ng", "nge", "nl",
    "nle", "no", "np", "ns", "nz", "o", "p", "pe", "po", "s", "z",
)
FALLTHROUGH_MNEMONICS = set(FALLTHROUGH_EXACT)
# Keep this list explicit rather than accepting a mnemonic prefix.  The
# disassembler's text is untrusted input: a fabricated ``addbogus`` or
# ``movx`` must not become evidence of an ordinary fall-through instruction.
FALLTHROUGH_MNEMONICS.update(
    {
        "adc", "adcb", "adcw", "adcl", "adcq",
        "add", "addb", "addw", "addl", "addq",
        "and", "andb", "andw", "andl", "andq",
        "bsf", "bsfw", "bsfl", "bsfq", "bsr", "bsrw", "bsrl", "bsrq",
        "bt", "btw", "btl", "btq", "btc", "btcw", "btcl", "btcq",
        "btr", "btrw", "btrl", "btrq", "bts", "btsw", "btsl", "btsq",
        "cmp", "cmpb", "cmpw", "cmpl", "cmpq",
        "dec", "decb", "decw", "decl", "decq",
        "imul", "imulw", "imull", "imulq",
        "inc", "incb", "incw", "incl", "incq",
        "lea", "leaw", "leal", "leaq",
        "lzcntw", "lzcntl", "lzcntq",
        "neg", "negb", "negw", "negl", "negq",
        "not", "notb", "notw", "notl", "notq",
        "or", "orb", "orw", "orl", "orq",
        "rol", "rolb", "rolw", "roll", "rolq", "ror", "rorb", "rorw", "rorl", "rorq",
        "rcl", "rclb", "rclw", "rcll", "rclq", "rcr", "rcrb", "rcrw", "rcrl", "rcrq",
        "sal", "salb", "salw", "sall", "salq", "sar", "sarb", "sarw", "sarl", "sarq",
        "sbb", "sbbb", "sbbw", "sbbl", "sbbq",
        "shl", "shlb", "shlw", "shll", "shlq", "shr", "shrb", "shrw", "shrl", "shrq",
        "sub", "subb", "subw", "subl", "subq",
        "test", "testb", "testw", "testl", "testq",
        "tzcntw", "tzcntl", "tzcntq",
        "xor", "xorb", "xorw", "xorl", "xorq",
    }
)
# These are the concrete scalar/ordinary AT&T spellings accepted here.  SIMD,
# segment, control-register, and other system-adjacent forms are intentionally
# outside this proof boundary.
FALLTHROUGH_MNEMONICS.update(
    {
        "mov", "movabs", "movbe", "movb", "movw", "movl", "movq",
        "movd", "movsd", "movss", "movzbw", "movzbl", "movzwl",
        "movzbq", "movzwq", "movslq", "movsbl", "movswl", "movsbq",
        "movswq", "movsxd",
    }
)
FALLTHROUGH_MNEMONICS.update(
    "cmov" + condition + suffix
    for condition in CONDITION_CODES
    for suffix in ("", "w", "l", "q")
)
FALLTHROUGH_MNEMONICS.update("set" + condition for condition in CONDITION_CODES)
INSTRUCTION_LINE = re.compile(
    r"^\s*([0-9a-f]+):\s*((?:[0-9a-f]{2}\s+)+)"
    r"([^\s]+)(?:\s+(.*?))?\s*$"
)
SPECIAL_REGISTER_OPERAND = re.compile(
    r"(?<![A-Za-z0-9])%{0,2}(?:(?:cr|dr|tr|xcr)[0-9]+|(?:cs|ss|ds|es|fs|gs))(?![A-Za-z0-9])",
    re.IGNORECASE,
)
PRIVILEGED_FALLTHROUGH_MNEMONICS = {"setss", "setssbsy"}


class DecodeError(ValueError):
    """The private window cannot support a complete leaf-boundary claim."""


def _is_conditional_branch(mnemonic: str) -> bool:
    return mnemonic in CONDITIONAL_BRANCHES


def _fallthrough_allowed(mnemonic: str, operands: str) -> bool:
    if mnemonic in PRIVILEGED_FALLTHROUGH_MNEMONICS:
        return False
    if SPECIAL_REGISTER_OPERAND.search(operands):
        return False
    return mnemonic in FALLTHROUGH_MNEMONICS


def _control_kind(mnemonic: str, operands: str = "") -> str:
    """Classify control flow; unknown instructions fail closed."""
    if mnemonic in NEAR_RETURNS:
        return "near-return"
    if mnemonic in FAR_RETURNS or mnemonic in SYSTEM_TRANSFERS:
        return "reject"
    if mnemonic == "int3" or mnemonic.startswith("int"):
        return "reject"
    if mnemonic.startswith("iret") or mnemonic.startswith("sys"):
        return "reject"
    if mnemonic.startswith("ud") or mnemonic in {"icebp", "bound"}:
        return "reject"
    if mnemonic in {"call", "callq", "lcall", "ljmp", "farcall", "farjmp"}:
        return "reject"
    if mnemonic in {"jmp", "jmpq"}:
        return "unconditional-branch"
    if _is_conditional_branch(mnemonic):
        return "conditional-branch"
    if _fallthrough_allowed(mnemonic, operands):
        return "fallthrough"
    return "reject"


def _branch_target(operands: str, target_rva: int) -> int:
    if not operands or operands.lstrip().startswith("*"):
        raise DecodeError("indirect branch is not admissible")
    token = operands.strip().split()[0].rstrip(",")
    try:
        if token.lower().startswith("0x"):
            return int(token, 16)
        if re.fullmatch(r"[0-9a-fA-F]+", token):
            return int(token, 16)
    except ValueError as error:
        raise DecodeError("direct branch target is malformed") from error
    raise DecodeError("direct branch target is malformed")


def parse_objdump_listing(
    listing: str, target_rva: int, window_size: int
) -> list[dict[str, object]]:
    if not isinstance(listing, str) or len(listing) > MAX_DISASSEMBLY_BYTES:
        raise DecodeError("decoder output exceeds the bounded cap")
    if target_rva <= 0 or window_size <= 0 or window_size > MAX_WINDOW_BYTES:
        raise DecodeError("window bounds are invalid")
    instructions: list[dict[str, object]] = []
    seen: set[int] = set()
    window_end = target_rva + window_size
    for line in listing.splitlines():
        match = INSTRUCTION_LINE.match(line)
        if match is None:
            continue
        rva = int(match.group(1), 16)
        byte_text = match.group(2).split()
        mnemonic = match.group(3).lower()
        operands = (match.group(4) or "").strip()
        size = len(byte_text)
        if size == 0 or rva in seen:
            raise DecodeError("instruction listing overlaps or repeats")
        if rva < target_rva or rva >= window_end or rva + size > window_end:
            continue
        if mnemonic in {".byte", "(bad)"}:
            raise DecodeError("decoder reported an undecodable instruction")
        if len(instructions) >= window_size:
            raise DecodeError("instruction count exceeds the window bound")
        for previous in instructions:
            previous_rva = int(previous["rva"])
            previous_end = previous_rva + int(previous["size"])
            if rva < previous_end and previous_rva < rva + size:
                raise DecodeError("instruction listing overlaps")
        seen.add(rva)
        instructions.append(
            {"rva": rva, "size": size, "mnemonic": mnemonic, "operands": operands}
        )
    instructions.sort(key=lambda item: int(item["rva"]))
    if not instructions or int(instructions[0]["rva"]) != target_rva:
        raise DecodeError("decoder did not produce the exact target instruction")
    return instructions


def _normalized_operands(
    mnemonic: str, operands: str, target_rva: int, window_size: int
) -> str:
    if _control_kind(mnemonic, operands) in {"unconditional-branch", "conditional-branch"}:
        destination = _branch_target(operands, target_rva)
        if target_rva <= destination < target_rva + window_size:
            return f"target+0x{destination - target_rva:x}"
        return "target-outside-window"

    def normalize(match: re.Match[str]) -> str:
        value = int(match.group(1), 16)
        if target_rva <= value < target_rva + window_size:
            return f"target+0x{value - target_rva:x}"
        return match.group(0)

    return re.sub(r"0x([0-9a-f]+)", normalize, operands)


def analyze_instructions(
    instructions: list[dict[str, object]], target_rva: int, window_size: int
) -> dict[str, object]:
    if not instructions:
        raise DecodeError("instruction list is empty")
    by_rva = {int(item["rva"]): item for item in instructions}
    if len(by_rva) != len(instructions):
        raise DecodeError("instruction addresses are ambiguous")
    window_end = target_rva + window_size
    worklist = [target_rva]
    reachable: set[int] = set()
    order: list[dict[str, object]] = []
    terminal_rvas: set[int] = set()
    while worklist:
        rva = worklist.pop()
        if rva in reachable:
            continue
        item = by_rva.get(rva)
        if item is None:
            raise DecodeError("reachable branch target is not an instruction")
        reachable.add(rva)
        mnemonic = str(item["mnemonic"])
        operands = str(item["operands"])
        size = int(item["size"])
        next_rva = rva + size
        order.append(item)
        control_kind = _control_kind(mnemonic, operands)
        if control_kind == "near-return":
            terminal_rvas.add(rva)
            continue
        if control_kind == "reject":
            raise DecodeError("non-leaf or indirect control flow is unsupported")
        if control_kind in {"unconditional-branch", "conditional-branch"}:
            destination = _branch_target(operands, target_rva)
            if destination < target_rva or destination >= window_end:
                raise DecodeError("reachable direct branch leaves the window")
            worklist.append(destination)
            if control_kind == "conditional-branch":
                if next_rva >= window_end:
                    raise DecodeError("conditional fallthrough leaves the window")
                worklist.append(next_rva)
            continue
        if next_rva >= window_end or next_rva not in by_rva:
            raise DecodeError("reachable fallthrough is truncated")
        worklist.append(next_rva)
    if not terminal_rvas:
        raise DecodeError("no reachable return was decoded")
    order.sort(key=lambda item: int(item["rva"]))
    normalized = [
        {
            "rva_delta": int(item["rva"]) - target_rva,
            "size": int(item["size"]),
            "mnemonic": str(item["mnemonic"]),
            "operands": _normalized_operands(
                str(item["mnemonic"]),
                str(item["operands"]),
                target_rva,
                window_size,
            ),
        }
        for item in order
    ]
    semantic = {
        "complete": True,
        "terminal_rva_deltas": sorted(
            terminal - target_rva for terminal in terminal_rvas
        ),
        "instruction_count": len(normalized),
        "instructions": normalized,
    }
    if len(terminal_rvas) == 1:
        semantic["terminal_rva_delta"] = next(iter(terminal_rvas)) - target_rva
    semantic_digest = hashlib.sha256(
        json.dumps(semantic, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()
    semantic["semantic_sha256"] = semantic_digest
    return semantic


def analyze_window(path: Path, target_rva: int, window_size: int) -> dict[str, object]:
    if window_size <= 0 or window_size > MAX_WINDOW_BYTES:
        raise DecodeError("window size exceeds the fixed cap")
    try:
        with path.open("rb") as stream:
            window = stream.read(MAX_WINDOW_BYTES + 1)
    except OSError as error:
        raise DecodeError("private window cannot be read") from error
    if len(window) != window_size:
        raise DecodeError("private window size does not match the expected bound")
    listing = subprocess.run(
        [
            "objdump",
            "-D",
            "-b",
            "binary",
            "-m",
            "i386:x86-64",
            f"--adjust-vma={target_rva:#x}",
            str(path),
        ],
        check=False,
        capture_output=True,
        text=True,
        timeout=10,
    )
    if listing.returncode != 0 or len(listing.stdout) > MAX_DISASSEMBLY_BYTES:
        raise DecodeError("bounded decoder failed")
    parsed = parse_objdump_listing(listing.stdout, target_rva, window_size)
    result = analyze_instructions(parsed, target_rva, window_size)
    result["target_rva"] = target_rva
    result["window_size"] = window_size
    result["window_sha256"] = hashlib.sha256(window).hexdigest()
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("window", type=Path)
    parser.add_argument("--target-rva", type=lambda value: int(value, 0), required=True)
    parser.add_argument("--window-size", type=int, required=True)
    args = parser.parse_args(argv)
    try:
        result = analyze_window(args.window, args.target_rva, args.window_size)
    except (OSError, DecodeError, ValueError, subprocess.SubprocessError) as error:
        print(f"loaded-window analysis failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
