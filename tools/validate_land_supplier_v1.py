#!/usr/bin/env python3
"""Check a LAND supplier trace without promoting it to compiler policy.

This verifies capture consistency. A supplied log alone does not authenticate
its producer; keep it with the isolated runner's input and outcome manifests.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import zlib

CONTRACT = "ogc-land-supplier-v1"
IMAGE_SHA256 = "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
MAX_LOG_BYTES = 16 * 1024 * 1024
MAX_EVENTS = 8192
CASES = {"-44,37": (0x18DF, -44, 37), "-43,36": (0x18FD, -43, 36)}
STOCK_PLUGINS = ("Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm")
CODE_WINDOWS = {
    0x2A7960: (0xFC, "de1bbcda937df1d52db8da5d4a14f301f483d6a93010d2e1be44a2b753b1beaf"),
    0x2A7A70: (0xFFF, "d750c696f2895a43914ca80eca7ee29358db9899afc91f5b1568e7e0aa2d43ad"),
    0x1C8190: (0x199, "99a0e70594f60f8db507d8bff5f5fe17eb71a3c2b269d627c72c8d38c1688a80"),
    0x1C8640: (0x219, "e8186a397a6b7af0af669b777ddb846585a0b943173f9fb9b16cdd8e544a7fcf"),
}
READ_SITES = {0x2A7CC1, 0x2A7D86, 0x2A7E5F, 0x2A7EEF, 0x2A7F42, 0x2A874B, 0x2A87F1, 0x2A88F5}
RESOLVER_PIN = {
    "address_library_id": 20460,
    "address_library_sha256": "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452",
    "address_library_hash_authority": "external-runner-full-file-validation",
    "rva": "0x00306A50", "size": 629,
    "expected_sha256": "cd1d3acd60e6ea6fcd5dfe975e54a2772417a497edd7fe6580c45620603b03f6",
    "actual_sha256": "cd1d3acd60e6ea6fcd5dfe975e54a2772417a497edd7fe6580c45620603b03f6",
    "match": True,
}


class CaptureError(ValueError):
    pass


def require(condition, message):
    if not condition:
        raise CaptureError(message)


def integer(value, name):
    require(type(value) is int and value >= 0, f"invalid {name}")
    return value


def hex_integer(value, name):
    require(isinstance(value, str) and re.fullmatch(r"(?:0x)?[0-9a-fA-F]{8,16}", value), f"invalid {name}")
    return int(value, 16)


def digest(value):
    return isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate JSON key: {key}")
        result[key] = value
    return result


def parse_log(raw: bytes):
    require(len(raw) <= MAX_LOG_BYTES, "log exceeds byte limit")
    events = []
    for number, line in enumerate(raw.decode("utf-8", errors="strict").splitlines(), 1):
        if '"land-supplier-' not in line:
            continue
        start = line.find("{")
        require(start >= 0, f"malformed event at line {number}")
        try:
            event = json.loads(line[start:], object_pairs_hook=unique_object)
        except (json.JSONDecodeError, CaptureError) as error:
            raise CaptureError(f"line {number}: {error}") from error
        require(isinstance(event, dict), f"event is not an object at line {number}")
        require(len(events) < MAX_EVENTS, "event count limit")
        events.append(event)
    require(events, "no supplier events")
    return events


def validate_resolver(events, cell_id, x, y):
    for event in (events[0], events[-1]):
        pin = event.get("cell_resolver_pin")
        require(isinstance(pin, dict) and pin == RESOLVER_PIN and pin.get("match") is True,
                "missing or incompatible coordinate resolver pin")
    outcome = events[-1].get("cell_resolver")
    require(isinstance(outcome, dict), "missing coordinate resolver outcome")
    attempted, invoked = outcome.get("attempted"), outcome.get("invoked")
    require(type(attempted) is bool and type(invoked) is bool and attempted == invoked,
            "inconsistent coordinate resolver invocation")
    require(outcome.get("trigger") == "typed-global-cell-lookup-null", "unexpected coordinate resolver trigger")
    world = hex_integer(outcome.get("world_pointer"), "resolver world pointer")
    tes = hex_integer(outcome.get("tes_pointer"), "resolver TES pointer")
    result = outcome.get("returned_cell")
    if not attempted:
        require(world == 0 and tes == 0 and result is None, "unused coordinate resolver has an outcome")
        return outcome
    require(world != 0 and tes != 0 and isinstance(result, dict), "incomplete coordinate resolver result")
    require(result.get("lookup_kind") == "typed-cell" and integer(result.get("observed_at_tick"), "resolver tick") > 0,
            "invalid coordinate resolver diagnostic")
    for key in ("predicate_result", "form_id_readable", "form_id_matches", "coordinate_pointer_readable",
                "coordinates_readable", "coordinates_match", "world_pointer_readable",
                "world_form_id_readable", "world_form_id_matches"):
        require(result.get(key) is True, f"coordinate resolver target refused: {key}")
    pointer = hex_integer(result.get("candidate_pointer"), "resolved CELL pointer")
    require(pointer != 0 and hex_integer(result.get("coordinate_pointer"), "resolved coordinates pointer") != 0,
            "null resolved CELL or coordinates")
    require(hex_integer(result.get("form_id"), "resolved CELL ID") == cell_id and result.get("x") == x and result.get("y") == y,
            "coordinate resolver returned wrong CELL")
    require(hex_integer(result.get("world_pointer"), "resolved world pointer") == world
            and hex_integer(result.get("world_form_id"), "resolved world ID") == 0x3C,
            "coordinate resolver returned wrong world")
    require(integer(result.get("cell_flags"), "resolved CELL flags") <= 0xFFFF
            and integer(result.get("cell_state"), "resolved CELL state") <= 0xFF, "invalid resolved CELL state")
    snapshots = [e.get("cell") for e in events if e.get("event") == "land-supplier-snapshot-v1"
                 and e.get("reason") in ("pre-visit", "attached")]
    require(snapshots and all(isinstance(cell, dict)
            and hex_integer(cell.get("pointer"), "snapshot CELL pointer") == pointer
            and hex_integer(cell.get("form_id"), "snapshot CELL ID") == cell_id for cell in snapshots),
            "coordinate resolver differs from visited CELL")
    return outcome


def validate_events(events, case):
    require(case in CASES, "unsupported target case")
    cell_id, x, y = CASES[case]
    require(events[0].get("event") == "land-supplier-start-v1", "missing initial start event")
    require(events[-1].get("event") == "land-supplier-terminal-v1", "missing final terminal event")
    run_id = events[0].get("run_id")
    require(isinstance(run_id, str) and run_id, "missing run identity")
    for ordinal, event in enumerate(events, 1):
        require(integer(event.get("ordinal"), "ordinal") == ordinal, "missing, reordered or duplicate ordinal")
        require(event.get("schema") == 1 and event.get("mode") == "land-supplier-v1" and event.get("contract") == CONTRACT, "wrong capture contract")
        require(event.get("run_id") == run_id, "mixed run identities")
        target = event.get("target", {})
        require(hex_integer(target.get("worldspace_form_id"), "worldspace ID") == 0x3C and hex_integer(target.get("cell_form_id"), "CELL ID") == cell_id and target.get("x") == x and target.get("y") == y, "mixed or unexpected target")
    start = events[0]
    require(start.get("original_image_sha256") == IMAGE_SHA256 and start.get("runtime_version") == "1.6.1170.0", "wrong runtime identity")
    require([p.get("name") for p in start.get("plugins", [])] == list(STOCK_PLUGINS), "unexpected ordered plugins")
    windows = start.get("code_windows", [])
    require(len(windows) == len(CODE_WINDOWS), "missing code windows")
    seen_windows = set()
    for window in windows:
        rva = hex_integer(window.get("rva"), "code RVA")
        require(rva in CODE_WINDOWS and rva not in seen_windows, "unexpected or duplicate code window")
        seen_windows.add(rva)
        size, expected = CODE_WINDOWS[rva]
        require(window.get("size") == size and window.get("expected_sha256") == expected and window.get("actual_sha256") == expected, "loaded code mismatch")

    counters = {f"{kind}_{phase}": 0 for kind in ("reader", "seek", "read") for phase in ("entries", "returns")}
    counters["successful_reads"] = 0
    readers, operations, stacks, seen_ids = {}, {}, {}, set()
    suppliers = []
    snapshots = 0
    for event in events[1:-1]:
        name = event.get("event")
        if name == "land-supplier-snapshot-v1":
            snapshots += 1
            continue
        require(name in ("land-supplier-reader-v1", "land-supplier-seek-v1", "land-supplier-read-v1"), "unexpected event")
        kind = name.split("-")[2]
        phase = event.get("phase")
        require(phase in ("entry", "return"), "invalid phase")
        entry_id = integer(event.get("entry_id"), "entry ID")
        thread = integer(event.get("thread_id"), "thread ID")
        stack = stacks.setdefault(thread, [])
        counters[f"{kind}_{'entries' if phase == 'entry' else 'returns'}"] += 1
        if kind == "reader":
            if phase == "entry":
                require(entry_id not in readers, "duplicate reader ID")
                land = event.get("land", {})
                require(hex_integer(land.get("pointer"), "LAND pointer") != 0, "null LAND")
                readers[entry_id] = {"entry": event, "seeks": [], "reads": [], "returned": False}
                stack.append(entry_id)
            else:
                require(stack and stack[-1] == entry_id and not readers[entry_id]["returned"], "unpaired or out-of-order reader return")
                require(not any(key[1] == entry_id for key in operations), "reader returned with open operations")
                require(type(event.get("result")) is bool, "reader result must be boolean")
                reader = readers[entry_id]
                require(event.get("land", {}).get("pointer") == reader["entry"]["land"]["pointer"], "LAND pointer changed within reader")
                reader["returned"] = True
                reader["result"] = event["result"]
                stack.pop()
            continue
        require(stack and stack[-1] == entry_id, "operation outside its reader/thread")
        operation_id = integer(event.get(f"{kind}_id"), f"{kind} ID")
        require(isinstance(event.get("file"), dict) and hex_integer(event["file"].get("pointer"), "file pointer") != 0, "missing file snapshot")
        key = kind, entry_id, operation_id
        if phase == "entry":
            require(key not in seen_ids, "duplicate operation ID")
            seen_ids.add(key)
            operations[key] = event
            if kind == "read":
                require(hex_integer(event.get("callsite_rva"), "read callsite") in READ_SITES, "unknown read callsite")
                require(integer(event.get("requested_size"), "read size") <= 2 * 1024 * 1024, "oversized read")
            else:
                integer(event.get("requested_offset"), "seek offset")
        else:
            require(key in operations, "unpaired operation return")
            before = operations.pop(key)
            require(before["thread_id"] == thread, "operation returned on a different thread")
            require(type(event.get("result")) is bool, "operation result must be boolean")
            require(event.get("file", {}).get("pointer") == before.get("file", {}).get("pointer"), "file pointer changed within operation")
            fields = ("requested_size", "subrecord_tag", "callsite_rva") if kind == "read" else ("requested_offset",)
            require(all(event.get(field) == before.get(field) for field in fields), "operation arguments changed")
            if kind == "read":
                # ReadData changes chunk_offset, but not the selected header or
                # subrecord identity. Refuse a mutable-reader attribution race.
                stable_fields = ("current_form", "file_offset", "form_offset", "chunk_id", "chunk_size", "normalized_parent_pointer", "normalized_parent_name")
                require(all(before["file"].get(field) == event["file"].get(field) for field in stable_fields), "file/record metadata changed during payload copy")
                if event["result"]:
                    requested = before["requested_size"]
                    chunk = integer(before["file"].get("chunk_size"), "chunk size")
                    truncated = 0 < requested < chunk
                    copied = requested - 1 if truncated else chunk
                    require(copied <= 2 * 1024 * 1024, "oversized copied payload")
                    require(event.get("copied_size") == copied and event.get("output_size") == (requested if truncated else copied) and event.get("truncated") is truncated, "wrong ReadData copy accounting")
                    require(digest(event.get("payload_sha256")), "successful read lacks payload digest")
                    counters["successful_reads"] += 1
                    require(readers[entry_id]["seeks"], "payload read precedes a successful seek")
                    seek = readers[entry_id]["seeks"][-1]
                    require(event["file"].get("pointer") == seek["file"].get("pointer") and event["file"].get("current_form", {}).get("runtime_form_id") == seek["file"].get("current_form", {}).get("runtime_form_id"), "payload read differs from selected file/record")
                    readers[entry_id]["reads"].append(dict(event, file=before["file"], selected_seek_id=seek["seek_id"]))
                else:
                    require(event.get("payload_sha256") in (None, ""), "failed read claims a payload digest")
            elif event["result"]:
                readers[entry_id]["seeks"].append(event)
    require(not operations and all(not stack for stack in stacks.values()), "incomplete operation pairs")
    require(readers and all(reader["returned"] for reader in readers.values()), "missing completed readers")
    for entry_id, reader in readers.items():
        for seek in reader["seeks"]:
            file = seek["file"]
            current = file.get("current_form", {})
            require(current.get("type") == "LAND", "selected record is not LAND")
            source = file.get("normalized_parent_name")
            require(source in STOCK_PLUGINS, "selected file is outside captured load order")
            reads = [read for read in reader["reads"] if read["selected_seek_id"] == seek["seek_id"] and read["copied_size"] > 0]
            if reads:
                suppliers.append({"entry_id": entry_id, "land_form_id": reader["entry"]["land"]["form_id"], "source_file": source, "selected_runtime_form_id": current.get("runtime_form_id"), "requested_seek_offset": seek["requested_offset"], "reader_result": reader["result"], "successful_reads": [{"tag": read["subrecord_tag"], "requested_size": read["requested_size"], "copied_size": read["copied_size"], "chunk_size": read["file"]["chunk_size"], "form_offset": read["file"].get("form_offset"), "truncated": read["truncated"], "sha256": read["payload_sha256"]} for read in reads]})
    terminal = events[-1]
    require(terminal.get("status") == "complete", f"probe did not complete: {terminal.get('reason')}")
    validate_resolver(events, cell_id, x, y)
    require(terminal.get("overflow") is False and terminal.get("logging_failure") is False and terminal.get("observation_failure") is False and terminal.get("active_target_readers") == 0, "incomplete capture state")
    for name, count in counters.items():
        require(terminal.get(name) == count, f"terminal counter mismatch: {name}")
    require(suppliers, "no selected LAND record has successful payload-read evidence")
    require(snapshots, "no object snapshots")
    return {"schema": 1, "contract": CONTRACT, "validation": "capture-consistency-only", "case": case, "run_id": run_id, "counters": counters, "suppliers": suppliers, "limitations": ["The log does not authenticate its producer; retain runner manifests.", "Earlier metadata admission, ONAM and save-map decisions are not traced.", "Successful subrecord reads do not establish native grass output or general supplier precedence."]}


def read_record(path, offset, expected_tag):
    """Read one bounded serialized record, including a complete zlib stream."""
    with path.open("rb") as stream:
        stream.seek(offset)
        header = stream.read(24)
        require(len(header) == 24 and header[:4] == expected_tag, "wrong or truncated physical record header")
        size, flags, form_id = struct.unpack_from("<III", header, 4)
        require(size <= 2 * 1024 * 1024, "physical record exceeds bound")
        serialized = stream.read(size)
        require(len(serialized) == size, "truncated physical record")
    payload = serialized
    if flags & 0x40000:
        require(len(payload) >= 4, "compressed record lacks size")
        expected_size = struct.unpack_from("<I", payload)[0]
        require(expected_size <= 2 * 1024 * 1024, "decompressed record exceeds bound")
        decoder = zlib.decompressobj()
        try:
            payload = decoder.decompress(payload[4:], expected_size + 1)
        except zlib.error as error:
            raise CaptureError(f"invalid compressed record: {error}") from error
        require(len(payload) == expected_size and decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail, "compressed record length or stream mismatch")
    return header, payload, form_id


def chunks(payload):
    result = {}
    offset, extended = 0, None
    while offset < len(payload):
        require(offset + 6 <= len(payload), "truncated subrecord header")
        tag, size = struct.unpack_from("<4sH", payload, offset)
        start = offset
        offset += 6
        if tag == b"XXXX":
            require(extended is None and size == 4 and offset + 4 <= len(payload), "invalid XXXX extension")
            extended = struct.unpack_from("<I", payload, offset)[0]
            offset += 4
            continue
        if extended is not None:
            size, extended = extended, None
        require(offset + size <= len(payload), "truncated subrecord data")
        result[start] = (tag.decode("ascii"), payload[offset:offset + size])
        offset += size
    require(extended is None, "dangling XXXX extension")
    return result


def bind_payloads(summary, game_root):
    """Join exact decompressed subrecord offsets and copied bytes to disk."""
    contexts, records = {}, {}
    for supplier in summary["suppliers"]:
        name = supplier["source_file"]
        path = game_root / "Data" / name
        if name not in contexts:
            _, payload, _ = read_record(path, 0, b"TES4")
            masters = []
            for tag, data in chunks(payload).values():
                if tag == "MAST":
                    require(data.endswith(b"\0"), "unterminated master name")
                    master = data[:-1].decode("utf-8")
                    require(master in STOCK_PLUGINS, "unexpected source master")
                    masters.append(master)
            require(len(set(masters)) == len(masters), "duplicate source master")
            contexts[name] = masters + [name]
        offset = supplier["requested_seek_offset"]
        key = name, offset
        if key not in records:
            header, payload, raw_id = read_record(path, offset, b"LAND")
            records[key] = header, payload, raw_id, chunks(payload)
        header, payload, raw_id, subrecords = records[key]
        context = contexts[name]
        require(raw_id >> 24 < len(context), "invalid source FormID master index")
        runtime_id = (STOCK_PLUGINS.index(context[raw_id >> 24]) << 24) | (raw_id & 0xFFFFFF)
        require(hex_integer(supplier["selected_runtime_form_id"], "selected runtime ID") == runtime_id, "selected ID differs from physical record")
        for read in supplier["successful_reads"]:
            form_offset = integer(read["form_offset"], "subrecord offset")
            require(form_offset in subrecords, "captured subrecord offset is absent")
            tag, data = subrecords[form_offset]
            require(read["tag"] == tag and read["chunk_size"] == len(data), "captured subrecord header differs from disk")
            copied = read["copied_size"]
            require(copied <= len(data) and hashlib.sha256(data[:copied]).hexdigest() == read["sha256"], "copied payload bytes differ from disk")
        supplier["physical_record"] = {"source_file": name, "header_offset": offset, "raw_form_id": f"0x{raw_id:08X}", "header_sha256": hashlib.sha256(header).hexdigest(), "decompressed_payload_sha256": hashlib.sha256(payload).hexdigest(), "matching_subrecord_reads": len(supplier["successful_reads"])}
    summary["validation"] = "capture-consistency-and-physical-payload-match"
    return summary


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--case", required=True, choices=CASES)
    parser.add_argument("--game-root", type=Path, help="also bind copied bytes to original stock plugin records")
    args = parser.parse_args(argv)
    try:
        require(args.log.stat().st_size <= MAX_LOG_BYTES, "log exceeds byte limit")
        raw = args.log.read_bytes()
        result = validate_events(parse_log(raw), args.case)
        if args.game_root:
            bind_payloads(result, args.game_root)
        result["log_sha256"] = hashlib.sha256(raw).hexdigest()
        print(json.dumps(result, indent=2))
        return 0
    except (OSError, UnicodeError, CaptureError, KeyError, TypeError) as error:
        print(json.dumps({"status": "refused", "reason": str(error)}))
        return 2


if __name__ == "__main__":
    sys.exit(main())
