#!/usr/bin/env python3
"""Run a bounded, metadata-only census of an isolated Skyrim process.

This diagnostic deliberately has no process-memory or code-window reader.  It
verifies the exact hashed overlay image and records only kernel
ownership relations for matching processes.  Private output is published with
the same held-directory, create-new transaction as the loaded-window observer.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import re
import sys
import time
from collections import deque
from dataclasses import dataclass
from pathlib import Path
from typing import Iterator

import capture_process_window as capture


MAX_PROC_ENTRIES = 8192
MAX_PROCESS_NODES = 4096
MAX_THREAD_NODES = 8192
MAX_PROCESS_DEPTH = 64
MAX_PARENT_DEPTH = 64
MAX_CGROUP_BYTES = 64 * 1024
MAX_ENVIRON_BYTES = 128 * 1024
MAX_CHILD_BYTES = 64 * 1024
MAX_SAMPLES = 900
MAX_WAIT_SECONDS = 90.0
MAX_OUTPUT_BYTES = 64 * 1024
MAX_SAMPLE_PROCESS_OBSERVATIONS = 16 * 1024
MAX_SAMPLE_THREAD_OBSERVATIONS = 16 * 1024
MAX_SAMPLE_CHILD_OBSERVATIONS = 16 * 1024
MAX_SAMPLE_MAP_BYTES = 16 * 1024 * 1024
MAX_SAMPLE_MAP_ENTRIES = 64 * 1024
MAX_SAMPLE_METADATA_BYTES = 32 * 1024 * 1024
READ_CHUNK = 64 * 1024
UINT64_MAX = (1 << 64) - 1
STAT_FIELD_CAP = 4096
PROC_STAT_RE = re.compile(r"^[^\x00\n]*\n?$", re.DOTALL)


class CensusError(ValueError):
    """The bounded ownership census cannot make a safe diagnostic result."""


class CensusLimitError(CensusError):
    """A sample exceeded an aggregate bound and is inconclusive."""


@dataclass(frozen=True)
class ProcRecord:
    pid: int
    uid: int
    starttime: int
    parent_pid: int
    process_group: int
    session: int


@dataclass(frozen=True)
class CgroupMembership:
    values: tuple[tuple[str, str], ...]

    @property
    def digest(self) -> str:
        encoded = json.dumps(self.values, separators=(",", ":"), ensure_ascii=True)
        return hashlib.sha256(encoded.encode("ascii")).hexdigest()


@dataclass(frozen=True)
class Relation:
    descendant: bool
    process_group_match: bool
    session_match: bool
    cgroup_same: bool
    cgroup_nested: bool
    parent_chain_depth: int
    parent_chain_reparented: bool
    parent_chain: tuple[tuple[int, int], ...]


@dataclass(frozen=True)
class Match:
    record: ProcRecord
    base: int
    mapping_count: int
    relation: Relation
    cgroup_digest: str


@dataclass
class ScanCounters:
    samples: int = 0
    samples_with_matches: int = 0
    exact_image_observations: int = 0
    exact_prefix_observations: int = 0
    candidate_observations: int = 0
    churn: int = 0
    capped: bool = False


@dataclass
class SampleBudget:
    deadline: float
    process_observations: int = 0
    thread_observations: int = 0
    child_observations: int = 0
    map_bytes: int = 0
    map_entries: int = 0
    metadata_bytes: int = 0

    def check_deadline(self) -> None:
        if time.monotonic() >= self.deadline:
            raise CensusLimitError("census sample deadline exceeded")

    def consume(self, field: str, amount: int, limit: int) -> None:
        if amount < 0:
            raise CensusLimitError("census budget amount is invalid")
        self.check_deadline()
        current = getattr(self, field)
        updated = current + amount
        if updated > limit:
            raise CensusLimitError(f"census sample {field} exceeds its bounded cap")
        setattr(self, field, updated)

    def remaining(self, field: str, limit: int) -> int:
        self.check_deadline()
        current = getattr(self, field)
        if current < 0 or current >= limit:
            raise CensusLimitError(f"census sample {field} has no remaining budget")
        return limit - current


def _proc_path(proc_root: Path, pid: int, suffix: str = "") -> Path:
    if pid <= 0 or pid > 1_000_000_000:
        raise CensusError("process PID is outside the bounded range")
    return proc_root / str(pid) / suffix


def parse_proc_stat(text: str, pid: int, uid: int) -> ProcRecord:
    if not isinstance(text, str) or len(text) > STAT_FIELD_CAP or not PROC_STAT_RE.match(text):
        raise CensusError("process stat is malformed or exceeds the cap")
    close = text.rfind(")")
    if close < 0 or close + 2 >= len(text):
        raise CensusError("process stat has no complete comm field")
    fields = text[close + 2 :].strip().split()
    if len(fields) <= 19:
        raise CensusError("process stat is truncated")
    try:
        parent_pid = int(fields[1], 10)
        process_group = int(fields[2], 10)
        session = int(fields[3], 10)
        starttime = int(fields[19], 10)
    except ValueError as error:
        raise CensusError("process stat has malformed numeric fields") from error
    if (
        pid <= 0
        or uid < 0
        or parent_pid < 0
        or process_group < 0
        or session < 0
        or starttime < 0
    ):
        raise CensusError("process stat contains an invalid identity")
    return ProcRecord(pid, uid, starttime, parent_pid, process_group, session)


def parse_cgroup(text: str) -> CgroupMembership:
    if not isinstance(text, str) or len(text) > MAX_CGROUP_BYTES:
        raise CensusError("process cgroup data exceeds the bounded cap")
    values: dict[str, str] = {}
    lines = text.splitlines()
    if not lines:
        raise CensusError("process cgroup data is empty")
    for line in lines:
        parts = line.split(":")
        if len(parts) != 3:
            raise CensusError("process cgroup line is malformed")
        controllers, _, path = parts
        if not path.startswith("/") or "\x00" in path:
            raise CensusError("process cgroup path is malformed")
        if controllers in values:
            raise CensusError("process cgroup contains duplicate controllers")
        values[controllers] = path
    return CgroupMembership(tuple(sorted(values.items())))


def cgroup_relation(
    root: CgroupMembership, candidate: CgroupMembership
) -> tuple[bool, bool]:
    root_values = dict(root.values)
    candidate_values = dict(candidate.values)
    if root_values == candidate_values:
        return True, True
    nested = bool(root_values) and set(root_values).issubset(candidate_values)
    if nested:
        for key, root_path in root_values.items():
            candidate_path = candidate_values[key]
            prefix = root_path.rstrip("/")
            if candidate_path != root_path and not candidate_path.startswith(prefix + "/"):
                nested = False
                break
    return False, nested


def parse_environment(payload: bytes) -> dict[str, str]:
    if not isinstance(payload, bytes) or len(payload) > MAX_ENVIRON_BYTES:
        raise CensusError("process environment exceeds the bounded cap")
    values: dict[str, str] = {}
    for field in payload.split(b"\0"):
        if not field:
            continue
        if b"=" not in field:
            raise CensusError("process environment has a malformed field")
        key, value = field.split(b"=", 1)
        try:
            key_text = key.decode("ascii")
            value_text = value.decode("utf-8")
        except UnicodeDecodeError as error:
            raise CensusError("process environment is not text") from error
        if not key_text or key_text in values:
            raise CensusError("process environment has duplicate keys")
        values[key_text] = value_text
    return values


def environment_matches(payload: bytes, prefix: Path) -> bool:
    values = parse_environment(payload)
    required = {
        "STEAM_COMPAT_DATA_PATH": prefix,
        "WINEPREFIX": prefix / "pfx",
    }
    for key, expected in required.items():
        value = values.get(key)
        if value is None:
            raise CensusError(f"process environment lacks {key}")
        try:
            actual = Path(value).resolve(strict=True)
        except OSError as error:
            raise CensusError(f"process environment {key} is not canonical") from error
        if actual != expected:
            return False
    return True


def _read_bounded(
    path: Path,
    limit: int,
    budget: SampleBudget | None = None,
    kind: str = "metadata",
) -> bytes:
    """Read at most limit+1 bytes, charging every byte before decoding."""
    if limit < 0:
        raise CensusError("bounded read limit is invalid")
    chunks: list[bytes] = []
    total = 0
    try:
        with path.open("rb") as stream:
            while total <= limit:
                if budget is not None:
                    budget.check_deadline()
                request_size = min(READ_CHUNK, limit + 1 - total)
                if budget is not None:
                    request_size = min(
                        request_size,
                        budget.remaining("metadata_bytes", MAX_SAMPLE_METADATA_BYTES),
                    )
                    if kind == "maps":
                        request_size = min(
                            request_size,
                            budget.remaining("map_bytes", MAX_SAMPLE_MAP_BYTES),
                        )
                if request_size <= 0:
                    raise CensusLimitError(f"census sample {kind} has no read budget")
                chunk = stream.read(request_size)
                if not chunk:
                    break
                if len(chunk) > request_size:
                    raise CensusError(f"{kind} returned an oversized read")
                total += len(chunk)
                if budget is not None:
                    budget.consume("metadata_bytes", len(chunk), MAX_SAMPLE_METADATA_BYTES)
                    if kind == "maps":
                        budget.consume("map_bytes", len(chunk), MAX_SAMPLE_MAP_BYTES)
                if total > limit:
                    raise CensusError(f"{kind} exceeds its bounded per-process cap")
                chunks.append(chunk)
    except OSError as error:
        raise CensusError(f"{kind} disappeared") from error
    return b"".join(chunks)


def _iter_numeric_pids(
    proc_root: Path,
    limit: int = MAX_PROC_ENTRIES,
    budget: SampleBudget | None = None,
):
    count = 0
    try:
        with os.scandir(proc_root) as entries:
            for entry in entries:
                if budget is not None:
                    budget.check_deadline()
                if not entry.name.isdigit():
                    continue
                pid = int(entry.name, 10)
                if pid <= 0:
                    raise CensusError("proc root contains an invalid numeric PID")
                count += 1
                if count > limit:
                    raise CensusLimitError("process count exceeds the bounded cap")
                yield pid
    except OSError as error:
        raise CensusError("proc root cannot be enumerated") from error


def enumerate_numeric_pids(proc_root: Path, limit: int = MAX_PROC_ENTRIES) -> list[int]:
    """Compatibility wrapper; the live scanner consumes the iterator directly."""
    try:
        numeric = sorted(_iter_numeric_pids(proc_root, limit))
    except OSError as error:
        raise CensusError("proc root cannot be enumerated") from error
    return numeric


def _read_record(
    proc_root: Path, pid: int, budget: SampleBudget | None = None
) -> ProcRecord:
    if budget is not None:
        budget.consume("process_observations", 1, MAX_SAMPLE_PROCESS_OBSERVATIONS)
    try:
        directory_stat = os.stat(_proc_path(proc_root, pid))
    except OSError as error:
        raise CensusError("process identity disappeared") from error
    if directory_stat.st_uid < 0:
        raise CensusError("process UID is invalid")
    try:
        text = _read_bounded(
            _proc_path(proc_root, pid, "stat"), STAT_FIELD_CAP, budget
        ).decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("process stat is not ASCII") from error
    return parse_proc_stat(text, pid, directory_stat.st_uid)


def _count_map_entries(payload: bytes, budget: SampleBudget | None) -> int:
    count = 0
    line_has_bytes = False
    for index, value in enumerate(payload):
        if budget is not None and (index & 0xFFF) == 0:
            budget.check_deadline()
        if value == 0x0A:
            count += 1
            if budget is not None:
                budget.consume("map_entries", 1, MAX_SAMPLE_MAP_ENTRIES)
            elif count > MAX_SAMPLE_MAP_ENTRIES:
                raise CensusError("process map entry count exceeds the bounded cap")
            line_has_bytes = False
        else:
            line_has_bytes = True
    if line_has_bytes:
        count += 1
        if budget is not None:
            budget.consume("map_entries", 1, MAX_SAMPLE_MAP_ENTRIES)
        elif count > MAX_SAMPLE_MAP_ENTRIES:
            raise CensusError("process map entry count exceeds the bounded cap")
    return count


def _count_child_tokens(payload: bytes, budget: SampleBudget | None) -> int:
    count = 0
    in_token = False
    for index, value in enumerate(payload):
        if budget is not None and (index & 0xFFF) == 0:
            budget.check_deadline()
        is_space = value in b" \t\r\n\v\f"
        if is_space:
            in_token = False
        elif not in_token:
            count += 1
            if budget is not None:
                budget.consume("child_observations", 1, MAX_SAMPLE_CHILD_OBSERVATIONS)
            elif count > MAX_SAMPLE_CHILD_OBSERVATIONS:
                raise CensusError("process child count exceeds the bounded cap")
            in_token = True
    return count


def _iter_child_tokens(payload: bytes) -> Iterator[bytes]:
    start: int | None = None
    for index, value in enumerate(payload):
        if value in b" \t\r\n\v\f":
            if start is not None:
                yield payload[start:index]
                start = None
        elif start is None:
            start = index
    if start is not None:
        yield payload[start:]


def _read_maps(
    proc_root: Path, pid: int, budget: SampleBudget | None = None
) -> list[capture.MapEntry]:
    try:
        payload = _read_bounded(
            _proc_path(proc_root, pid, "maps"), capture.MAX_MAP_BYTES, budget, "maps"
        )
        line_count = _count_map_entries(payload, budget)
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("process maps are not ASCII") from error
    try:
        return capture.parse_maps(text, reject_deleted=False)
    except capture.ObservationError as error:
        raise CensusError("process maps are malformed or changed") from error


def _read_environment(
    proc_root: Path, pid: int, budget: SampleBudget | None = None
) -> bytes:
    return _read_bounded(
        _proc_path(proc_root, pid, "environ"), MAX_ENVIRON_BYTES, budget, "environment"
    )


def _read_cgroup(
    proc_root: Path, pid: int, budget: SampleBudget | None = None
) -> CgroupMembership:
    try:
        text = _read_bounded(
            _proc_path(proc_root, pid, "cgroup"), MAX_CGROUP_BYTES, budget, "cgroup"
        ).decode("ascii")
    except UnicodeDecodeError as error:
        raise CensusError("process cgroup data is not ASCII") from error
    return parse_cgroup(text)


def _task_ids(
    proc_root: Path,
    pid: int,
    budget: SampleBudget | None = None,
    remaining_capacity: int = MAX_THREAD_NODES,
) -> list[int]:
    if remaining_capacity <= 0:
        raise CensusLimitError("process task capacity is exhausted")
    remaining_capacity = min(remaining_capacity, MAX_THREAD_NODES)
    task_root = _proc_path(proc_root, pid, "task")
    tids: list[int] = []
    try:
        with os.scandir(task_root) as entries:
            for entry in entries:
                if budget is not None:
                    budget.check_deadline()
                if not entry.name.isdigit():
                    continue
                tid = int(entry.name, 10)
                if tid <= 0:
                    raise CensusError("process task ID is invalid")
                if len(tids) >= remaining_capacity:
                    raise CensusLimitError("process task capacity is exhausted")
                if budget is not None:
                    budget.consume("thread_observations", 1, MAX_SAMPLE_THREAD_OBSERVATIONS)
                tids.append(tid)
    except OSError as error:
        raise CensusError("process task list disappeared") from error
    if not tids or len(tids) > MAX_THREAD_NODES:
        raise CensusError("process task count exceeds the bounded cap")
    return sorted(tids)


def _thread_children(
    proc_root: Path,
    pid: int,
    tid: int,
    budget: SampleBudget | None = None,
    known: set[int] | None = None,
    remaining_capacity: int = MAX_PROCESS_NODES,
) -> Iterator[int]:
    if remaining_capacity <= 0:
        raise CensusLimitError("process child capacity is exhausted")
    try:
        payload = _read_bounded(
            _proc_path(proc_root, pid, f"task/{tid}/children"),
            MAX_CHILD_BYTES,
            budget,
            "thread children",
        )
    except OSError as error:
        raise CensusError("process thread children disappeared") from error
    try:
        _count_child_tokens(payload, budget)
    except capture.ObservationError as error:
        raise CensusError("process thread children are malformed") from error
    remaining = remaining_capacity
    pending: set[int] = set()
    for token in _iter_child_tokens(payload):
        try:
            child_text = token.decode("ascii")
        except UnicodeDecodeError as error:
            raise CensusError("process thread children are not ASCII") from error
        if not child_text.isdigit() or int(child_text) <= 0:
            raise CensusError("process thread children are malformed")
        child = int(child_text)
        if (known is not None and child in known) or child in pending:
            continue
        if remaining <= 0:
            raise CensusLimitError("process child capacity is exhausted")
        remaining -= 1
        pending.add(child)
        yield child


def descendants(
    proc_root: Path,
    root: ProcRecord,
    expected_uid: int,
    budget: SampleBudget | None = None,
) -> set[int]:
    queue: deque[tuple[int, int]] = deque([(root.pid, 0)])
    seen: set[int] = set()
    queued: set[int] = {root.pid}
    thread_count = 0
    while queue:
        if budget is not None:
            budget.check_deadline()
        pid, depth = queue.popleft()
        if pid in seen:
            continue
        if len(seen) >= MAX_PROCESS_NODES:
            raise CensusLimitError("process descendant count exceeds the bounded cap")
        try:
            current = _read_record(proc_root, pid, budget)
        except CensusLimitError:
            raise
        except CensusError:
            if pid == root.pid:
                raise
            continue
        if current.uid != expected_uid:
            raise CensusError("process descendant belongs to another user")
        if pid == root.pid and current != root:
            raise CensusError("launcher identity changed during census")
        seen.add(pid)
        remaining_thread_capacity = MAX_THREAD_NODES - thread_count
        tids = _task_ids(proc_root, pid, budget, remaining_thread_capacity)
        thread_count += len(tids)
        for tid in tids:
            remaining_capacity = MAX_PROCESS_NODES - len(queued)
            if remaining_capacity <= 0:
                raise CensusLimitError("process descendant queue capacity is exhausted")
            for child in _thread_children(
                proc_root,
                pid,
                tid,
                budget,
                queued,
                remaining_capacity,
            ):
                if depth >= MAX_PROCESS_DEPTH:
                    raise CensusLimitError("process descendant depth exceeds the bounded cap")
                queued.add(child)
                queue.append((child, depth + 1))
    if root.pid not in seen:
        raise CensusError("launcher disappeared during census")
    return seen


def parent_chain(
    proc_root: Path,
    record: ProcRecord,
    expected_root: ProcRecord,
    budget: SampleBudget | None = None,
) -> tuple[int, bool, tuple[tuple[int, int], ...]]:
    current = record
    seen: set[int] = set()
    depth = 0
    reparented = False
    chain: list[tuple[int, int]] = []
    while current.parent_pid > 0 and current.parent_pid not in seen and depth < MAX_PARENT_DEPTH:
        seen.add(current.pid)
        if current.parent_pid == expected_root.pid:
            try:
                root_record = _read_record(proc_root, expected_root.pid, budget)
            except CensusLimitError:
                raise
            except CensusError:
                reparented = True
            else:
                if root_record != expected_root:
                    raise CensusError("launcher identity changed in parent chain")
                chain.append((root_record.pid, root_record.starttime))
            return depth + 1, reparented, tuple(chain)
        try:
            parent = _read_record(proc_root, current.parent_pid, budget)
        except CensusLimitError:
            raise
        except CensusError:
            reparented = True
            return depth + 1, reparented, tuple(chain)
        chain.append((parent.pid, parent.starttime))
        current = parent
        depth += 1
    if current.parent_pid != expected_root.pid:
        reparented = True
    if depth >= MAX_PARENT_DEPTH:
        raise CensusError("parent chain exceeds the bounded cap")
    return depth, reparented, tuple(chain)


def _map_matches_image(
    entries: list[capture.MapEntry],
    image: Path,
    image_identity: capture.FileIdentity,
    target_rva: int,
    budget: SampleBudget | None = None,
) -> tuple[int, int] | None:
    image_maps: list[capture.MapEntry] = []
    for entry in entries:
        if budget is not None:
            budget.check_deadline()
        if entry.path.endswith(" (deleted)"):
            continue
        try:
            mapped_path = Path(entry.path).resolve(strict=True) if entry.path else None
        except OSError:
            mapped_path = None
        if mapped_path != image:
            continue
        if (
            entry.device_major != image_identity.device_major
            or entry.device_minor != image_identity.device_minor
            or entry.inode != image_identity.inode
        ):
            continue
        image_maps.append(entry)
    base_maps = [entry for entry in image_maps if entry.offset == 0]
    if len(base_maps) != 1:
        return None
    base = base_maps[0].begin
    if base > UINT64_MAX - target_rva:
        return None
    target = base + target_rva
    if target < base:
        return None
    for entry in image_maps:
        if budget is not None:
            budget.check_deadline()
        if entry.begin <= target < entry.end:
            return base, len(image_maps)
    return None


def _scan_sample(
    proc_root: Path,
    root: ProcRecord,
    prefix: Path,
    image: Path,
    image_identity: capture.FileIdentity,
    target_rva: int,
    counters: ScanCounters,
    budget: SampleBudget,
) -> list[Match]:
    descendants_set = descendants(proc_root, root, root.uid, budget)
    root_cgroup = _read_cgroup(proc_root, root.pid, budget)
    matches: list[Match] = []
    for pid in _iter_numeric_pids(proc_root, budget=budget):
        try:
            record = _read_record(proc_root, pid, budget)
            if record.uid != root.uid:
                continue
            maps = _read_maps(proc_root, pid, budget)
            image_match = _map_matches_image(
                maps, image, image_identity, target_rva, budget
            )
            if image_match is None:
                continue
            counters.exact_image_observations += 1
            if not environment_matches(_read_environment(proc_root, pid, budget), prefix):
                continue
            counters.exact_prefix_observations += 1
            cgroup = _read_cgroup(proc_root, pid, budget)
            same_cgroup, nested_cgroup = cgroup_relation(root_cgroup, cgroup)
            depth, reparented, chain = parent_chain(proc_root, record, root, budget)
            # Do not combine maps/environment/relation from a recycled PID.
            candidate_again = _read_record(proc_root, pid, budget)
            if candidate_again != record:
                raise CensusError("candidate identity changed during sample")
            relation = Relation(
                pid in descendants_set,
                record.process_group == root.process_group,
                record.session == root.session,
                same_cgroup,
                nested_cgroup,
                depth,
                reparented,
                chain,
            )
            matches.append(Match(record, image_match[0], image_match[1], relation, cgroup.digest))
            counters.candidate_observations += 1
        except CensusLimitError:
            raise
        except CensusError:
            counters.churn += 1
    matches.sort(key=lambda match: (match.record.pid, match.record.starttime))
    return matches


def _identity_tuple(match: Match) -> tuple[object, ...]:
    relation = match.relation
    return (
        match.record.pid,
        match.record.uid,
        match.record.starttime,
        match.base,
        match.mapping_count,
        relation,
        match.cgroup_digest,
    )


def _advance_stability(
    previous: Match | None, stable_count: int, current: Match | None
) -> tuple[Match | None, int]:
    """Advance only across consecutive complete matching observations."""
    if current is None:
        return None, 0
    if previous is not None and _identity_tuple(previous) == _identity_tuple(current):
        return current, stable_count + 1
    return current, 1


def _publish_metadata(
    private_root: Path,
    capture_directory: Path,
    metadata_file: Path,
    value: dict[str, object],
) -> dict[str, object]:
    payload = json.dumps(value, sort_keys=True, separators=(",", ":")).encode("utf-8")
    if len(payload) > MAX_OUTPUT_BYTES:
        raise CensusError("ownership metadata exceeds the bounded output cap")
    private, capture_dir, metadata = capture.verify_capture_root(
        private_root, capture_directory, metadata_file, "ProcessOwnership.json"
    )
    handles = capture.open_capture_directories(
        private, capture_dir, metadata, "ProcessOwnership.json"
    )
    fd = -1
    created = False
    try:
        handles.validate()
        fd = capture._secure_open_new(handles.capture_fd, "ProcessOwnership.json")
        created = True
        capture._write_fd(fd, payload)
        os.fsync(fd)
        capture._validate_output_fd(fd, payload, "ownership metadata")
        handles.validate()
        handles.fsync()
        os.close(fd)
        fd = -1
        return value
    except BaseException:
        if fd >= 0:
            try:
                os.close(fd)
            except OSError:
                pass
        if created:
            try:
                os.unlink("ProcessOwnership.json", dir_fd=handles.capture_fd)
                handles.fsync()
            except OSError:
                pass
        raise
    finally:
        handles.close()


def _result_value(
    status: str,
    target_rva: int,
    counters: ScanCounters,
    sample_count: int,
    first: Match | None,
    last: Match | None,
    first_sample: int | None,
    last_sample: int | None,
    relation_stable: bool,
    image_identity: capture.FileIdentity,
    image_digest: str,
) -> dict[str, object]:
    relation = first.relation if first is not None else None
    value: dict[str, object] = {
        "schema": 1,
        "event": "process-ownership-census",
        "status": status,
        "target_rva": target_rva,
        "sample_count": sample_count,
        "samples_with_exact_matches": counters.samples_with_matches,
        "exact_image_observations": counters.exact_image_observations,
        "exact_prefix_observations": counters.exact_prefix_observations,
        "candidate_observations": counters.candidate_observations,
        "churn_count": counters.churn,
        "scan_capped": counters.capped,
        "relations_stable": relation_stable,
        "image_device_major": image_identity.device_major,
        "image_device_minor": image_identity.device_minor,
        "image_inode": image_identity.inode,
        "image_size": image_identity.size,
        "image_sha256": image_digest,
        "first_sample": first_sample,
        "last_sample": last_sample,
    }
    if first is not None and last is not None:
        value.update(
            {
                "candidate_pid": first.record.pid,
                "candidate_starttime": first.record.starttime,
                "last_candidate_pid": last.record.pid,
                "last_candidate_starttime": last.record.starttime,
                "image_base": first.base,
                "image_mapping_count": first.mapping_count,
                "descendant": relation.descendant,
                "process_group_match": relation.process_group_match,
                "session_match": relation.session_match,
                "cgroup_same": relation.cgroup_same,
                "cgroup_nested": relation.cgroup_nested,
                "parent_chain_depth": relation.parent_chain_depth,
                "parent_chain_reparented": relation.parent_chain_reparented,
                "parent_chain": [
                    {"pid": pid, "starttime": starttime}
                    for pid, starttime in relation.parent_chain
                ],
                "cgroup_digest": first.cgroup_digest,
            }
        )
    return value


def census(
    launcher_pid: int,
    launcher_uid: int,
    launcher_starttime: int,
    overlay_root: str | Path,
    image_path: str | Path,
    expected_image_sha256: str,
    target_rva: int,
    private_root: str | Path,
    capture_directory: str | Path,
    metadata_file: str | Path,
    prefix_root: str | Path,
    wait_seconds: float = 90.0,
    sample_interval: float = 0.1,
    proc_root: str | Path = "/proc",
    hold_pidfd: bool = True,
) -> dict[str, object]:
    if launcher_pid <= 0 or launcher_uid < 0 or launcher_starttime < 0:
        raise CensusError("launcher identity binding is malformed")
    if target_rva <= 0 or target_rva > capture.UINT32_MAX:
        raise CensusError("target RVA is outside uint32")
    if not math.isfinite(wait_seconds) or wait_seconds <= 0 or wait_seconds > MAX_WAIT_SECONDS:
        raise CensusError("census wait exceeds the bounded cap")
    if not math.isfinite(sample_interval) or sample_interval <= 0 or sample_interval > 1.0:
        raise CensusError("census interval exceeds the bounded cap")
    if (
        not isinstance(expected_image_sha256, str)
        or len(expected_image_sha256) != 64
        or any(character not in "0123456789abcdef" for character in expected_image_sha256)
    ):
        raise CensusError("image digest is malformed")
    proc_root_path = Path(proc_root).resolve(strict=True)
    if not proc_root_path.is_dir() or proc_root_path.is_symlink():
        raise CensusError("proc root is not a real directory")
    root = _read_record(proc_root_path, launcher_pid)
    if root.uid != launcher_uid or root.starttime != launcher_starttime:
        raise CensusError("launcher identity does not match the runner binding")
    root_pidfd: int | None = None
    if hold_pidfd:
        root_pidfd = capture._open_pidfd(launcher_pid)
    try:
        root_again = _read_record(proc_root_path, launcher_pid)
        if root_again != root:
            raise CensusError("launcher identity changed before census")
        overlay = capture.canonical_path(overlay_root)
        if not overlay.is_dir():
            raise CensusError("overlay root is not canonical")
        prefix = capture.canonical_path(prefix_root)
        if not prefix.is_dir() or not (prefix / "pfx").is_dir():
            raise CensusError("prefix root or pfx is not canonical")
        image_fd, image, image_identity, image_bytes = capture._open_verified_image(
            Path(image_path), overlay, expected_image_sha256
        )
    except BaseException:
        capture._close_pidfd_fd(root_pidfd)
        raise
    try:
        pe = capture.parse_pe_image(image_bytes)
        if target_rva >= pe.image_size:
            raise CensusError("target RVA is outside the PE image")
        deadline = time.monotonic() + wait_seconds
        counters = ScanCounters()
        first: Match | None = None
        last: Match | None = None
        first_sample: int | None = None
        last_sample: int | None = None
        previous: Match | None = None
        stable_count = 0
        status = "no-exact-match"
        sample_number = 0
        while sample_number < MAX_SAMPLES and time.monotonic() < deadline:
            current_root = _read_record(proc_root_path, launcher_pid)
            if current_root != root:
                raise CensusError("launcher identity changed during census")
            budget = SampleBudget(deadline)
            counters.samples += 1
            matches = _scan_sample(
                proc_root_path,
                root,
                prefix,
                image,
                image_identity,
                target_rva,
                counters,
                budget,
            )
            # The launcher identity must cover the complete sample, not only
            # the initial descendant walk.
            if _read_record(proc_root_path, launcher_pid, budget) != root:
                raise CensusError("launcher identity changed after sample")
            if matches:
                counters.samples_with_matches += 1
            if len(matches) > 1:
                status = "multiple-exact-matches"
                if first is None:
                    first = matches[0]
                    first_sample = sample_number
                last = matches[-1]
                last_sample = sample_number
                break
            if matches:
                current = matches[0]
                if first is None:
                    first = current
                    first_sample = sample_number
                last = current
                last_sample = sample_number
                previous, stable_count = _advance_stability(previous, stable_count, current)
                if stable_count >= 2:
                    status = "exact-match-stable"
                    break
            else:
                # A match separated by a complete zero-match sample is not a
                # consecutive stable observation.
                previous, stable_count = _advance_stability(previous, stable_count, None)
            sample_number += 1
            if time.monotonic() >= deadline:
                break
            time.sleep(sample_interval)
        else:
            if sample_number >= MAX_SAMPLES:
                counters.capped = True
        if counters.samples == 0:
            raise CensusLimitError("census ended before a complete sample")
        if counters.capped:
            status = "inconclusive-capped"
        elif status == "no-exact-match" and first is not None:
            status = "unstable-exact-match"
        relation_stable = status == "exact-match-stable"
        value = _result_value(
            status,
            target_rva,
            counters,
            counters.samples,
            first,
            last,
            first_sample,
            last_sample,
            relation_stable,
            image_identity,
            expected_image_sha256,
        )
        capture._revalidate_image(image_fd, image, image_identity, expected_image_sha256)
        return _publish_metadata(
            Path(private_root),
            Path(capture_directory),
            Path(metadata_file),
            value,
        )
    finally:
        os.close(image_fd)
        capture._close_pidfd_fd(root_pidfd)


def _public_result(value: dict[str, object]) -> dict[str, object]:
    allowed = (
        "schema", "event", "status", "target_rva", "sample_count",
        "exact_image_observations", "exact_prefix_observations",
        "candidate_observations", "churn_count", "scan_capped",
        "relations_stable", "descendant", "process_group_match",
        "session_match", "cgroup_same", "cgroup_nested", "parent_chain_depth",
        "parent_chain_reparented",
    )
    return {key: value[key] for key in allowed if key in value}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--launcher-pid", type=int, required=True)
    parser.add_argument("--launcher-uid", type=int, required=True)
    parser.add_argument("--launcher-starttime", type=int, required=True)
    parser.add_argument("--overlay-root", type=Path, required=True)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--expected-image-sha256", required=True)
    parser.add_argument("--target-rva", type=lambda value: int(value, 0), required=True)
    parser.add_argument("--private-root", type=Path, required=True)
    parser.add_argument("--capture-directory", type=Path, required=True)
    parser.add_argument("--metadata-file", type=Path, required=True)
    parser.add_argument("--prefix-root", type=Path, required=True)
    parser.add_argument("--wait-seconds", type=float, default=90.0)
    parser.add_argument("--sample-interval", type=float, default=0.1)
    parser.add_argument("--proc-root", type=Path, default=Path("/proc"))
    args = parser.parse_args(argv)
    try:
        value = census(
            args.launcher_pid,
            args.launcher_uid,
            args.launcher_starttime,
            args.overlay_root,
            args.image,
            args.expected_image_sha256,
            args.target_rva,
            args.private_root,
            args.capture_directory,
            args.metadata_file,
            args.prefix_root,
            args.wait_seconds,
            args.sample_interval,
            args.proc_root,
        )
    except (OSError, CensusError, ValueError) as error:
        print(f"process ownership census failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(_public_result(value), sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
