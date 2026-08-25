#!/usr/bin/env python3
"""Bounded Linux identity census for the large-reference root rendezvous.

This module intentionally proves only ownership of a published virtual
address.  It never opens process memory and never interprets Skyrim objects.
All production inputs are descriptor-attested and all proc/cgroup reads are
bounded, no-follow, and re-attested around observations.  The functions are
kept injectable so synthetic proc/cgroup fixtures can exercise the refusal
boundary without a live game.
"""

from __future__ import annotations

import argparse
import errno
import hashlib
import json
import math
import os
import re
import stat
import sys
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Iterable


SCHEMA = 3
EVENT = "large-ref-root-rendezvous"
ACK_EVENT = "large-ref-root-release-ack"
CMDLINE_SHAPE_SCHEMA = 1
CMDLINE_SHAPE_EVENT = "large-ref-root-cmdline-shape-refusal"
CMDLINE_SHAPE_STATUS = "refused-empty-argument"
CMDLINE_SHAPE_FILENAME = "RootCmdlineShapeRefusal.json"
ROOT_TRIGGER_SCHEMA = 3
ROOT_CENSUS_SCHEMA = 3
ROOT_TRIGGER_EVENT = "large-ref-root-trigger-identity"
ROOT_TRIGGER_STATUS = "refused-empty-argument"
ROOT_TRIGGER_FILENAME = "RootTriggerIdentity.json"
STATUS = "held"
RUNTIME = "1.6.1170.0"
PHASE = "kDataLoaded-read-only-before-cell-attachment"
NONCE_RE = re.compile(r"^[0-9a-f]{64}$")
HASH_RE = re.compile(r"^[0-9a-f]{64}$")
CASE_RE = {"fixture-order-a", "fixture-order-b"}
ADDRESS_RE = re.compile(r"^0x[0-9A-F]{16}$")
MAP_RE = re.compile(
    r"^([0-9A-Fa-f]+)-([0-9A-Fa-f]+) ([r-][w-][x-][ps]) "
    r"([0-9A-Fa-f]+) ([0-9A-Fa-f]{2,8}):([0-9A-Fa-f]{2,8}) "
    r"([0-9]+)(?: +(.*))?$"
)
PID_RE = re.compile(r"^[1-9][0-9]{0,9}$")
START_RE = re.compile(r"^[0-9]+$")
MAX_EVENT_BYTES = 16 * 1024
MAX_MAP_BYTES = 16 * 1024 * 1024
MAX_MAP_LINES = 65_536
MAX_CGROUP_BYTES = 64 * 1024
MAX_CGROUP_PIDS = 4096
MAX_PROC_READ = 4096
MAX_CMDLINE_BYTES = 64 * 1024
MAX_ENV_BYTES = 64 * 1024
MAX_MEMBERS = 4096
MAX_PATH = 4096
READ_CHUNK = 64 * 1024
MAX_CMDLINE_ARGUMENTS = MAX_CMDLINE_BYTES + 1
MAX_CMDLINE_EMPTY_INDICES = MAX_CMDLINE_ARGUMENTS
MAX_ATTESTED_MODULE_SIZE = 512 * 1024 * 1024
NATIVE_MODULE_RELATION = "main-module-selected-proton-mapped-image-attested"
SELECTED_PROTON_PROFILE_ID = "ogc.selected-proton-10.0-5-input-v1"
SELECTED_PROTON_PROFILE_SHA256 = "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
NATIVE_MAPPED_IMAGE_STATUS = "0x00000000"
LINUX_IMAGE_PROVENANCE = "linux-image-provenance-not-established"

# Win32 MEMORY_BASIC_INFORMATION.Protect base values. Keep this pure helper
# aligned with the native VirtualQuery gate: readable means one of these six
# bases and no PAGE_GUARD/NOCACHE/WRITECOMBINE or unknown modifier bits.
PAGE_NOACCESS = 0x01
PAGE_READONLY = 0x02
PAGE_READWRITE = 0x04
PAGE_WRITECOPY = 0x08
PAGE_EXECUTE = 0x10
PAGE_EXECUTE_READ = 0x20
PAGE_EXECUTE_READWRITE = 0x40
PAGE_EXECUTE_WRITECOPY = 0x80
PAGE_GUARD = 0x100
READABLE_PROTECTIONS = frozenset({
    PAGE_READONLY, PAGE_READWRITE, PAGE_WRITECOPY,
    PAGE_EXECUTE_READ, PAGE_EXECUTE_READWRITE, PAGE_EXECUTE_WRITECOPY,
})


class CensusError(ValueError):
    """The identity proof cannot be established safely."""


class CensusLimitError(CensusError):
    """A bounded input exceeded its cap."""


class NoEvent(CensusError):
    """The bounded log does not contain the rendezvous yet."""


class EmptyArgumentRefusal(CensusError):
    """The existing strict cmdline parser refused an empty argv element."""


class RootTriggerIdentityRefusal(EmptyArgumentRefusal):
    """The strict parser refused the member whose maps contain the root."""

    def __init__(self, identity: "ProcIdentity") -> None:
        super().__init__("proc cmdline contains an empty argument")
        self.identity = identity


def is_readable_windows_protection(value: object) -> bool:
    """Return whether a bounded VirtualQuery protection is readable."""
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        return False
    if value & ~0xFF:
        return False
    return value in READABLE_PROTECTIONS


class RootMappingAbsent(CensusError):
    """This member has no single readable map containing the complete root."""


class ProcMapsAbsent(CensusError):
    """A still-identical member has no maps file and cannot contain the root."""


class LaunchCorrelationAbsent(CensusError):
    """This member lacks the expected nonce-correlated launch metadata."""


@dataclass(frozen=True)
class Deadline:
    """One monotonic operation deadline shared by every census phase."""

    expires_at: float
    clock: Callable[[], float] = time.monotonic

    def check(self) -> None:
        if not math.isfinite(self.expires_at) or self.clock() >= self.expires_at:
            raise CensusError("root census operation deadline expired")

    def remaining(self) -> float:
        self.check()
        remaining = self.expires_at - self.clock()
        if remaining <= 0:
            raise CensusError("root census operation deadline expired")
        return remaining


@dataclass(frozen=True)
class ProcIdentity:
    pid: int
    uid: int
    starttime: int


@dataclass(frozen=True)
class MapEntry:
    begin: int
    end: int
    permissions: str
    device_major: int
    device_minor: int
    inode: int
    path: str | None


@dataclass(frozen=True)
class ImageIdentity:
    path: str
    device: int
    inode: int
    size: int
    sha256: str


@dataclass(frozen=True)
class LaunchCorrelation:
    command_path: str
    comm: str
    cwd: str
    environment: tuple[tuple[str, str], ...]


def _pairs_without_duplicates(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in pairs:
        if key in result:
            raise CensusError("duplicate JSON key")
        result[key] = value
    return result


def _integer(value: object, label: str, *, minimum: int = 0, maximum: int | None = None) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < minimum:
        raise CensusError(f"{label} is not a bounded integer")
    if maximum is not None and value > maximum:
        raise CensusError(f"{label} exceeds its bound")
    return value


def _string(value: object, label: str, pattern: re.Pattern[str] | None = None) -> str:
    if not isinstance(value, str) or not value or len(value) > MAX_PATH:
        raise CensusError(f"{label} is not bounded text")
    if "\x00" in value or "\n" in value or "\r" in value:
        raise CensusError(f"{label} contains a forbidden character")
    if pattern is not None and pattern.fullmatch(value) is None:
        raise CensusError(f"{label} is malformed")
    return value


def validate_event(value: object, *, expected_nonce: str | None = None,
                   expected_case: str | None = None,
                   expected_root: int | None = None,
                   expected_exe: str | None = None,
                   expected_address_library: str | None = None,
                   expected_target_input: str | None = None,
                   expected_module_size: int | None = None,
                   expected_profile_id: str | None = None,
                   expected_profile_sha256: str | None = None) -> dict[str, object]:
    if not isinstance(value, dict):
        raise CensusError("rendezvous event is not an object")
    required = {
        "schema", "event", "status", "operation_nonce", "runtime", "phase",
        "case_id", "worldspace_form_id", "executable_sha256",
        "address_library_sha256", "target_input_sha256", "windows_process_id",
        "root_address", "root_size", "region_base", "region_size", "region_protect",
        "linux_pid_binding", "native_module_relation", "main_module_size",
        "selected_proton_profile_id", "selected_proton_profile_sha256",
        "native_mapped_image_status",
    }
    if set(value) != required:
        raise CensusError("rendezvous event keys changed")
    if (type(value["schema"]) is not int or value["schema"] != SCHEMA or
            value["event"] != EVENT or value["status"] != STATUS):
        raise CensusError("rendezvous schema/event/status mismatch")
    if value["runtime"] != RUNTIME or value["phase"] != PHASE:
        raise CensusError("rendezvous runtime/phase mismatch")
    nonce = _string(value["operation_nonce"], "operation_nonce", NONCE_RE)
    if expected_nonce is not None and nonce != expected_nonce:
        raise CensusError("rendezvous nonce mismatch")
    case_id = _string(value["case_id"], "case_id")
    if case_id not in CASE_RE or (expected_case is not None and case_id != expected_case):
        raise CensusError("rendezvous case is not an allowed fixture")
    worldspace = _string(value["worldspace_form_id"], "worldspace_form_id", re.compile(r"^[0-9A-F]{8}$"))
    if worldspace != "05000800":
        raise CensusError("rendezvous worldspace is not the fixture WRLD")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("target_input_sha256", expected_target_input),
    ):
        actual = _string(value[key], key, HASH_RE)
        if expected is not None and actual != expected:
            raise CensusError(f"{key} mismatch")
    if value["native_module_relation"] != NATIVE_MODULE_RELATION:
        raise CensusError("native module attestation relation is not exact")
    if (value["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or
            (expected_profile_id is not None and
             value["selected_proton_profile_id"] != expected_profile_id)):
        raise CensusError("selected Proton profile identifier is not exact")
    if (not isinstance(value["selected_proton_profile_sha256"], str) or
            not HASH_RE.fullmatch(value["selected_proton_profile_sha256"]) or
            value["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
            (expected_profile_sha256 is not None and
             value["selected_proton_profile_sha256"] != expected_profile_sha256)):
        raise CensusError("selected Proton profile digest is not exact")
    if value["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS:
        raise CensusError("mapped-image comparison status is not exact success")
    module_size = _integer(
        value["main_module_size"], "main_module_size",
        minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    if expected_module_size is not None and module_size != expected_module_size:
        raise CensusError("native module size mismatch")
    root_text = _string(value["root_address"], "root_address", ADDRESS_RE)
    root = int(root_text[2:], 16)
    if root == 0 or root + 0x90 > (1 << 64):
        raise CensusError("root address is outside the bounded address space")
    if expected_root is not None and root != expected_root:
        raise CensusError("root address mismatch")
    _integer(value["windows_process_id"], "windows_process_id", minimum=1, maximum=0xFFFFFFFF)
    if value["linux_pid_binding"] != "not-established":
        raise CensusError("Windows/Linux PID equivalence was overclaimed")
    _integer(value["root_size"], "root_size", minimum=0x90, maximum=0x90)
    _string(value["region_base"], "region_base", ADDRESS_RE)
    _string(value["region_size"], "region_size", ADDRESS_RE)
    region_base = int(str(value["region_base"])[2:], 16)
    region_size = int(str(value["region_size"])[2:], 16)
    if (region_size == 0 or region_base + region_size > (1 << 64) or
            not region_base <= root or root + 0x90 > region_base + region_size):
        raise CensusError("root is outside its attested VirtualQuery region")
    protection = _integer(value["region_protect"], "region_protect", minimum=1, maximum=0xFFFFFFFF)
    if not is_readable_windows_protection(protection):
        raise CensusError("VirtualQuery region is not readable")
    return value


def parse_event_bytes(payload: bytes, **kwargs: object) -> dict[str, object]:
    if not isinstance(payload, bytes) or len(payload) > MAX_EVENT_BYTES:
        raise CensusError("rendezvous event exceeds its byte cap")
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=_pairs_without_duplicates)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise CensusError("rendezvous event is not strict UTF-8 JSON") from error
    return validate_event(value, **kwargs)


CMDLINE_SHAPE_RELATIONS = frozenset({
    "exact-staged-path", "other", "unavailable",
})


def validate_cmdline_shape_refusal(
    value: object,
    *,
    expected_nonce: str | None = None,
    expected_case: str | None = None,
    expected_exe: str | None = None,
    expected_address_library: str | None = None,
    expected_target_input: str | None = None,
    expected_worldspace: str | None = None,
) -> dict[str, object]:
    """Validate the diagnostic-only structural empty-argument artifact.

    This schema intentionally has no argv text, per-argument lengths, hashes,
    environment, paths, or comm/cwd fields.  PID/starttime/UID values are
    private transient identity facts and are accepted only in this ignored
    diagnostic artifact.
    """
    if not isinstance(value, dict):
        raise CensusError("cmdline-shape refusal is not an object")
    required = {
        "schema", "event", "status", "diagnostic_only", "runtime", "phase",
        "operation_nonce", "case_id", "worldspace_form_id",
        "executable_sha256", "address_library_sha256", "target_input_sha256",
        "cgroup_device", "cgroup_inode", "member_count", "members",
    }
    if set(value) != required:
        raise CensusError("cmdline-shape refusal keys changed")
    if (type(value["schema"]) is not int or value["schema"] != CMDLINE_SHAPE_SCHEMA or
            value["event"] != CMDLINE_SHAPE_EVENT or
            value["status"] != CMDLINE_SHAPE_STATUS or
            value["diagnostic_only"] is not True or value["runtime"] != RUNTIME or
            value["phase"] != PHASE):
        raise CensusError("cmdline-shape refusal schema/status mismatch")
    nonce = _string(value["operation_nonce"], "operation_nonce", NONCE_RE)
    if expected_nonce is not None and nonce != expected_nonce:
        raise CensusError("cmdline-shape refusal nonce mismatch")
    case_id = _string(value["case_id"], "case_id")
    if case_id not in CASE_RE or (expected_case is not None and case_id != expected_case):
        raise CensusError("cmdline-shape refusal case mismatch")
    worldspace = _string(
        value["worldspace_form_id"], "worldspace_form_id",
        re.compile(r"^[0-9A-F]{8}$"),
    )
    if worldspace != "05000800" or (expected_worldspace is not None and
                                     worldspace != expected_worldspace):
        raise CensusError("cmdline-shape refusal worldspace mismatch")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("target_input_sha256", expected_target_input),
    ):
        actual = _string(value[key], key, HASH_RE)
        if expected is not None and actual != expected:
            raise CensusError(f"cmdline-shape refusal {key} mismatch")
    _integer(value["cgroup_device"], "cgroup_device", maximum=(1 << 63) - 1)
    _integer(value["cgroup_inode"], "cgroup_inode", minimum=1, maximum=(1 << 63) - 1)
    member_count = _integer(value["member_count"], "member_count", minimum=1, maximum=MAX_MEMBERS)
    members = value["members"]
    if not isinstance(members, list) or len(members) != member_count:
        raise CensusError("cmdline-shape refusal member inventory is incomplete")
    member_keys = {
        "ordinal", "pid", "starttime", "uid", "cmdline_byte_length",
        "argument_count", "empty_argument_indices", "argv0_relation",
    }
    previous_pid: int | None = None
    for ordinal, member in enumerate(members):
        if not isinstance(member, dict) or set(member) != member_keys:
            raise CensusError("cmdline-shape refusal member keys changed")
        if _integer(member["ordinal"], "member ordinal", maximum=MAX_MEMBERS - 1) != ordinal:
            raise CensusError("cmdline-shape refusal member ordinal is not canonical")
        pid = _integer(member["pid"], "member pid", minimum=1, maximum=9_999_999_999)
        if previous_pid is not None and pid <= previous_pid:
            raise CensusError("cmdline-shape refusal member PIDs are not strictly increasing")
        previous_pid = pid
        _integer(member["starttime"], "member starttime", maximum=(1 << 63) - 1)
        _integer(member["uid"], "member uid", maximum=(1 << 31) - 1)
        byte_length = _integer(
            member["cmdline_byte_length"], "cmdline byte length",
            minimum=1, maximum=MAX_CMDLINE_BYTES,
        )
        argument_count = _integer(
            member["argument_count"], "argument count",
            minimum=1, maximum=MAX_CMDLINE_ARGUMENTS,
        )
        indices = member["empty_argument_indices"]
        if not isinstance(indices, list) or len(indices) > MAX_CMDLINE_EMPTY_INDICES:
            raise CensusError("cmdline-shape refusal empty-index list is not bounded")
        if any(
            type(index) is not int or index < 0 or index >= argument_count
            for index in indices
        ) or indices != sorted(set(indices)):
            raise CensusError("cmdline-shape refusal empty indices are not canonical")
        relation = member["argv0_relation"]
        if not isinstance(relation, str) or relation not in CMDLINE_SHAPE_RELATIONS:
            raise CensusError("cmdline-shape refusal argv0 relation is not an enum")
        if byte_length < argument_count:
            raise CensusError("cmdline-shape refusal framing length is impossible")
        if not indices and relation == "unavailable":
            raise CensusError("cmdline-shape refusal unavailable argv0 is unsubstantiated")
    if not any(member["empty_argument_indices"] for member in members):
        raise CensusError("cmdline-shape refusal has no empty argument offender")
    return value


def parse_cmdline_shape_refusal_bytes(payload: bytes, **kwargs: object) -> dict[str, object]:
    if not isinstance(payload, bytes) or len(payload) > MAX_EVENT_BYTES * 4:
        raise CensusLimitError("cmdline-shape refusal exceeds its byte cap")
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=_pairs_without_duplicates)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise CensusError("cmdline-shape refusal is not strict UTF-8 JSON") from error
    return validate_cmdline_shape_refusal(value, **kwargs)


ROOT_TRIGGER_RELATIONS = frozenset({"exact-staged-path", "other", "unavailable"})
ROOT_TRIGGER_EMPTY_CLASSES = frozenset({
    "all-empty", "prefix-empty", "interior-empty", "suffix-empty", "mixed-empty",
})
ROOT_TRIGGER_COMM_RELATIONS = frozenset({"expected-skyrim", "other"})
ROOT_TRIGGER_CWD_RELATIONS = frozenset({"staged-parent", "other"})
ROOT_TRIGGER_ENV_RELATIONS = frozenset({"expected-fields", "mismatch"})


def _validate_member_inventory(value: object, *, label: str) -> list[dict[str, int]]:
    if not isinstance(value, list) or not value or len(value) > MAX_MEMBERS:
        raise CensusError(f"{label} inventory is incomplete")
    result: list[dict[str, int]] = []
    previous_pid: int | None = None
    for ordinal, member in enumerate(value):
        if not isinstance(member, dict) or set(member) != {"pid", "starttime", "uid"}:
            raise CensusError(f"{label} member keys changed")
        pid = _integer(member["pid"], f"{label} member pid", minimum=1, maximum=9_999_999_999)
        if previous_pid is not None and pid <= previous_pid:
            raise CensusError(f"{label} member PIDs are not strictly increasing")
        previous_pid = pid
        result.append({
            "pid": pid,
            "starttime": _integer(member["starttime"], f"{label} member starttime", maximum=(1 << 63) - 1),
            "uid": _integer(member["uid"], f"{label} member uid", maximum=(1 << 31) - 1),
        })
    return result


def validate_root_trigger_identity(
    value: object,
    *,
    expected_nonce: str | None = None,
    expected_case: str | None = None,
    expected_exe: str | None = None,
    expected_address_library: str | None = None,
    expected_target_input: str | None = None,
    expected_worldspace: str | None = None,
    expected_root: int | None = None,
    expected_module_size: int | None = None,
    expected_profile_id: str | None = None,
    expected_profile_sha256: str | None = None,
) -> dict[str, object]:
    """Validate the diagnostic-only identity of the root-mapping trigger.

    The contract deliberately contains no argv/environment/path text and no
    native provenance claim.  It identifies one held-cgroup member whose full
    root range was observed in two identical maps reads, while preserving the
    strict empty-argument refusal and labeling launch/module facts as bounded
    correlation only.
    """
    if not isinstance(value, dict):
        raise CensusError("root-trigger identity is not an object")
    required = {
        "schema", "event", "status", "diagnostic_only", "runtime", "phase",
        "operation_nonce", "case_id", "worldspace_form_id", "executable_sha256",
        "address_library_sha256", "target_input_sha256", "cgroup_device", "cgroup_inode",
        "member_count", "members", "selected_proton_profile_id",
        "selected_proton_profile_sha256", "native_mapped_image_status", "trigger",
    }
    if set(value) != required:
        raise CensusError("root-trigger identity keys changed")
    if (type(value["schema"]) is not int or value["schema"] != ROOT_TRIGGER_SCHEMA or
            value["event"] != ROOT_TRIGGER_EVENT or value["status"] != ROOT_TRIGGER_STATUS or
            value["diagnostic_only"] is not True or value["runtime"] != RUNTIME or
            value["phase"] != PHASE):
        raise CensusError("root-trigger identity schema/status mismatch")
    nonce = _string(value["operation_nonce"], "operation_nonce", NONCE_RE)
    if expected_nonce is not None and nonce != expected_nonce:
        raise CensusError("root-trigger identity nonce mismatch")
    case_id = _string(value["case_id"], "case_id")
    if case_id not in CASE_RE or (expected_case is not None and case_id != expected_case):
        raise CensusError("root-trigger identity case mismatch")
    worldspace = _string(value["worldspace_form_id"], "worldspace_form_id", re.compile(r"^[0-9A-F]{8}$"))
    if worldspace != "05000800" or (expected_worldspace is not None and worldspace != expected_worldspace):
        raise CensusError("root-trigger identity worldspace mismatch")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("target_input_sha256", expected_target_input),
    ):
        actual = _string(value[key], key, HASH_RE)
        if expected is not None and actual != expected:
            raise CensusError(f"root-trigger identity {key} mismatch")
    if (value["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or
            (expected_profile_id is not None and
             value["selected_proton_profile_id"] != expected_profile_id)):
        raise CensusError("root-trigger identity profile identifier is not exact")
    if (not isinstance(value["selected_proton_profile_sha256"], str) or
            not HASH_RE.fullmatch(value["selected_proton_profile_sha256"]) or
            value["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
            (expected_profile_sha256 is not None and
             value["selected_proton_profile_sha256"] != expected_profile_sha256)):
        raise CensusError("root-trigger identity profile digest is not exact")
    if value["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS:
        raise CensusError("root-trigger identity mapped-image status is not exact")
    _integer(value["cgroup_device"], "cgroup_device", maximum=(1 << 63) - 1)
    _integer(value["cgroup_inode"], "cgroup_inode", minimum=1, maximum=(1 << 63) - 1)
    member_count = _integer(value["member_count"], "member_count", minimum=1, maximum=MAX_MEMBERS)
    members = _validate_member_inventory(value["members"], label="root-trigger")
    if len(members) != member_count:
        raise CensusError("root-trigger identity member count is incomplete")
    trigger = value["trigger"]
    trigger_keys = {
        "ordinal", "pid", "starttime", "uid", "root_address", "root_size",
        "mapping_begin", "mapping_end", "mapping_permissions", "mapping_device_major",
        "mapping_device_minor", "mapping_inode", "root_mapping_attestation",
        "cmdline_shape", "comm_relation", "cwd_relation", "environment_relation",
        "ancestry_relation", "native_module_relation", "launch_correlation",
        "executable_provenance", "main_module_size", "selected_proton_profile_id",
        "selected_proton_profile_sha256", "native_mapped_image_status",
    }
    if not isinstance(trigger, dict) or set(trigger) != trigger_keys:
        raise CensusError("root-trigger identity trigger keys changed")
    ordinal = _integer(trigger["ordinal"], "trigger ordinal", maximum=MAX_MEMBERS - 1)
    if ordinal >= member_count:
        raise CensusError("root-trigger identity ordinal is outside the member snapshot")
    trigger_pid = _integer(trigger["pid"], "trigger pid", minimum=1, maximum=9_999_999_999)
    trigger_start = _integer(trigger["starttime"], "trigger starttime", maximum=(1 << 63) - 1)
    trigger_uid = _integer(trigger["uid"], "trigger uid", maximum=(1 << 31) - 1)
    if {"pid": trigger_pid, "starttime": trigger_start, "uid": trigger_uid} != members[ordinal]:
        raise CensusError("root-trigger identity does not bind to its member ordinal")
    root_text = _string(trigger["root_address"], "trigger root address", ADDRESS_RE)
    root = int(root_text[2:], 16)
    if root == 0 or root + 0x90 > (1 << 64) or (expected_root is not None and root != expected_root):
        raise CensusError("root-trigger identity root address mismatch")
    if _integer(trigger["root_size"], "trigger root size", minimum=0x90, maximum=0x90) != 0x90:
        raise CensusError("root-trigger identity root size mismatch")
    begin_text = _string(trigger["mapping_begin"], "mapping begin", ADDRESS_RE)
    end_text = _string(trigger["mapping_end"], "mapping end", ADDRESS_RE)
    begin, end = int(begin_text[2:], 16), int(end_text[2:], 16)
    if begin >= end or end > (1 << 64) or not begin <= root or root + 0x90 > end:
        raise CensusError("root-trigger identity mapping does not contain root")
    permissions = trigger["mapping_permissions"]
    if (not isinstance(permissions, str) or permissions[0:1] != "r" or
            re.fullmatch(r"[r-][w-][x-][ps]", permissions) is None):
        raise CensusError("root-trigger identity mapping permissions are malformed")
    _integer(trigger["mapping_device_major"], "mapping device major", maximum=(1 << 32) - 1)
    _integer(trigger["mapping_device_minor"], "mapping device minor", maximum=(1 << 32) - 1)
    _integer(trigger["mapping_inode"], "mapping inode", maximum=(1 << 63) - 1)
    if trigger["root_mapping_attestation"] != "two-stable-maps-reads":
        raise CensusError("root-trigger identity mapping attestation is not exact")
    shape = trigger["cmdline_shape"]
    shape_keys = {"cmdline_byte_length", "argument_count", "empty_argument_indices", "empty_argument_classification", "argv0_relation"}
    if not isinstance(shape, dict) or set(shape) != shape_keys:
        raise CensusError("root-trigger identity cmdline shape keys changed")
    byte_length = _integer(shape["cmdline_byte_length"], "trigger cmdline byte length", minimum=1, maximum=MAX_CMDLINE_BYTES)
    argument_count = _integer(shape["argument_count"], "trigger argument count", minimum=1, maximum=MAX_CMDLINE_ARGUMENTS)
    indices = shape["empty_argument_indices"]
    if (not isinstance(indices, list) or not indices or len(indices) > MAX_CMDLINE_EMPTY_INDICES or
            any(type(index) is not int or index < 0 or index >= argument_count for index in indices) or
            indices != sorted(set(indices))):
        raise CensusError("root-trigger identity empty indices are not canonical")
    if (not isinstance(shape["empty_argument_classification"], str) or
            shape["empty_argument_classification"] not in ROOT_TRIGGER_EMPTY_CLASSES):
        raise CensusError("root-trigger identity empty classification is not an enum")
    if shape["empty_argument_classification"] != _empty_argument_classification(
            indices, argument_count):
        raise CensusError("root-trigger identity empty classification is inconsistent")
    if (not isinstance(shape["argv0_relation"], str) or
            shape["argv0_relation"] not in ROOT_TRIGGER_RELATIONS):
        raise CensusError("root-trigger identity argv0 relation is not an enum")
    if (shape["argv0_relation"] == "unavailable") != (0 in indices):
        raise CensusError("root-trigger identity argv0 relation is inconsistent")
    minimum_byte_length = argument_count + (argument_count - len(indices))
    if byte_length < minimum_byte_length:
        raise CensusError("root-trigger identity cmdline framing is impossible")
    if (not isinstance(trigger["comm_relation"], str) or
            trigger["comm_relation"] not in ROOT_TRIGGER_COMM_RELATIONS):
        raise CensusError("root-trigger identity comm relation is not an enum")
    if (not isinstance(trigger["cwd_relation"], str) or
            trigger["cwd_relation"] not in ROOT_TRIGGER_CWD_RELATIONS):
        raise CensusError("root-trigger identity cwd relation is not an enum")
    if (not isinstance(trigger["environment_relation"], str) or
            trigger["environment_relation"] not in ROOT_TRIGGER_ENV_RELATIONS):
        raise CensusError("root-trigger identity environment relation is not an enum")
    if trigger["ancestry_relation"] != "not-observed":
        raise CensusError("root-trigger identity ancestry relation is not established")
    if trigger["native_module_relation"] != NATIVE_MODULE_RELATION:
        raise CensusError("root-trigger identity native module relation is not exact")
    if (trigger["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or
            trigger["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
            trigger["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS):
        raise CensusError("root-trigger identity profile/status is not exact")
    module_size = _integer(
        trigger["main_module_size"], "trigger main module size",
        minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    if expected_module_size is not None and module_size != expected_module_size:
        raise CensusError("root-trigger identity main module size mismatch")
    if (not isinstance(trigger["launch_correlation"], str) or
            trigger["launch_correlation"] not in {"nonce-bound-metadata", "metadata-mismatch"}):
        raise CensusError("root-trigger identity launch correlation is not an enum")
    if ((trigger["environment_relation"] == "expected-fields") !=
            (trigger["launch_correlation"] == "nonce-bound-metadata")):
        raise CensusError("root-trigger identity environment/launch relation is inconsistent")
    if trigger["executable_provenance"] != LINUX_IMAGE_PROVENANCE:
        raise CensusError("root-trigger identity executable provenance is overclaimed")
    return value


def parse_root_trigger_identity_bytes(payload: bytes, **kwargs: object) -> dict[str, object]:
    if not isinstance(payload, bytes) or len(payload) > MAX_EVENT_BYTES * 4:
        raise CensusLimitError("root-trigger identity exceeds its byte cap")
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=_pairs_without_duplicates)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise CensusError("root-trigger identity is not strict UTF-8 JSON") from error
    return validate_root_trigger_identity(value, **kwargs)


def validate_release_ack(value: object, *, event: dict[str, object],
                         expected_nonce: str | None = None,
                         expected_case: str | None = None,
                         expected_root: int | None = None,
                         expected_exe: str | None = None,
                         expected_address_library: str | None = None,
                         expected_target_input: str | None = None,
                         expected_module_size: int | None = None,
                         expected_profile_id: str | None = None,
                         expected_profile_sha256: str | None = None) -> dict[str, object]:
    if not isinstance(value, dict):
        raise CensusError("release acknowledgement is not an object")
    required = {
        "schema", "event", "status", "operation_nonce", "runtime", "phase",
        "case_id", "worldspace_form_id", "executable_sha256",
        "address_library_sha256", "target_input_sha256", "windows_process_id",
        "root_address", "root_size", "bounded_hold_release_accepted",
        "native_module_relation", "main_module_size", "selected_proton_profile_id",
        "selected_proton_profile_sha256", "native_mapped_image_status",
    }
    if set(value) != required:
        raise CensusError("release acknowledgement keys changed")
    if (type(value["schema"]) is not int or value["schema"] != SCHEMA or
            value["event"] != ACK_EVENT or value["status"] != "accepted" or
            value["runtime"] != RUNTIME or value["phase"] != PHASE or
            value["bounded_hold_release_accepted"] is not True):
        raise CensusError("release acknowledgement schema/status mismatch")
    nonce = _string(value["operation_nonce"], "operation_nonce", NONCE_RE)
    if expected_nonce is not None and nonce != expected_nonce:
        raise CensusError("release acknowledgement nonce mismatch")
    if nonce != event.get("operation_nonce"):
        raise CensusError("release acknowledgement is not bound to the event nonce")
    case_id = _string(value["case_id"], "case_id")
    if case_id not in CASE_RE or case_id != event.get("case_id"):
        raise CensusError("release acknowledgement case mismatch")
    if expected_case is not None and case_id != expected_case:
        raise CensusError("release acknowledgement expected case mismatch")
    worldspace = _string(value["worldspace_form_id"], "worldspace_form_id",
                         re.compile(r"^[0-9A-F]{8}$"))
    if worldspace != event.get("worldspace_form_id"):
        raise CensusError("release acknowledgement worldspace mismatch")
    root_text = _string(value["root_address"], "root_address", ADDRESS_RE)
    root = int(root_text[2:], 16)
    if root != root_address(event) or (expected_root is not None and root != expected_root):
        raise CensusError("release acknowledgement root mismatch")
    _integer(value["root_size"], "root_size", minimum=0x90, maximum=0x90)
    if value["root_size"] != event.get("root_size"):
        raise CensusError("release acknowledgement root size mismatch")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("target_input_sha256", expected_target_input),
    ):
        actual = _string(value[key], key, HASH_RE)
        if actual != event.get(key) or (expected is not None and actual != expected):
            raise CensusError(f"release acknowledgement {key} mismatch")
    windows_pid = _integer(value["windows_process_id"], "windows_process_id",
                           minimum=1, maximum=0xFFFFFFFF)
    if windows_pid != event.get("windows_process_id"):
        raise CensusError("release acknowledgement Windows PID mismatch")
    if value["native_module_relation"] != event.get("native_module_relation") or \
            value["native_module_relation"] != NATIVE_MODULE_RELATION:
        raise CensusError("release acknowledgement native module relation mismatch")
    if (value["selected_proton_profile_id"] != event.get("selected_proton_profile_id") or
            value["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or
            (expected_profile_id is not None and
             value["selected_proton_profile_id"] != expected_profile_id)):
        raise CensusError("release acknowledgement profile identifier mismatch")
    if (value["selected_proton_profile_sha256"] != event.get("selected_proton_profile_sha256") or
            value["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
            (expected_profile_sha256 is not None and
             value["selected_proton_profile_sha256"] != expected_profile_sha256)):
        raise CensusError("release acknowledgement profile digest mismatch")
    if (value["native_mapped_image_status"] != event.get("native_mapped_image_status") or
            value["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS):
        raise CensusError("release acknowledgement mapped-image status mismatch")
    module_size = _integer(
        value["main_module_size"], "main_module_size",
        minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    if (module_size != event.get("main_module_size") or
            (expected_module_size is not None and module_size != expected_module_size)):
        raise CensusError("release acknowledgement native module size mismatch")
    return value


def root_address(event: dict[str, object]) -> int:
    return int(str(event["root_address"])[2:], 16)


def parse_proc_stat(payload: bytes, pid: int) -> int:
    if not PID_RE.fullmatch(str(pid)) or len(payload) > MAX_PROC_READ:
        raise CensusError("PID/stat bound is invalid")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("proc stat is not ASCII") from error
    close = text.rfind(")")
    if close < 0 or close + 2 >= len(text) or not text.endswith("\n"):
        raise CensusError("proc stat is malformed")
    fields = text[close + 2 :].strip().split()
    if len(fields) <= 19 or fields[0] not in {"R", "S", "D", "T", "t", "W", "X", "Z", "P", "I"}:
        raise CensusError("proc stat is truncated")
    try:
        value = int(fields[19], 10)
    except ValueError as error:
        raise CensusError("proc stat starttime is malformed") from error
    if value < 0:
        raise CensusError("proc stat starttime is negative")
    return value


def parse_cgroup_procs(payload: bytes) -> list[int]:
    if not isinstance(payload, bytes) or len(payload) > MAX_CGROUP_BYTES:
        raise CensusError("cgroup.procs exceeds its byte cap")
    result: list[int] = []
    seen: set[int] = set()
    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise CensusError("cgroup.procs is not ASCII") from error
    if not lines:
        raise CensusError("cgroup.procs is empty")
    for line in lines:
        if PID_RE.fullmatch(line) is None:
            raise CensusError("cgroup.procs contains a malformed PID")
        pid = int(line, 10)
        if pid in seen:
            raise CensusError("cgroup.procs contains a duplicate PID")
        seen.add(pid)
        result.append(pid)
        if len(result) > MAX_CGROUP_PIDS:
            raise CensusLimitError("cgroup member count exceeds its cap")
    # cgroup.procs enumeration order is not an identity property.  Preserve
    # duplicate rejection above, then make every snapshot/artifact canonical.
    return sorted(result)


def parse_maps(payload: bytes) -> list[MapEntry]:
    if not isinstance(payload, bytes) or len(payload) > MAX_MAP_BYTES:
        raise CensusLimitError("proc maps exceeds its byte cap")
    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise CensusError("proc maps is not ASCII") from error
    if not lines or len(lines) > MAX_MAP_LINES:
        raise CensusLimitError("proc maps line count is outside its cap")
    entries: list[MapEntry] = []
    for line in lines:
        match = MAP_RE.fullmatch(line)
        if match is None:
            raise CensusError("proc maps contains a malformed line")
        begin, end, perms, _offset, major, minor, inode, path = match.groups()
        begin_i, end_i = int(begin, 16), int(end, 16)
        if begin_i >= end_i or end_i > (1 << 64):
            raise CensusError("proc map range is invalid")
        if path is not None and "\x00" in path:
            raise CensusError("proc map path is malformed")
        entries.append(MapEntry(
            begin_i, end_i, perms, int(major, 16), int(minor, 16), int(inode, 10), path
        ))
    return entries


def _safe_read_fd(fd: int, limit: int, *, deadline: Deadline | None = None) -> bytes:
    if not isinstance(fd, int) or fd < 0:
        raise CensusError("invalid input descriptor")
    chunks: list[bytes] = []
    total = 0
    while total <= limit:
        if deadline is not None:
            deadline.check()
        chunk = os.read(fd, min(READ_CHUNK, limit + 1 - total))
        if not chunk:
            break
        total += len(chunk)
        if total > limit:
            raise CensusLimitError("descriptor input exceeds its cap")
        chunks.append(chunk)
        if deadline is not None:
            deadline.check()
    return b"".join(chunks)


def _read_path_secure(path: Path, limit: int, *, deadline: Deadline | None = None) -> bytes:
    if deadline is not None:
        deadline.check()
    try:
        before = os.lstat(path)
    except OSError as error:
        raise CensusError("event path is unavailable") from error
    if not stat.S_ISREG(before.st_mode) or stat.S_ISLNK(before.st_mode):
        raise CensusError("event path is not a regular non-symlink file")
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise CensusError("event path cannot be held without following a link") from error
    try:
        held = os.fstat(fd)
        if (held.st_dev, held.st_ino, held.st_size) != (before.st_dev, before.st_ino, before.st_size):
            raise CensusError("event path identity changed while opening")
        data = _safe_read_fd(fd, limit, deadline=deadline)
        after = os.fstat(fd)
        current = os.lstat(path)
        if ((after.st_dev, after.st_ino, after.st_size) != (held.st_dev, held.st_ino, len(data)) or
                (current.st_dev, current.st_ino, current.st_size) !=
                (held.st_dev, held.st_ino, held.st_size)):
            raise CensusError("event path changed during read")
        if deadline is not None:
            deadline.check()
        return data
    finally:
        os.close(fd)


def _read_at(directory_fd: int, name: str, limit: int,
             *, deadline: Deadline | None = None) -> bytes:
    if not isinstance(name, str) or not name or "/" in name or name in {".", ".."}:
        raise CensusError("unsafe descriptor-relative name")
    try:
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=directory_fd)
    except OSError as error:
        raise CensusError(f"cannot open {name} safely") from error
    try:
        if deadline is not None:
            deadline.check()
        before = os.fstat(fd)
        if stat.S_ISLNK(before.st_mode):
            raise CensusError(f"{name} is a symlink")
        os.lseek(fd, 0, os.SEEK_SET)
        data = _safe_read_fd(fd, limit, deadline=deadline)
        after = os.fstat(fd)
        # cgroup.procs is a kernel control file whose reported st_size may be
        # zero even when a bounded read returns member PIDs. Identity, not a
        # pseudo-file size, is the race invariant here.
        if before.st_dev != after.st_dev or before.st_ino != after.st_ino:
            raise CensusError(f"{name} changed during read")
        if deadline is not None:
            deadline.check()
        return data
    finally:
        os.close(fd)


def _read_relative(directory_fd: int, relative: tuple[str, ...], limit: int,
                   expected_device: int, expected_inode: int,
                   *, deadline: Deadline | None = None) -> bytes | None:
    info = os.fstat(directory_fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_dev != expected_device or info.st_ino != expected_inode:
        raise CensusError("held directory identity changed")
    opened: list[int] = []
    parent = directory_fd
    try:
        for component in relative[:-1]:
            if deadline is not None:
                deadline.check()
            if not component or component in {".", ".."} or "/" in component:
                raise CensusError("unsafe relative diagnostic path")
            parent = os.open(component, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=parent)
            opened.append(parent)
        try:
            if deadline is not None:
                deadline.check()
            fd = os.open(relative[-1], os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=parent)
        except OSError as error:
            if error.errno == errno.ENOENT:
                return None
            raise CensusError("diagnostic log cannot be opened safely") from error
    except OSError as error:
        if error.errno == errno.ENOENT:
            return None
        raise CensusError("diagnostic log path cannot be opened safely") from error
    finally:
        for child in reversed(opened):
            os.close(child)
    try:
        if deadline is not None:
            deadline.check()
        held = os.fstat(fd)
        if not stat.S_ISREG(held.st_mode) or held.st_size > MAX_EVENT_BYTES * 1024:
            raise CensusLimitError("diagnostic log exceeds its bound")
        data = _safe_read_fd(fd, MAX_EVENT_BYTES * 1024, deadline=deadline)
        after = os.fstat(fd)
        if (held.st_dev, held.st_ino, held.st_size) != (after.st_dev, after.st_ino, after.st_size) or after.st_size != len(data):
            raise CensusError("diagnostic log changed during read")
        if deadline is not None:
            deadline.check()
        return data
    finally:
        os.close(fd)


def _extract_events(prefix_fd: int, prefix_device: int, prefix_inode: int,
                    *, deadline: Deadline | None = None) -> tuple[list[dict[str, object]], list[dict[str, object]]]:
    candidates = (
        ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim Special Edition", "SKSE", "GrassOracle.log"),
        ("drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim.INI", "SKSE", "GrassOracle.log"),
    )
    payloads = [
        data for relative in candidates
        if (data := _read_relative(prefix_fd, relative, MAX_EVENT_BYTES * 1024,
                                    prefix_device, prefix_inode,
                                    deadline=deadline)) is not None
    ]
    if len(payloads) != 1:
        raise NoEvent("exactly one bounded Skyrim log is not present")
    try:
        lines = payloads[0].decode("utf-8", errors="strict").splitlines()
    except UnicodeDecodeError as error:
        raise CensusError("Skyrim log is not strict UTF-8") from error
    prefix = re.compile(r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\] \[[A-Za-z]+\] (.*)$")
    events: list[dict[str, object]] = []
    acknowledgements: list[dict[str, object]] = []
    for line in lines:
        match = prefix.fullmatch(line)
        if match is None or not match.group(1).startswith("{"):
            continue
        try:
            value = json.loads(match.group(1), object_pairs_hook=_pairs_without_duplicates)
        except (json.JSONDecodeError, CensusError) as error:
            raise CensusError("structured Skyrim log event is malformed") from error
        if not isinstance(value, dict):
            raise CensusError("structured Skyrim log event is not an object")
        event = value.get("event")
        if event == EVENT:
            events.append(value)
        if event == ACK_EVENT:
            acknowledgements.append(value)
        if event in {"large-ref-merge-capture", "large-ref-merge-ready", "large-ref-merge-ready-map"} or (event == "large-ref-merge" and value.get("status") == "ready"):
            raise CensusError("forbidden live map/ready event was emitted")
    return events, acknowledgements


def _extract_rendezvous(prefix_fd: int, prefix_device: int, prefix_inode: int,
                        *, deadline: Deadline | None = None) -> dict[str, object]:
    events, _ = _extract_events(prefix_fd, prefix_device, prefix_inode,
                                 deadline=deadline)
    if not events:
        raise NoEvent("root rendezvous event is not present yet")
    if len(events) != 1:
        raise CensusError("duplicate root rendezvous events were emitted")
    return events[0]


def _extract_release_ack(prefix_fd: int, prefix_device: int, prefix_inode: int,
                         *, deadline: Deadline | None = None) -> tuple[dict[str, object], dict[str, object]]:
    events, acknowledgements = _extract_events(
        prefix_fd, prefix_device, prefix_inode, deadline=deadline)
    if not events:
        raise NoEvent("root rendezvous event is not present yet")
    if len(events) != 1:
        raise CensusError("duplicate root rendezvous events were emitted")
    if not acknowledgements:
        raise NoEvent("root release acknowledgement is not present yet")
    if len(acknowledgements) != 1:
        raise CensusError("duplicate root release acknowledgements were emitted")
    return events[0], acknowledgements[0]


def _write_event(directory_fd: int, name: str, value: dict[str, object],
                 *, deadline: Deadline | None = None) -> int:
    payload = (json.dumps(value, separators=(",", ":")) + "\n").encode("utf-8")
    if len(payload) > MAX_EVENT_BYTES:
        raise CensusLimitError("rendezvous event artifact exceeds its bound")
    if deadline is not None:
        deadline.check()
    info = os.fstat(directory_fd)
    if not stat.S_ISDIR(info.st_mode):
        raise CensusError("event output descriptor is not a directory")
    try:
        fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=directory_fd)
    except OSError as error:
        raise CensusError("rendezvous event artifact already exists or is unsafe") from error
    try:
        offset = 0
        while offset < len(payload):
            if deadline is not None:
                deadline.check()
            count = os.write(fd, payload[offset:])
            if count <= 0:
                raise CensusError("rendezvous event artifact write failed")
            offset += count
        os.fsync(fd)
        if deadline is not None:
            deadline.check()
        if os.fstat(fd).st_size != len(payload):
            raise CensusError("rendezvous event artifact changed")
        return fd
    except Exception:
        os.close(fd)
        raise


def _write_event_artifact(directory_fd: int, name: str, value: dict[str, object],
                          *, deadline: Deadline | None = None) -> None:
    payload = (json.dumps(value, separators=(",", ":")) + "\n").encode("utf-8")
    fd = _write_event(directory_fd, name, value, deadline=deadline)
    try:
        os.close(fd)
    except OSError as error:
        raise CensusError("event artifact descriptor could not be closed") from error
    digest_name = name + ".sha256"
    if "/" in digest_name or not digest_name or len(digest_name) > MAX_PATH:
        raise CensusError("event artifact hash name is unsafe")
    _write_bytes(
        directory_fd, digest_name,
        (hashlib.sha256(payload).hexdigest() + "  " + name + "\n").encode("ascii"),
        deadline=deadline,
    )
FDStat = Callable[[int], os.stat_result]


def _proc_read(
    proc_root: Path,
    pid: int,
    name: str,
    limit: int,
    *,
    fstat: FDStat = os.fstat,
    deadline: Deadline | None = None,
) -> bytes:
    if not PID_RE.fullmatch(str(pid)) or "/" in name or name in {"", ".", ".."}:
        raise CensusError("unsafe proc path")
    process = proc_root / str(pid)
    process_fd = -1
    try:
        info = os.lstat(process)
        if not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode):
            raise CensusError("proc process entry is not a real directory")
        process_fd = os.open(process, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        held_directory = fstat(process_fd)
        if (held_directory.st_dev, held_directory.st_ino) != (info.st_dev, info.st_ino):
            raise CensusError("proc process directory changed while opening")
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=process_fd)
    except OSError as error:
        if error.errno == errno.ENOENT and name in {"cmdline", "comm", "environ"}:
            raise LaunchCorrelationAbsent(f"member has no proc {name}") from error
        if error.errno in {errno.ENOENT, errno.EACCES, errno.EPERM} and name == "maps":
            # A stable zombie/helper can remain in the held cgroup after its
            # address space is gone.  The caller re-attests its PID/starttime,
            # UID, and membership before treating this as noncandidate; a
            # disappearing/replaced process still fails that re-attestation.
            raise ProcMapsAbsent(f"proc member {pid} has no maps") from error
        raise CensusError(
            f"proc entry {pid}/{name} disappeared or is unsafe (errno={error.errno})"
        ) from error
    try:
        if deadline is not None:
            deadline.check()
        before = fstat(fd)
        if not stat.S_ISREG(before.st_mode):
            raise CensusError("proc pseudo-file is not a regular readable entry")
        data = _safe_read_fd(fd, limit, deadline=deadline)
        after = fstat(fd)
        current_directory = fstat(process_fd)
        if (before.st_ino != after.st_ino or before.st_dev != after.st_dev or
                not stat.S_ISREG(after.st_mode) or
                (current_directory.st_dev, current_directory.st_ino) !=
                (held_directory.st_dev, held_directory.st_ino)):
            raise CensusError("proc file changed during read")
        if deadline is not None:
            deadline.check()
        return data
    finally:
        os.close(fd)
        if process_fd >= 0:
            os.close(process_fd)


ProcReader = Callable[[Path, int, str, int], bytes]


def _read_proc(proc_root: Path, pid: int, name: str, limit: int,
               proc_reader: ProcReader, deadline: Deadline | None) -> bytes:
    if deadline is not None:
        deadline.check()
    if proc_reader is _proc_read:
        payload = _proc_read(proc_root, pid, name, limit, deadline=deadline)
    else:
        payload = proc_reader(proc_root, pid, name, limit)
    if deadline is not None:
        deadline.check()
    return payload


def _proc_identity(proc_root: Path, pid: int, proc_reader: ProcReader = _proc_read,
                   *, deadline: Deadline | None = None) -> ProcIdentity:
    process = proc_root / str(pid)
    try:
        directory = os.lstat(process)
        if not stat.S_ISDIR(directory.st_mode) or stat.S_ISLNK(directory.st_mode):
            raise CensusError("proc process directory is not real")
        uid = directory.st_uid
    except OSError as error:
        raise CensusError("proc process directory disappeared") from error
    return ProcIdentity(pid, uid, parse_proc_stat(
        _read_proc(proc_root, pid, "stat", MAX_PROC_READ, proc_reader, deadline), pid))


def _proc_maps(proc_root: Path, pid: int, proc_reader: ProcReader = _proc_read,
               *, deadline: Deadline | None = None) -> tuple[bytes, list[MapEntry]]:
    payload = _read_proc(proc_root, pid, "maps", MAX_MAP_BYTES, proc_reader, deadline)
    return payload, parse_maps(payload)


def _proc_link(proc_root: Path, pid: int, name: str,
               *, deadline: Deadline | None = None) -> str:
    if name != "cwd" or not PID_RE.fullmatch(str(pid)):
        raise CensusError("unsafe proc link")
    process = proc_root / str(pid)
    try:
        info = os.lstat(process)
        if not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode):
            raise CensusError("proc process directory is not real")
        process_fd = os.open(
            process, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
        )
    except OSError as error:
        raise CensusError(f"proc link {pid}/{name} disappeared or is unsafe") from error
    try:
        if deadline is not None:
            deadline.check()
        held = os.fstat(process_fd)
        if (held.st_dev, held.st_ino) != (info.st_dev, info.st_ino):
            raise CensusError("proc link directory changed while opening")
        try:
            value = os.readlink(name, dir_fd=process_fd)
        except OSError as error:
            if error.errno == errno.ENOENT:
                raise LaunchCorrelationAbsent("member has no proc cwd") from error
            raise CensusError("proc cwd link is unavailable") from error
        after = os.fstat(process_fd)
        if (after.st_dev, after.st_ino) != (held.st_dev, held.st_ino):
            raise CensusError("proc link directory changed during read")
        if not value or "\x00" in value or "\n" in value or "\r" in value:
            raise CensusError("proc cwd link is malformed")
        if deadline is not None:
            deadline.check()
        return value
    finally:
        os.close(process_fd)


def _parse_cmdline(payload: bytes) -> list[str]:
    if not isinstance(payload, bytes) or len(payload) == 0 or len(payload) > MAX_CMDLINE_BYTES:
        raise CensusLimitError("proc cmdline is outside its byte cap")
    if not payload.endswith(b"\0"):
        raise CensusError("proc cmdline is not NUL terminated")
    fields = payload[:-1].split(b"\0")
    if not fields or any(not field for field in fields):
        raise EmptyArgumentRefusal("proc cmdline contains an empty argument")
    try:
        return [field.decode("utf-8") for field in fields]
    except UnicodeDecodeError as error:
        raise CensusError("proc cmdline is not strict UTF-8") from error


def _parse_cmdline_shape(payload: bytes, image: ImageIdentity) -> dict[str, object]:
    """Parse only bounded cmdline structure for the diagnostic artifact."""
    if not isinstance(payload, bytes) or len(payload) == 0 or len(payload) > MAX_CMDLINE_BYTES:
        raise CensusLimitError("proc cmdline is outside its byte cap")
    if not payload.endswith(b"\0"):
        raise CensusError("proc cmdline is not NUL terminated")
    fields = payload[:-1].split(b"\0")
    if not fields or len(fields) > MAX_CMDLINE_ARGUMENTS:
        raise CensusError("proc cmdline argument framing is outside its bound")
    try:
        text_fields = [field.decode("utf-8") for field in fields]
    except UnicodeDecodeError as error:
        raise CensusError("proc cmdline is not strict UTF-8") from error
    empty_indices = [index for index, field in enumerate(fields) if not field]
    if not text_fields[0]:
        argv0_relation = "unavailable"
    else:
        expected_host = os.path.normpath(image.path)
        expected_windows = "Z:" + expected_host.replace("/", "\\")
        argv0_relation = (
            "exact-staged-path" if text_fields[0] in {expected_host, expected_windows}
            else "other"
        )
    return {
        "cmdline_byte_length": len(payload),
        "argument_count": len(fields),
        "empty_argument_indices": empty_indices,
        "argv0_relation": argv0_relation,
    }


def _parse_environ(payload: bytes) -> dict[str, str]:
    if not isinstance(payload, bytes) or len(payload) == 0 or len(payload) > MAX_ENV_BYTES:
        raise CensusLimitError("proc environ is outside its byte cap")
    if not payload.endswith(b"\0"):
        raise CensusError("proc environ is not NUL terminated")
    result: dict[str, str] = {}
    for field in payload[:-1].split(b"\0"):
        if b"=" not in field:
            raise CensusError("proc environ contains a malformed field")
        key_bytes, value_bytes = field.split(b"=", 1)
        try:
            key, value = key_bytes.decode("ascii"), value_bytes.decode("utf-8")
        except UnicodeDecodeError as error:
            raise CensusError("proc environ is not strict text") from error
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", key) or key in result:
            raise CensusError("proc environ contains an invalid or duplicate key")
        if "\n" in value or "\r" in value:
            raise CensusError("proc environ contains a forbidden value")
        result[key] = value
    return result


def _normalized_path(value: str) -> str:
    if not value.startswith("/") or "\x00" in value:
        raise CensusError("launch path is not absolute")
    return os.path.normpath(value)


def _launch_correlation(
    *,
    proc_root: Path,
    identity: ProcIdentity,
    image: ImageIdentity,
    event: dict[str, object],
    expected_release_path: str | None,
    proc_reader: ProcReader,
    deadline: Deadline | None = None,
) -> LaunchCorrelation:
    cmdline = _parse_cmdline(_read_proc(
        proc_root, identity.pid, "cmdline", MAX_CMDLINE_BYTES, proc_reader, deadline))
    comm_payload = _read_proc(
        proc_root, identity.pid, "comm", MAX_PROC_READ, proc_reader, deadline)
    try:
        comm = comm_payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("proc comm is not ASCII") from error
    if not comm.endswith("\n") or comm[:-1] == "":
        raise CensusError("proc comm is malformed")
    cwd = _normalized_path(_proc_link(proc_root, identity.pid, "cwd", deadline=deadline))
    expected_cwd = _normalized_path(str(Path(image.path).parent))
    expected_host = _normalized_path(image.path)
    expected_windows = "Z:" + expected_host.replace("/", "\\")
    expected_paths = {expected_host, expected_windows}
    # The launcher contract establishes argv[0] as the staged Skyrim path.
    # A later argument containing that path is not provenance and refuses the
    # candidate rather than being treated as equivalent.
    if not cmdline or cmdline[0] not in expected_paths or any(
            arg in expected_paths for arg in cmdline[1:]) or \
            comm[:-1] != "SkyrimSE.exe" or cwd != expected_cwd:
        raise LaunchCorrelationAbsent("member launch correlation does not match staged Skyrim")
    expected_environment = {
        "GRASS_ORACLE_MODE": "large-ref-merge",
        "GRASS_ORACLE_LARGE_REF_CASE": str(event["case_id"]),
        "GRASS_ORACLE_LARGE_REF_WORLDSPACE": str(event["worldspace_form_id"]),
        "GRASS_ORACLE_LARGE_REF_NONCE": str(event["operation_nonce"]),
        "GRASS_ORACLE_EXE_SHA256": str(event["executable_sha256"]),
        "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256": str(event["address_library_sha256"]),
        "GRASS_ORACLE_TARGET_INPUT_SHA256": str(event["target_input_sha256"]),
        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID": str(event["selected_proton_profile_id"]),
        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256": str(event["selected_proton_profile_sha256"]),
    }
    if expected_release_path is not None:
        expected_environment["GRASS_ORACLE_LARGE_REF_RELEASE_PATH"] = expected_release_path
    environment = _parse_environ(_read_proc(
        proc_root, identity.pid, "environ", MAX_ENV_BYTES, proc_reader, deadline))
    if any(environment.get(key) != value for key, value in expected_environment.items()):
        raise LaunchCorrelationAbsent("member launch environment does not match rendezvous")
    return LaunchCorrelation(
        cmdline[0], comm[:-1], cwd,
        tuple(sorted((key, environment[key]) for key in expected_environment)),
    )


def _read_cgroup(cgroup_fd: int, expected_device: int, expected_inode: int,
                 *, deadline: Deadline | None = None) -> list[int]:
    if deadline is not None:
        deadline.check()
    info = os.fstat(cgroup_fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_dev != expected_device or info.st_ino != expected_inode:
        raise CensusError("held cgroup descriptor identity changed")
    members = parse_cgroup_procs(_read_at(
        cgroup_fd, "cgroup.procs", MAX_CGROUP_BYTES, deadline=deadline))
    info_after = os.fstat(cgroup_fd)
    if info_after.st_dev != expected_device or info_after.st_ino != expected_inode:
        raise CensusError("held cgroup descriptor changed after enumeration")
    if deadline is not None:
        deadline.check()
    return members


def _image_identity(image_path: Path, expected_hash: str,
                    *, deadline: Deadline | None = None) -> ImageIdentity:
    if deadline is not None:
        deadline.check()
    if not HASH_RE.fullmatch(expected_hash):
        raise CensusError("image hash is malformed")
    try:
        info = os.lstat(image_path)
    except OSError as error:
        raise CensusError("staged image is unavailable") from error
    if not stat.S_ISREG(info.st_mode) or stat.S_ISLNK(info.st_mode):
        raise CensusError("staged image is not a regular non-symlink file")
    try:
        if image_path.resolve(strict=True) != image_path:
            raise CensusError("staged image path is not canonical")
    except OSError as error:
        raise CensusError("staged image path cannot be canonicalized") from error
    if deadline is not None:
        deadline.check()
    digest = hashlib.sha256()
    try:
        image_fd = os.open(image_path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise CensusError("staged image cannot be held without following a link") from error
    try:
        held = os.fstat(image_fd)
        if (held.st_dev, held.st_ino, held.st_size) != (info.st_dev, info.st_ino, info.st_size):
            raise CensusError("staged image identity changed while opening")
        while True:
            if deadline is not None:
                deadline.check()
            chunk = os.read(image_fd, READ_CHUNK)
            if not chunk:
                break
            digest.update(chunk)
            if deadline is not None:
                deadline.check()
        final_fd = os.fstat(image_fd)
        final_path = os.lstat(image_path)
        if ((final_fd.st_dev, final_fd.st_ino, final_fd.st_size) !=
                (info.st_dev, info.st_ino, info.st_size) or
                (final_path.st_dev, final_path.st_ino, final_path.st_size) !=
                (info.st_dev, info.st_ino, info.st_size)):
            raise CensusError("staged image identity changed")
    except OSError as error:
        raise CensusError("staged image disappeared during hash") from error
    finally:
        os.close(image_fd)
    if digest.hexdigest() != expected_hash:
        raise CensusError("staged image hash mismatch")
    if deadline is not None:
        deadline.check()
    return ImageIdentity(str(image_path), info.st_dev, info.st_ino, info.st_size, expected_hash)


def _mapping_for_root(entries: Iterable[MapEntry], address: int) -> MapEntry:
    end_address = address + 0x90
    if address <= 0 or end_address > (1 << 64):
        raise CensusError("root address range is outside the bounded address space")
    candidates: list[MapEntry] = []
    for entry in entries:
        if entry.permissions[0] != "r" or not entry.begin <= address or end_address > entry.end:
            continue
        candidates.append(entry)
    if not candidates:
        raise RootMappingAbsent("root address has no complete readable mapping")
    if len(candidates) > 1:
        raise CensusError("root address has multiple exact readable mappings")
    return candidates[0]


@dataclass(frozen=True)
class CandidateObservation:
    identity: ProcIdentity
    first_maps_payload: bytes
    root_mapping: MapEntry
    launch: LaunchCorrelation


def _observe_candidate(
    *,
    identity: ProcIdentity,
    member_pids: list[int],
    cgroup_fd: int,
    cgroup_device: int,
    cgroup_inode: int,
    proc_root: Path,
    address: int,
    image: ImageIdentity,
    event: dict[str, object],
    expected_release_path: str | None,
    proc_reader: ProcReader = _proc_read,
    absence_counts: dict[str, int] | None = None,
    image_observed: list[str] | None = None,
    deadline: Deadline | None = None,
) -> CandidateObservation | None:
    """Observe one member, with typed absence distinct from refusal."""
    if _read_cgroup(cgroup_fd, cgroup_device, cgroup_inode, deadline=deadline) != member_pids:
        raise CensusError("cgroup membership changed before map observation")
    try:
        first_payload, first_entries = _proc_maps(
            proc_root, identity.pid, proc_reader, deadline=deadline)
        if image_observed is not None:
            for entry in first_entries:
                if (entry.path is not None and
                        (Path(entry.path).name.casefold() == Path(image.path).name.casefold() or
                         Path(entry.path).name.casefold().startswith(
                             Path(image.path).name.casefold() + " "))):
                    image_observed.append(
                        f"{entry.path}|{entry.device_major:02x}:{entry.device_minor:02x}|{entry.inode}"
                    )
                    if len(image_observed) >= 32:
                        break
        first_root = _mapping_for_root(first_entries, address)
        try:
            first_launch = _launch_correlation(
                proc_root=proc_root, identity=identity, image=image, event=event,
                expected_release_path=expected_release_path, proc_reader=proc_reader,
                deadline=deadline,
            )
        except EmptyArgumentRefusal as error:
            raise RootTriggerIdentityRefusal(identity) from error
    except RootMappingAbsent:
        absence = True
        if absence_counts is not None:
            absence_counts["root"] = absence_counts.get("root", 0) + 1
    except ProcMapsAbsent:
        absence = True
        if absence_counts is not None:
            absence_counts["maps"] = absence_counts.get("maps", 0) + 1
    except LaunchCorrelationAbsent:
        absence = True
        if absence_counts is not None:
            absence_counts["launch"] = absence_counts.get("launch", 0) + 1
    else:
        absence = False
    if absence:
        current = _proc_identity(proc_root, identity.pid, proc_reader, deadline=deadline)
        if current != identity:
            raise CensusError("noncandidate PID/starttime/UID changed during observation")
        if _read_cgroup(cgroup_fd, cgroup_device, cgroup_inode, deadline=deadline) != member_pids:
            raise CensusError("cgroup membership changed during noncandidate observation")
        return None
    second_payload, second_entries = _proc_maps(
        proc_root, identity.pid, proc_reader, deadline=deadline)
    if first_payload != second_payload:
        raise CensusError("target maps changed during observation")
    try:
        second_root = _mapping_for_root(second_entries, address)
        try:
            second_launch = _launch_correlation(
                proc_root=proc_root, identity=identity, image=image, event=event,
                expected_release_path=expected_release_path, proc_reader=proc_reader,
                deadline=deadline,
            )
        except EmptyArgumentRefusal as error:
            raise RootTriggerIdentityRefusal(identity) from error
    except RootMappingAbsent as error:
        raise CensusError("target root mapping disappeared during observation") from error
    except LaunchCorrelationAbsent as error:
        raise CensusError("target launch correlation disappeared during observation") from error
    current = _proc_identity(proc_root, identity.pid, proc_reader, deadline=deadline)
    if current != identity:
        raise CensusError("target PID/starttime/UID changed during observation")
    if _read_cgroup(cgroup_fd, cgroup_device, cgroup_inode, deadline=deadline) != member_pids:
        raise CensusError("cgroup membership changed after map observation")
    if second_root != first_root:
        raise CensusError("target root mapping changed during observation")
    if second_launch != first_launch:
        raise CensusError("target launch correlation changed during observation")
    return CandidateObservation(current, first_payload, second_root, second_launch)


def _member_snapshot(cgroup_fd: int, expected_device: int, expected_inode: int,
                     proc_root: Path, uid: int,
                     proc_reader: ProcReader = _proc_read,
                     *, deadline: Deadline | None = None) -> list[ProcIdentity]:
    members = _read_cgroup(cgroup_fd, expected_device, expected_inode, deadline=deadline)
    snapshot: list[ProcIdentity] = []
    for pid in members:
        identity = _proc_identity(proc_root, pid, proc_reader, deadline=deadline)
        if identity.uid != uid:
            raise CensusError("cgroup member belongs to a foreign UID")
        snapshot.append(identity)
    if [item.pid for item in snapshot] != members:
        raise CensusError("cgroup member inventory changed during identity read")
    final_snapshot = [_proc_identity(proc_root, pid, proc_reader, deadline=deadline) for pid in members]
    if final_snapshot != snapshot:
        raise CensusError("cgroup member PID/starttime/UID changed during identity read")
    if _read_cgroup(cgroup_fd, expected_device, expected_inode, deadline=deadline) != members:
        raise CensusError("cgroup membership changed during identity read")
    return final_snapshot


def _write_cmdline_shape_artifact(
    *,
    event: dict[str, object],
    members: list[ProcIdentity],
    cgroup_fd: int,
    cgroup_device: int,
    cgroup_inode: int,
    proc_root: Path,
    image: ImageIdentity,
    expected_uid: int,
    output_dir_fd: int,
    output_name: str = CMDLINE_SHAPE_FILENAME,
    proc_reader: ProcReader = _proc_read,
    deadline: Deadline | None = None,
) -> dict[str, object]:
    """Collect and exclusively publish structural cmdline refusal evidence."""
    if deadline is not None:
        deadline.check()
    member_pids = [identity.pid for identity in members]
    if member_pids != sorted(member_pids) or len(set(member_pids)) != len(member_pids):
        raise CensusError("cmdline-shape member inventory is not canonical")
    if _read_cgroup(cgroup_fd, cgroup_device, cgroup_inode, deadline=deadline) != member_pids:
        raise CensusError("cgroup membership changed before cmdline-shape collection")
    records: list[dict[str, object]] = []
    for ordinal, identity in enumerate(members):
        if deadline is not None:
            deadline.check()
        before = _proc_identity(proc_root, identity.pid, proc_reader, deadline=deadline)
        if before != identity or before.uid != expected_uid:
            raise CensusError("cmdline-shape member PID/starttime/UID changed before read")
        payload = _read_proc(
            proc_root, identity.pid, "cmdline", MAX_CMDLINE_BYTES,
            proc_reader, deadline,
        )
        shape = _parse_cmdline_shape(payload, image)
        after = _proc_identity(proc_root, identity.pid, proc_reader, deadline=deadline)
        if after != identity:
            raise CensusError("cmdline-shape member PID/starttime/UID changed after read")
        records.append({
            "ordinal": ordinal,
            "pid": identity.pid,
            "starttime": identity.starttime,
            "uid": identity.uid,
            **shape,
        })
    final_members = _member_snapshot(
        cgroup_fd, cgroup_device, cgroup_inode, proc_root, expected_uid,
        proc_reader, deadline=deadline,
    )
    if final_members != members:
        raise CensusError("cmdline-shape member inventory changed during collection")
    result: dict[str, object] = {
        "schema": CMDLINE_SHAPE_SCHEMA,
        "event": CMDLINE_SHAPE_EVENT,
        "status": CMDLINE_SHAPE_STATUS,
        "diagnostic_only": True,
        "runtime": RUNTIME,
        "phase": PHASE,
        "operation_nonce": event["operation_nonce"],
        "case_id": event["case_id"],
        "worldspace_form_id": event["worldspace_form_id"],
        "executable_sha256": event["executable_sha256"],
        "address_library_sha256": event["address_library_sha256"],
        "target_input_sha256": event["target_input_sha256"],
        "cgroup_device": cgroup_device,
        "cgroup_inode": cgroup_inode,
        "member_count": len(records),
        "members": records,
    }
    validate_cmdline_shape_refusal(result)
    payload = (json.dumps(result, separators=(",", ":"), sort_keys=True) + "\n").encode("utf-8")
    if len(payload) > MAX_EVENT_BYTES * 4:
        raise CensusLimitError("cmdline-shape refusal artifact exceeds its byte cap")
    if "/" in output_name or not output_name or output_name in {".", ".."}:
        raise CensusError("unsafe cmdline-shape refusal output name")
    output_info = os.fstat(output_dir_fd)
    if not stat.S_ISDIR(output_info.st_mode):
        raise CensusError("cmdline-shape refusal output descriptor is not a directory")
    sidecar_name = output_name + ".sha256"
    if "/" in sidecar_name or not sidecar_name or len(sidecar_name) > MAX_PATH:
        raise CensusError("unsafe cmdline-shape refusal hash name")
    artifact_hash = hashlib.sha256(payload).hexdigest()
    try:
        fd = os.open(
            output_name,
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
            0o600,
            dir_fd=output_dir_fd,
        )
    except OSError as error:
        raise CensusError("cmdline-shape refusal artifact could not be created exclusively") from error
    try:
        os.fstat(fd)
        offset = 0
        while offset < len(payload):
            if deadline is not None:
                deadline.check()
            count = os.write(fd, payload[offset:])
            if count <= 0:
                raise CensusError("cmdline-shape refusal artifact write failed")
            offset += count
        os.fsync(fd)
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600 or
                info.st_size != len(payload)):
            raise CensusError("cmdline-shape refusal artifact identity changed")
        os.lseek(fd, 0, os.SEEK_SET)
        readback = _safe_read_fd(fd, len(payload), deadline=deadline)
        if readback != payload or hashlib.sha256(readback).hexdigest() != artifact_hash:
            raise CensusError("cmdline-shape refusal artifact readback changed")
        entry = os.stat(output_name, dir_fd=output_dir_fd, follow_symlinks=False)
        if (not stat.S_ISREG(entry.st_mode) or stat.S_IMODE(entry.st_mode) != 0o600 or
                (entry.st_dev, entry.st_ino, entry.st_size) !=
                (info.st_dev, info.st_ino, info.st_size)):
            raise CensusError("cmdline-shape refusal artifact namespace changed")
    finally:
        os.close(fd)
    def reopen_and_write_sidecar() -> None:
        reopen_fd = os.open(
            output_name, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=output_dir_fd
        )
        try:
            reopened = os.fstat(reopen_fd)
            if (not stat.S_ISREG(reopened.st_mode) or stat.S_IMODE(reopened.st_mode) != 0o600 or
                    reopened.st_size != len(payload)):
                raise CensusError("cmdline-shape refusal artifact reopen changed")
            readback = _safe_read_fd(reopen_fd, len(payload), deadline=deadline)
            if readback != payload or hashlib.sha256(readback).hexdigest() != artifact_hash:
                raise CensusError("cmdline-shape refusal artifact reopen readback changed")
        finally:
            os.close(reopen_fd)
        sidecar_fd = os.open(
            sidecar_name,
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
            0o600,
            dir_fd=output_dir_fd,
        )
        try:
            os.fstat(sidecar_fd)
            sidecar_payload = (artifact_hash + "  " + output_name + "\n").encode("ascii")
            offset = 0
            while offset < len(sidecar_payload):
                if deadline is not None:
                    deadline.check()
                count = os.write(sidecar_fd, sidecar_payload[offset:])
                if count <= 0:
                    raise CensusError("cmdline-shape refusal hash sidecar write failed")
                offset += count
            os.fsync(sidecar_fd)
            sidecar_info = os.fstat(sidecar_fd)
            if (not stat.S_ISREG(sidecar_info.st_mode) or stat.S_IMODE(sidecar_info.st_mode) != 0o600 or
                    sidecar_info.st_size != len(sidecar_payload)):
                raise CensusError("cmdline-shape refusal hash sidecar identity changed")
            os.lseek(sidecar_fd, 0, os.SEEK_SET)
            if _safe_read_fd(sidecar_fd, len(sidecar_payload), deadline=deadline) != sidecar_payload:
                raise CensusError("cmdline-shape refusal hash sidecar readback changed")
            sidecar_entry = os.stat(sidecar_name, dir_fd=output_dir_fd, follow_symlinks=False)
            if (sidecar_entry.st_dev, sidecar_entry.st_ino, sidecar_entry.st_size) != (
                    sidecar_info.st_dev, sidecar_info.st_ino, sidecar_info.st_size):
                raise CensusError("cmdline-shape refusal hash sidecar namespace changed")
        finally:
            os.close(sidecar_fd)
    reopen_and_write_sidecar()
    if deadline is not None:
        deadline.check()
    return result


def _empty_argument_classification(indices: list[int], argument_count: int) -> str:
    """Classify positions without removing or normalizing any argv field."""
    if not indices:
        raise CensusError("root-trigger cmdline has no empty argument")
    first = indices[0]
    last = indices[-1]
    if len(indices) == argument_count:
        return "all-empty"
    contiguous = indices == list(range(first, last + 1))
    if contiguous and first == 0:
        return "prefix-empty"
    if contiguous and last == argument_count - 1:
        return "suffix-empty"
    if first == 0 or last == argument_count - 1:
        return "mixed-empty"
    return "interior-empty"


def _trigger_launch_metadata(
    *,
    proc_root: Path,
    identity: ProcIdentity,
    image: ImageIdentity,
    event: dict[str, object],
    expected_release_path: str | None,
    expected_module_path: str | None,
    expected_module_size: int,
    proc_reader: ProcReader,
    deadline: Deadline | None,
) -> dict[str, object]:
    """Read only allowlisted trigger facts; never return raw launch text."""
    shape = _parse_cmdline_shape(
        _read_proc(proc_root, identity.pid, "cmdline", MAX_CMDLINE_BYTES, proc_reader, deadline),
        image,
    )
    if not shape["empty_argument_indices"]:
        raise CensusError("root-trigger cmdline no longer contains an empty argument")
    comm_payload = _read_proc(
        proc_root, identity.pid, "comm", MAX_PROC_READ, proc_reader, deadline,
    )
    try:
        comm = comm_payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("root-trigger comm is not ASCII") from error
    if (not comm.endswith("\n") or comm[:-1] == "" or "\n" in comm[:-1] or
            "\r" in comm or "\x00" in comm):
        raise CensusError("root-trigger comm is malformed")
    cwd = _normalized_path(_proc_link(proc_root, identity.pid, "cwd", deadline=deadline))
    expected_cwd = _normalized_path(str(Path(image.path).parent))
    expected_environment = {
        "GRASS_ORACLE_MODE": "large-ref-merge",
        "GRASS_ORACLE_LARGE_REF_CASE": str(event["case_id"]),
        "GRASS_ORACLE_LARGE_REF_WORLDSPACE": str(event["worldspace_form_id"]),
        "GRASS_ORACLE_LARGE_REF_NONCE": str(event["operation_nonce"]),
        "GRASS_ORACLE_EXE_SHA256": str(event["executable_sha256"]),
        "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256": str(event["address_library_sha256"]),
        "GRASS_ORACLE_TARGET_INPUT_SHA256": str(event["target_input_sha256"]),
        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID": str(event["selected_proton_profile_id"]),
        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256": str(event["selected_proton_profile_sha256"]),
    }
    if expected_release_path is not None:
        expected_environment["GRASS_ORACLE_LARGE_REF_RELEASE_PATH"] = expected_release_path
    if expected_module_path is not None:
        expected_environment["GRASS_ORACLE_EXPECTED_MODULE_PATH"] = expected_module_path
    if expected_module_path is not None:
        expected_environment["GRASS_ORACLE_EXPECTED_MODULE_SIZE"] = str(expected_module_size)
    event_module_size = _integer(
        event["main_module_size"], "event main module size",
        minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    if (event["native_module_relation"] != NATIVE_MODULE_RELATION or
            event["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or
            event["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
            event["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS or
            event_module_size != expected_module_size):
        raise CensusError("native module attestation event does not bind to runner expectation")
    environment = _parse_environ(
        _read_proc(proc_root, identity.pid, "environ", MAX_ENV_BYTES, proc_reader, deadline)
    )
    environment_relation = (
        "expected-fields" if all(environment.get(key) == expected for key, expected in expected_environment.items())
        else "mismatch"
    )
    return {
        "cmdline_shape": {
            "cmdline_byte_length": shape["cmdline_byte_length"],
            "argument_count": shape["argument_count"],
            "empty_argument_indices": shape["empty_argument_indices"],
            "empty_argument_classification": _empty_argument_classification(
                shape["empty_argument_indices"], shape["argument_count"]
            ),
            "argv0_relation": shape["argv0_relation"],
        },
        "comm_relation": "expected-skyrim" if comm[:-1] == "SkyrimSE.exe" else "other",
        "cwd_relation": "staged-parent" if cwd == expected_cwd else "other",
        "environment_relation": environment_relation,
        "ancestry_relation": "not-observed",
        "native_module_relation": NATIVE_MODULE_RELATION,
        "selected_proton_profile_id": event["selected_proton_profile_id"],
        "selected_proton_profile_sha256": event["selected_proton_profile_sha256"],
        "native_mapped_image_status": event["native_mapped_image_status"],
        "launch_correlation": (
            "nonce-bound-metadata" if environment_relation == "expected-fields" else "metadata-mismatch"
        ),
        "executable_provenance": LINUX_IMAGE_PROVENANCE,
        "main_module_size": event_module_size,
    }


def _write_root_trigger_identity_artifact(
    *,
    event: dict[str, object],
    members: list[ProcIdentity],
    trigger_identity: ProcIdentity,
    cgroup_fd: int,
    cgroup_device: int,
    cgroup_inode: int,
    proc_root: Path,
    address: int,
    image: ImageIdentity,
    expected_uid: int,
    output_dir_fd: int,
    output_name: str = ROOT_TRIGGER_FILENAME,
    expected_release_path: str | None = None,
    expected_module_path: str | None = None,
    expected_module_size: int | None = None,
    proc_reader: ProcReader = _proc_read,
    deadline: Deadline | None = None,
) -> dict[str, object]:
    """Publish exact root-trigger identity after stable maps/cgroup checks."""
    if deadline is not None:
        deadline.check()
    if expected_module_size is None:
        expected_module_size = _integer(
            event["main_module_size"], "event main module size",
            minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    member_pids = [identity.pid for identity in members]
    if (member_pids != sorted(member_pids) or len(set(member_pids)) != len(member_pids) or
            trigger_identity not in members):
        raise CensusError("root-trigger member inventory is not canonical")

    def verify_members(label: str) -> None:
        current = _member_snapshot(
            cgroup_fd, cgroup_device, cgroup_inode, proc_root, expected_uid,
            proc_reader, deadline=deadline,
        )
        if current != members:
            raise CensusError(f"root-trigger member identity or membership changed {label}")

    verify_members("before collection")
    before = _proc_identity(proc_root, trigger_identity.pid, proc_reader, deadline=deadline)
    if before != trigger_identity or before.uid != expected_uid:
        raise CensusError("root-trigger member PID/starttime/UID changed before map reads")
    first_payload, first_entries = _proc_maps(
        proc_root, trigger_identity.pid, proc_reader, deadline=deadline,
    )
    first_mapping = _mapping_for_root(first_entries, address)
    second_payload, second_entries = _proc_maps(
        proc_root, trigger_identity.pid, proc_reader, deadline=deadline,
    )
    if first_payload != second_payload:
        raise CensusError("root-trigger maps changed during stable observation")
    second_mapping = _mapping_for_root(second_entries, address)
    if second_mapping != first_mapping:
        raise CensusError("root-trigger mapping changed during stable observation")
    after_maps = _proc_identity(proc_root, trigger_identity.pid, proc_reader, deadline=deadline)
    if after_maps != trigger_identity:
        raise CensusError("root-trigger member PID/starttime/UID changed after map reads")
    verify_members("after map reads")
    first_metadata = _trigger_launch_metadata(
        proc_root=proc_root, identity=trigger_identity, image=image, event=event,
        expected_release_path=expected_release_path,
        expected_module_path=expected_module_path,
        expected_module_size=expected_module_size,
        proc_reader=proc_reader, deadline=deadline,
    )
    second_metadata = _trigger_launch_metadata(
        proc_root=proc_root, identity=trigger_identity, image=image, event=event,
        expected_release_path=expected_release_path,
        expected_module_path=expected_module_path,
        expected_module_size=expected_module_size,
        proc_reader=proc_reader, deadline=deadline,
    )
    if first_metadata != second_metadata:
        raise CensusError("root-trigger launch metadata changed during observation")
    final_identity = _proc_identity(proc_root, trigger_identity.pid, proc_reader, deadline=deadline)
    if final_identity != trigger_identity:
        raise CensusError("root-trigger member PID/starttime/UID changed after metadata")
    verify_members("after metadata")
    ordinal = member_pids.index(trigger_identity.pid)
    result: dict[str, object] = {
        "schema": ROOT_TRIGGER_SCHEMA,
        "event": ROOT_TRIGGER_EVENT,
        "status": ROOT_TRIGGER_STATUS,
        "diagnostic_only": True,
        "runtime": RUNTIME,
        "phase": PHASE,
        "operation_nonce": event["operation_nonce"],
        "case_id": event["case_id"],
        "worldspace_form_id": event["worldspace_form_id"],
        "executable_sha256": event["executable_sha256"],
        "address_library_sha256": event["address_library_sha256"],
        "target_input_sha256": event["target_input_sha256"],
        "selected_proton_profile_id": event["selected_proton_profile_id"],
        "selected_proton_profile_sha256": event["selected_proton_profile_sha256"],
        "native_mapped_image_status": event["native_mapped_image_status"],
        "cgroup_device": cgroup_device,
        "cgroup_inode": cgroup_inode,
        "member_count": len(members),
        "members": [
            {"pid": item.pid, "starttime": item.starttime, "uid": item.uid}
            for item in members
        ],
        "trigger": {
            "ordinal": ordinal,
            "pid": trigger_identity.pid,
            "starttime": trigger_identity.starttime,
            "uid": trigger_identity.uid,
            "root_address": f"0x{address:016X}",
            "root_size": 0x90,
            "mapping_begin": f"0x{first_mapping.begin:016X}",
            "mapping_end": f"0x{first_mapping.end:016X}",
            "mapping_permissions": first_mapping.permissions,
            "mapping_device_major": first_mapping.device_major,
            "mapping_device_minor": first_mapping.device_minor,
            "mapping_inode": first_mapping.inode,
            "root_mapping_attestation": "two-stable-maps-reads",
            **first_metadata,
        },
    }
    validate_root_trigger_identity(result, expected_root=address)
    payload = _write_json(output_dir_fd, output_name, result, deadline=deadline)
    sidecar_name = output_name + ".sha256"
    if "/" in sidecar_name or not sidecar_name or len(sidecar_name) > MAX_PATH:
        raise CensusError("unsafe root-trigger identity hash name")
    _write_bytes(
        output_dir_fd, sidecar_name,
        (hashlib.sha256(payload).hexdigest() + "  " + output_name + "\n").encode("ascii"),
        deadline=deadline,
    )
    if deadline is not None:
        deadline.check()
    return result


def census(*, event: dict[str, object], cgroup_fd: int, cgroup_device: int,
           cgroup_inode: int, proc_root: Path, staged_image: Path,
           staged_image_sha256: str, expected_uid: int, output_dir_fd: int,
           output_name: str = "RootRendezvous.json", runner_pid: int | None = None,
           runner_starttime: int | None = None, clock: Callable[[], float] = time.monotonic,
           timeout_seconds: float = 20.0, interval_seconds: float = 0.05,
           proc_reader: ProcReader = _proc_read,
           expected_release_path: str | None = None,
           expected_module_path: str | None = None,
           expected_module_size: int | None = None,
           deadline: Deadline | None = None) -> dict[str, object]:
    if timeout_seconds <= 0 or timeout_seconds > 20 or interval_seconds <= 0 or interval_seconds > 5:
        raise CensusError("census lifetime is outside its bound")
    if deadline is None:
        deadline = Deadline(clock() + timeout_seconds, clock)
    deadline.check()
    if expected_module_size is None:
        expected_module_size = _integer(
            event["main_module_size"], "event main module size",
            minimum=1, maximum=MAX_ATTESTED_MODULE_SIZE)
    validate_event(event, expected_module_size=expected_module_size)
    _integer(expected_uid, "expected UID", maximum=2**31 - 1)
    image = _image_identity(staged_image, staged_image_sha256, deadline=deadline)
    address = root_address(event)
    samples = 0
    last_members: list[ProcIdentity] = []
    target: tuple[ProcIdentity, MapEntry] | None = None
    accepted_launch: LaunchCorrelation | None = None
    absence_counts: dict[str, int] = {}
    image_observed: list[str] = []
    while True:
        deadline.check()
        samples += 1
        if samples > 1800:
            raise CensusLimitError("census sample count exceeds its cap")
        members = _member_snapshot(
            cgroup_fd, cgroup_device, cgroup_inode, proc_root, expected_uid, proc_reader,
            deadline=deadline,
        )
        member_pids = [item.pid for item in members]
        last_members = members
        candidates: list[CandidateObservation] = []
        for identity in members:
            if runner_pid is not None and identity.pid == runner_pid:
                if runner_starttime is None or identity.starttime != runner_starttime:
                    raise CensusError("runner PID was reused")
                continue
            try:
                observation = _observe_candidate(
                    identity=identity,
                    member_pids=member_pids,
                    cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup_device,
                    cgroup_inode=cgroup_inode,
                    proc_root=proc_root,
                    address=address,
                    image=image,
                    event=event,
                    expected_release_path=expected_release_path,
                    proc_reader=proc_reader,
                    absence_counts=absence_counts,
                    image_observed=image_observed,
                    deadline=deadline,
                )
            except EmptyArgumentRefusal as refusal:
                if not isinstance(refusal, RootTriggerIdentityRefusal):
                    raise CensusError("empty-argument refusal did not identify a root trigger") from refusal
                _write_root_trigger_identity_artifact(
                    event=event,
                    members=members,
                    trigger_identity=refusal.identity,
                    cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup_device,
                    cgroup_inode=cgroup_inode,
                    proc_root=proc_root,
                    address=address,
                    image=image,
                    expected_uid=expected_uid,
                    output_dir_fd=output_dir_fd,
                    expected_release_path=expected_release_path,
                    expected_module_path=expected_module_path,
                    expected_module_size=expected_module_size,
                    proc_reader=proc_reader,
                    deadline=deadline,
                )
                _write_cmdline_shape_artifact(
                    event=event,
                    members=members,
                    cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup_device,
                    cgroup_inode=cgroup_inode,
                    proc_root=proc_root,
                    image=image,
                    expected_uid=expected_uid,
                    output_dir_fd=output_dir_fd,
                    proc_reader=proc_reader,
                    deadline=deadline,
                )
                # Keep the ordinary census refusal and its exit contract. The
                # artifact is supplementary, diagnostic-only evidence and
                # never authorizes release or acknowledgement.
                raise
            if observation is not None:
                candidates.append(observation)
        if len(candidates) > 1:
            raise CensusError("multiple target candidates share the root mapping")
        if len(candidates) == 1:
            candidate = candidates[0]
            accepted_launch = candidate.launch
            final_members = _member_snapshot(
                cgroup_fd, cgroup_device, cgroup_inode, proc_root, expected_uid, proc_reader,
                deadline=deadline,
            )
            if [(item.pid, item.starttime, item.uid) for item in final_members] != [(item.pid, item.starttime, item.uid) for item in members]:
                raise CensusError("complete member inventory changed before acceptance")
            final_identity = _proc_identity(
                proc_root, candidate.identity.pid, proc_reader, deadline=deadline)
            if final_identity != candidate.identity:
                raise CensusError("target identity changed before acceptance")
            final_payload, final_entries = _proc_maps(
                proc_root, candidate.identity.pid, proc_reader, deadline=deadline)
            final_mapping = _mapping_for_root(final_entries, address)
            final_launch = _launch_correlation(
                proc_root=proc_root, identity=final_identity, image=image, event=event,
                expected_release_path=expected_release_path, proc_reader=proc_reader,
                deadline=deadline,
            )
            if (final_payload != candidate.first_maps_payload or
                    final_mapping != candidate.root_mapping or
                    final_launch != candidate.launch):
                raise CensusError("target mapping changed before acceptance")
            target = (final_identity, final_mapping)
            break
        remaining = deadline.remaining()
        time.sleep(min(interval_seconds, remaining))
    if target is None:
        raise CensusError(
            "no unique target mapping observed before timeout "
            f"(absent-root={absence_counts.get('root', 0)}, "
            f"absent-launch={absence_counts.get('launch', 0)}, "
            f"absent-maps={absence_counts.get('maps', 0)}, "
            f"expected-image={image.path}|{os.major(image.device):02x}:"
            f"{os.minor(image.device):02x}|{image.inode}, "
            f"image-observed={image_observed[:32]})"
        )
    assert target is not None
    assert accepted_launch is not None
    members = last_members
    identity, mapping = target
    result: dict[str, object] = {
        "schema": ROOT_CENSUS_SCHEMA,
        "event": "large-ref-root-census",
        "status": "correlated-match",
        "operation_nonce": event["operation_nonce"],
        "root_address": event["root_address"],
        "root_size": event["root_size"],
        "case_id": event["case_id"],
        "worldspace_form_id": event["worldspace_form_id"],
        "staged_image_path": image.path,
        "staged_image_sha256": image.sha256,
        "staged_image_device": image.device,
        "staged_image_inode": image.inode,
        "staged_image_size": image.size,
        "staged_image_mapping": "not-observed",
        "launch_correlation": "nonce-bound-metadata",
        "native_module_relation": NATIVE_MODULE_RELATION,
        "selected_proton_profile_id": event["selected_proton_profile_id"],
        "selected_proton_profile_sha256": event["selected_proton_profile_sha256"],
        "native_mapped_image_status": event["native_mapped_image_status"],
        "main_module_size": expected_module_size,
        "executable_provenance": LINUX_IMAGE_PROVENANCE,
        "member_count": len(members),
        "members": [
            {"pid": item.pid, "starttime": item.starttime, "uid": item.uid}
            for item in members
        ],
        "target": {
            "pid": identity.pid,
            "starttime": identity.starttime,
            "uid": identity.uid,
            "mapping_begin": f"0x{mapping.begin:016X}",
            "mapping_end": f"0x{mapping.end:016X}",
            "permissions": mapping.permissions,
            "device_major": mapping.device_major,
            "device_minor": mapping.device_minor,
            "inode": mapping.inode,
            "path": None,
            "comm": accepted_launch.comm,
            "cwd": accepted_launch.cwd,
            "command_path": accepted_launch.command_path,
        },
        "windows_linux_pid_equivalence": "not-established",
        "sample_count": samples,
    }
    artifact_payload = _write_json(output_dir_fd, output_name, result, deadline=deadline)
    digest_name = output_name + ".sha256"
    if "/" in digest_name or len(digest_name) > MAX_PATH:
        raise CensusError("census artifact hash name is unsafe")
    _write_bytes(
        output_dir_fd,
        digest_name,
        (hashlib.sha256(artifact_payload).hexdigest() + "  " + output_name + "\n").encode("ascii"),
        deadline=deadline,
    )
    deadline.check()
    return result


def _write_json(directory_fd: int, name: str, value: dict[str, object],
                *, deadline: Deadline | None = None) -> bytes:
    if "/" in name or not name or name in {".", ".."}:
        raise CensusError("unsafe output name")
    payload = (json.dumps(value, separators=(",", ":"), sort_keys=True) + "\n").encode("utf-8")
    if len(payload) > MAX_EVENT_BYTES * 4:
        raise CensusLimitError("census artifact exceeds its byte cap")
    if deadline is not None:
        deadline.check()
    info = os.fstat(directory_fd)
    if not stat.S_ISDIR(info.st_mode):
        raise CensusError("output descriptor is not a directory")
    try:
        fd = os.open(name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=directory_fd)
    except OSError as error:
        raise CensusError("census artifact could not be created exclusively") from error
    try:
        offset = 0
        while offset < len(payload):
            if deadline is not None:
                deadline.check()
            count = os.write(fd, payload[offset:])
            if count <= 0:
                raise CensusError("census artifact write failed")
            offset += count
        os.fsync(fd)
        if deadline is not None:
            deadline.check()
        after = os.fstat(fd)
        if not stat.S_ISREG(after.st_mode) or after.st_size != len(payload):
            raise CensusError("census artifact identity changed")
        entry = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
        if (entry.st_dev, entry.st_ino, entry.st_size) != (after.st_dev, after.st_ino, after.st_size):
            raise CensusError("census artifact namespace identity changed")
        return payload
    finally:
        os.close(fd)


def write_release(*, output_dir_fd: int, name: str, nonce: str,
                  deadline: Deadline | None = None) -> None:
    _string(nonce, "operation_nonce", NONCE_RE)
    if name != f"root-release-{nonce}":
        raise CensusError("release name is not bound to the operation nonce")
    _write_bytes(output_dir_fd, name, (nonce + "\n").encode("ascii"), deadline=deadline)


def _write_bytes(directory_fd: int, name: str, payload: bytes,
                 *, deadline: Deadline | None = None) -> None:
    if "/" in name or not name or name in {".", ".."}:
        raise CensusError("unsafe release name")
    info = os.fstat(directory_fd)
    if not stat.S_ISDIR(info.st_mode):
        raise CensusError("release descriptor is not a directory")
    if deadline is not None:
        deadline.check()
    fd = os.open(name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=directory_fd)
    try:
        offset = 0
        while offset < len(payload):
            if deadline is not None:
                deadline.check()
            count = os.write(fd, payload[offset:])
            if count <= 0:
                raise CensusError("release write failed")
            offset += count
        os.fsync(fd)
        if deadline is not None:
            deadline.check()
        written = os.fstat(fd)
        if not stat.S_ISREG(written.st_mode) or written.st_size != len(payload):
            raise CensusError("release identity changed")
        entry = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
        if (entry.st_dev, entry.st_ino, entry.st_size) != (written.st_dev, written.st_ino, written.st_size):
            raise CensusError("release namespace identity changed")
    finally:
        os.close(fd)


def _open_dir(path: str) -> tuple[int, os.stat_result]:
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode):
        os.close(fd)
        raise CensusError("input path is not a directory")
    return fd, info


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--event", help="strict JSON event file")
    parser.add_argument("--event-fd", type=int, help="held strict JSON event descriptor")
    parser.add_argument("--expected-nonce")
    parser.add_argument("--expected-case")
    parser.add_argument("--expected-exe")
    parser.add_argument("--expected-address-library")
    parser.add_argument("--expected-target-input")
    parser.add_argument("--expected-module-path")
    parser.add_argument("--expected-module-size", type=int)
    parser.add_argument("--expected-profile-id")
    parser.add_argument("--expected-profile-sha256")
    parser.add_argument("--expected-release-path")
    parser.add_argument("--cgroup-fd", required=True, type=int)
    parser.add_argument("--cgroup-device", required=True, type=int)
    parser.add_argument("--cgroup-inode", required=True, type=int)
    parser.add_argument("--proc-root", default="/proc")
    parser.add_argument("--staged-image", required=True)
    parser.add_argument("--staged-image-sha256", required=True)
    parser.add_argument("--uid", required=True, type=int)
    parser.add_argument("--output-dir-fd", required=True, type=int)
    parser.add_argument("--output-name", default="RootRendezvous.json")
    parser.add_argument("--runner-pid", type=int)
    parser.add_argument("--runner-starttime", type=int)
    parser.add_argument("--release-dir-fd", type=int)
    parser.add_argument("--release-name")
    parser.add_argument("--deadline-monotonic", type=float)
    parser.add_argument("--ack-only", action="store_true")
    parser.add_argument("--ack-name", default="RootReleaseAck.json")
    parser.add_argument("--prefix-fd", type=int)
    parser.add_argument("--prefix-device", type=int)
    parser.add_argument("--prefix-inode", type=int)
    parser.add_argument("--capture-dir-fd", type=int)
    parser.add_argument("--capture-device", type=int)
    parser.add_argument("--capture-inode", type=int)
    parser.add_argument("--event-name", default="RootRendezvousEvent.json")
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    try:
        now = time.monotonic()
        if args.deadline_monotonic is None:
            deadline = Deadline(now + 20.0)
        elif (not math.isfinite(args.deadline_monotonic) or
              args.deadline_monotonic <= now or
              args.deadline_monotonic > now + 20.0):
            raise CensusError("operation deadline is outside its bound")
        else:
            deadline = Deadline(args.deadline_monotonic)
        if args.prefix_fd is not None:
            required = (
                args.prefix_device, args.prefix_inode, args.capture_dir_fd,
                args.capture_device, args.capture_inode,
            )
            if any(value is None for value in required):
                raise CensusError("prefix/capture descriptor attestation is incomplete")
            capture_info = os.fstat(args.capture_dir_fd)
            if (not stat.S_ISDIR(capture_info.st_mode) or
                    capture_info.st_dev != args.capture_device or
                    capture_info.st_ino != args.capture_inode):
                raise CensusError("capture descriptor identity changed")
            event = _extract_rendezvous(
                args.prefix_fd, args.prefix_device, args.prefix_inode,
                deadline=deadline)
            validate_event(
                event, expected_nonce=args.expected_nonce,
                expected_case=args.expected_case, expected_exe=args.expected_exe,
                expected_address_library=args.expected_address_library,
                expected_target_input=args.expected_target_input,
                expected_module_size=args.expected_module_size,
                expected_profile_id=args.expected_profile_id,
                expected_profile_sha256=args.expected_profile_sha256,
            )
            if args.ack_only:
                event, acknowledgement = _extract_release_ack(
                    args.prefix_fd, args.prefix_device, args.prefix_inode,
                    deadline=deadline)
                validate_event(
                    event, expected_nonce=args.expected_nonce,
                    expected_case=args.expected_case, expected_exe=args.expected_exe,
                    expected_address_library=args.expected_address_library,
                    expected_target_input=args.expected_target_input,
                    expected_module_size=args.expected_module_size,
                    expected_profile_id=args.expected_profile_id,
                    expected_profile_sha256=args.expected_profile_sha256)
                validate_release_ack(
                    acknowledgement, event=event,
                    expected_nonce=args.expected_nonce,
                    expected_case=args.expected_case,
                    expected_exe=args.expected_exe,
                    expected_address_library=args.expected_address_library,
                    expected_target_input=args.expected_target_input,
                    expected_module_size=args.expected_module_size,
                    expected_profile_id=args.expected_profile_id,
                    expected_profile_sha256=args.expected_profile_sha256)
                deadline.check()
                _write_event_artifact(
                    args.capture_dir_fd, args.ack_name, acknowledgement,
                    deadline=deadline)
                return 0
            _write_event_artifact(
                args.capture_dir_fd, args.event_name, event, deadline=deadline)
            result = census(
                event=event, cgroup_fd=args.cgroup_fd,
                cgroup_device=args.cgroup_device, cgroup_inode=args.cgroup_inode,
                proc_root=Path(args.proc_root), staged_image=Path(args.staged_image),
                staged_image_sha256=args.staged_image_sha256, expected_uid=args.uid,
                output_dir_fd=args.capture_dir_fd, output_name=args.output_name,
                runner_pid=args.runner_pid, runner_starttime=args.runner_starttime,
                expected_release_path=args.expected_release_path,
                expected_module_path=args.expected_module_path,
                expected_module_size=args.expected_module_size,
                deadline=deadline,
            )
            if args.release_dir_fd is None or args.release_name is None:
                raise CensusError("release descriptor/name are required")
            deadline.check()
            write_release(output_dir_fd=args.release_dir_fd, name=args.release_name,
                          nonce=str(result["operation_nonce"]), deadline=deadline)
            return 0
        if (args.event is None) == (args.event_fd is None):
            raise CensusError("exactly one event path or held event descriptor is required")
        if args.event_fd is not None:
            os.lseek(args.event_fd, 0, os.SEEK_SET)
            payload = _safe_read_fd(args.event_fd, MAX_EVENT_BYTES, deadline=deadline)
        else:
            payload = _read_path_secure(Path(args.event), MAX_EVENT_BYTES, deadline=deadline)
        event = parse_event_bytes(
            payload,
            expected_nonce=args.expected_nonce,
            expected_case=args.expected_case,
            expected_exe=args.expected_exe,
            expected_address_library=args.expected_address_library,
            expected_target_input=args.expected_target_input,
            expected_module_size=args.expected_module_size,
            expected_profile_id=args.expected_profile_id,
            expected_profile_sha256=args.expected_profile_sha256,
        )
        deadline.check()
        result = census(
            event=event, cgroup_fd=args.cgroup_fd,
            cgroup_device=args.cgroup_device, cgroup_inode=args.cgroup_inode,
            proc_root=Path(args.proc_root), staged_image=Path(args.staged_image),
            staged_image_sha256=args.staged_image_sha256, expected_uid=args.uid,
            output_dir_fd=args.output_dir_fd, output_name=args.output_name,
            runner_pid=args.runner_pid, runner_starttime=args.runner_starttime,
            expected_release_path=args.expected_release_path,
            expected_module_path=args.expected_module_path,
            expected_module_size=args.expected_module_size,
            deadline=deadline,
        )
        if args.release_dir_fd is not None or args.release_name is not None:
            if args.release_dir_fd is None or args.release_name is None:
                raise CensusError("release descriptor/name must be supplied together")
            deadline.check()
            write_release(output_dir_fd=args.release_dir_fd, name=args.release_name,
                          nonce=str(result["operation_nonce"]), deadline=deadline)
    except NoEvent:
        return 1
    except (CensusError, OSError, ValueError) as error:
        print(f"large-reference root census refused: {error}", file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
