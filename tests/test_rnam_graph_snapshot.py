from __future__ import annotations

import copy
from contextlib import ExitStack
import importlib.util
import os
import pathlib
import struct
import tempfile
import unittest
from types import SimpleNamespace
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("rnam_graph_snapshot", ROOT / "tools" / "rnam_graph_snapshot.py")
assert SPEC is not None and SPEC.loader is not None
GRAPH = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GRAPH)


class RnamGraphSnapshotTests(unittest.TestCase):
    def fixture(self, order: str = "order-a") -> GRAPH.GraphFixture:
        return GRAPH.GraphFixture(order)

    def _invoke_graph_recovery(
        self,
        *,
        lease: dict[str, object] | None = None,
        current_lease: dict[str, object] | None = None,
        lease_present: bool = True,
        receipt_present: bool = False,
        work_error: Exception | None = None,
        target_path: str | None = None,
        work_identity: tuple[int, int] = (701, 702),
        target_identity: tuple[int, int] = (301, 302),
        reader_identity: tuple[int, int] = (401, 402),
        proc_starttime: int = 9898,
        proc_uid: int | None = None,
        executable: pathlib.Path = pathlib.Path("/fixture-exe"),
        members: list[int] | None = None,
        states: list[dict[str, int]] | None = None,
        cgroup_write_error: Exception | None = None,
        current_info: object | None = None,
        receipt_mutated: bool = False,
    ) -> tuple[int, mock.Mock, list[tuple[str, bytes]]]:
        """Call the production recovery entry point against a fully mocked target."""
        fixture = self.fixture()
        nonce = "n" * 24
        target = "ogc-rnam-freeze-target-20260824T180000Z-000123.service"
        reader = "ogc-rnam-freeze-reader-20260824T180000Z-000124.service"
        exact_target_path = GRAPH.TRANSPORT.expected_cgroup_path(target)
        exact_reader_path = GRAPH.TRANSPORT.expected_cgroup_path(reader)
        target_path = exact_target_path if target_path is None else target_path
        script = pathlib.Path("/fixture-script")
        target_pid = 4242
        target_start = 9898
        uid = os.getuid() if proc_uid is None else proc_uid
        args = SimpleNamespace(
            nonce=nonce,
            executable=str(executable),
            executable_sha256="a" * 64,
            fixture_script=str(script),
            fixture_sha256="b" * 64,
            work_device=work_identity[0],
            work_inode=work_identity[1],
        )
        metadata = {"pid": target_pid, "starttime": target_start, "root_address": fixture.root_address, "case_id": "fixture-order-a", "worldspace_form_id": "00037EDF"}
        baseline_lease = GRAPH._graph_lease(metadata, args, target, reader, exact_target_path, 301, 302, exact_reader_path, 401, 402)
        baseline_lease["target_uid"] = uid
        baseline_lease["target_executable"] = str(executable)
        if lease is None:
            lease = baseline_lease
        if current_lease is None:
            current_lease = lease
        lease_bytes = GRAPH._json_frame(lease)
        current_bytes = GRAPH._json_frame(current_lease)
        info = SimpleNamespace(st_dev=work_identity[0], st_ino=work_identity[1], st_size=len(lease_bytes))
        if current_info is None:
            current_info = info
        receipt_holder: dict[str, object] = {}
        writes: list[tuple[str, bytes]] = []
        write_mock = mock.Mock()

        def write_exclusive(_fd: int, name: str, payload: bytes, **_kwargs: object) -> tuple[int, int, int]:
            writes.append((name, payload))
            write_mock(name, payload)
            if name == GRAPH.GRAPH_RECOVERY_NAME:
                receipt_holder["record"] = GRAPH.TRANSPORT.parse_private_json(payload)
            return (work_identity[0], 703, len(payload))

        read_counts = {GRAPH.TRANSPORT.LEASE_NAME: 0}

        def entry_exists(_fd: int, name: str) -> bool:
            if name == GRAPH.GRAPH_RECOVERY_NAME:
                return receipt_present or any(written_name == GRAPH.GRAPH_RECOVERY_NAME for written_name, _payload in writes)
            return lease_present

        def read_json(_fd: int, name: str, _maximum: int = GRAPH.TRANSPORT.MAX_JSON) -> tuple[dict[str, object], object, bytes]:
            if name == GRAPH.TRANSPORT.LEASE_NAME:
                read_counts[name] += 1
                if read_counts[name] == 1:
                    return dict(lease), info, lease_bytes
                return dict(current_lease), current_info, current_bytes
            if name == GRAPH.GRAPH_RECOVERY_NAME and "record" in receipt_holder:
                payload = GRAPH._json_frame(receipt_holder["record"])
                record = dict(receipt_holder["record"])
                if receipt_mutated:
                    record["action"] = "refused"
                    payload = GRAPH._json_frame(record)
                return record, SimpleNamespace(st_dev=work_identity[0], st_ino=703, st_size=len(payload)), payload
            raise AssertionError(f"unexpected attested read {name}")

        cgroup_write = mock.Mock(side_effect=cgroup_write_error)
        state_values = list(states or [{"freeze": 0, "frozen": 0, "populated": 1}, {"freeze": 0, "frozen": 0, "populated": 1}])
        state_mock = mock.Mock(side_effect=lambda _fd: state_values.pop(0) if state_values else {"freeze": 0, "frozen": 0, "populated": 1})
        member_mock = mock.Mock(return_value=[target_pid] if members is None else members)
        env = {
            "OGC_RNAM_TARGET_UNIT": target,
            "OGC_RNAM_READER_UNIT": reader,
            "OGC_RNAM_SCENARIO": "success",
            "OGC_RNAM_NONCE": nonce,
            "OGC_RNAM_WORK_DIR": "/tmp/ogc-graph-recovery-test",
            "OGC_RNAM_WORK_DEVICE": str(work_identity[0]),
            "OGC_RNAM_WORK_INODE": str(work_identity[1]),
            "OGC_RNAM_TARGET_CGROUP": target_path,
            "OGC_RNAM_TARGET_DEVICE": "301",
            "OGC_RNAM_TARGET_INODE": "302",
            "OGC_RNAM_TARGET_PID": str(target_pid),
            "OGC_RNAM_TARGET_STARTTIME": str(target_start),
        }
        with ExitStack() as stack:
            stack.enter_context(mock.patch.dict(os.environ, env, clear=True))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "open_attested_dir", side_effect=work_error or (lambda *_args: 10)))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "entry_exists", side_effect=entry_exists))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "read_private_json_attested", side_effect=read_json))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "write_exclusive", side_effect=write_exclusive))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "show", return_value=exact_target_path))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "cgroup_open", side_effect=[11, 12]))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "cgroup_identity", side_effect=[target_identity, reader_identity]))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "proc_starttime", return_value=proc_starttime))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "proc_uid", return_value=uid))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "cgroup_members", member_mock))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "proc_exe", return_value=executable))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "sha256_file", side_effect=["a" * 64, "b" * 64]))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "cgroup_state", state_mock))
            stack.enter_context(mock.patch.object(GRAPH.TRANSPORT, "cgroup_write", cgroup_write))
            stack.enter_context(mock.patch.object(GRAPH.os, "close"))
            status = GRAPH.graph_recovery_main_from_env()
        return status, cgroup_write, writes

    def test_pinned_layout_and_noncontiguous_graph_decode(self) -> None:
        fixture = self.fixture()
        sections = fixture.sections
        self.assertEqual(GRAPH.COMMONLIB_LAYOUT["large_ref_root_size"], 0x90)
        self.assertEqual(GRAPH.COMMONLIB_LAYOUT["map_header_size"], 0x30)
        self.assertEqual(len(sections), 11)
        self.assertEqual(next(section for section in sections if section.name == "root").size, 0x90)
        addresses = [section.remote_address for section in sections]
        self.assertGreater(len(set(addresses)), 1)
        decoded = GRAPH.decode_graph_image(fixture.root_address, sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(decoded["maps"]["full"]["iteration"][0]["cell"], [-20, -20])
        self.assertEqual(decoded["maps"]["full"]["iteration"][0]["form_ids"], [1, 13])
        self.assertEqual(decoded["maps"]["reverse"]["iteration"][-1]["form_id"], 1)
        self.assertEqual(decoded["semantic"]["event"], "large-ref-merge-capture")
        self.assertEqual(decoded["semantic"]["status"], "ready")
        GRAPH.summarize_semantic(decoded["maps"], case_id="fixture-order-a")

    def test_order_fixtures_change_raw_order_and_keep_content_set(self) -> None:
        first = self.fixture("order-a")
        second = self.fixture("order-b")
        first_decoded = GRAPH.decode_graph_image(first.root_address, first.sections, sentinel_address=first.sentinel_address)
        second_decoded = GRAPH.decode_graph_image(second.root_address, second.sections, sentinel_address=second.sentinel_address)
        first_summary = GRAPH.summarize_semantic(first_decoded["maps"], case_id="fixture-order-a")
        second_summary = GRAPH.summarize_semantic(second_decoded["maps"], case_id="fixture-order-b")
        self.assertNotEqual(first_summary["iteration_sha256"], second_summary["iteration_sha256"])
        self.assertEqual(first_summary["canonical_content_sha256"], second_summary["canonical_content_sha256"])
        self.assertEqual(
            sorted((item["cell"], item["form_ids"]) for item in first_decoded["maps"]["full"]["iteration"]),
            sorted((item["cell"], item["form_ids"]) for item in second_decoded["maps"]["full"]["iteration"]),
        )
        self.assertEqual(
            sorted((item["form_id"], item["containing_cell"]) for item in first_decoded["maps"]["reverse"]["iteration"]),
            sorted((item["form_id"], item["containing_cell"]) for item in second_decoded["maps"]["reverse"]["iteration"]),
        )

    def test_section_overlap_null_pointer_and_sentinel_refuse(self) -> None:
        fixture = self.fixture()
        sections = fixture.sections
        overlap = list(sections)
        overlap[1] = GRAPH.GraphSection(overlap[1].name, overlap[0].remote_address + 4, overlap[1].data)
        with self.assertRaises(GRAPH.GraphError) as overlap_error:
            GRAPH.decode_graph_image(fixture.root_address, overlap, sentinel_address=fixture.sentinel_address)
        self.assertEqual(overlap_error.exception.code, "graph-overlap")
        root = next(section for section in sections if section.name == "root")
        corrupted = bytearray(root.data)
        struct.pack_into("<Q", corrupted, 0x28, 0)
        corrupted_sections = [GRAPH.GraphSection(section.name, section.remote_address, bytes(corrupted) if section.name == "root" else section.data) for section in sections]
        with self.assertRaises(GRAPH.GraphError) as null_error:
            GRAPH.decode_graph_image(fixture.root_address, corrupted_sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(null_error.exception.code, "graph-pointer")
        with self.assertRaises(GRAPH.GraphError) as sentinel_error:
            GRAPH.decode_graph_image(fixture.root_address, sections, sentinel_address=fixture.sentinel_address + 4)
        self.assertIn(sentinel_error.exception.code, {"graph-unreadable", "graph-sentinel"})

    def test_header_occupied_chain_cycle_next_and_limits_refuse(self) -> None:
        fixture = self.fixture()
        sections = fixture.sections
        entries = next(section for section in sections if section.name == "full-entries")
        cycle = bytearray(entries.data)
        struct.pack_into("<Q", cycle, 2 * 0x18 + 16, entries.remote_address)
        cycle_sections = [GRAPH.GraphSection(section.name, section.remote_address, bytes(cycle) if section.name == entries.name else section.data) for section in sections]
        with self.assertRaises(GRAPH.GraphError) as cycle_error:
            GRAPH.decode_graph_image(fixture.root_address, cycle_sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(cycle_error.exception.code, "graph-cycle")
        outside = bytearray(entries.data)
        struct.pack_into("<Q", outside, 0, 0x12345678)
        outside_sections = [GRAPH.GraphSection(section.name, section.remote_address, bytes(outside) if section.name == entries.name else section.data) for section in sections]
        with self.assertRaises(GRAPH.GraphError):
            GRAPH.decode_graph_image(fixture.root_address, outside_sections, sentinel_address=fixture.sentinel_address)
        tiny = GRAPH.GraphLimits(maximum_aggregate_bytes=32)
        with self.assertRaises(GRAPH.GraphError) as limit_error:
            GRAPH.decode_graph_image(fixture.root_address, sections, sentinel_address=fixture.sentinel_address, limits=tiny)
        self.assertEqual(limit_error.exception.code, "graph-aggregate-cap")

    def test_array_truncation_oversize_alias_and_form_cap_refuse(self) -> None:
        fixture = self.fixture()
        sections = fixture.sections
        array = next(section for section in sections if section.name == "full-array-0")
        truncated = [GRAPH.GraphSection(section.name, section.remote_address, section.data[:-1] if section.name == array.name else section.data) for section in sections]
        with self.assertRaises(GRAPH.GraphError) as truncation_error:
            GRAPH.decode_graph_image(fixture.root_address, truncated, sentinel_address=fixture.sentinel_address)
        self.assertEqual(truncation_error.exception.code, "graph-array-size")
        oversized = [GRAPH.GraphSection(section.name, section.remote_address, section.data + b"\x00" if section.name == array.name else section.data) for section in sections]
        with self.assertRaises(GRAPH.GraphError) as oversized_error:
            GRAPH.decode_graph_image(fixture.root_address, oversized, sentinel_address=fixture.sentinel_address)
        self.assertEqual(oversized_error.exception.code, "graph-array-size")
        with self.assertRaises(GRAPH.GraphError) as form_cap_error:
            GRAPH.decode_graph_image(fixture.root_address, sections, sentinel_address=fixture.sentinel_address, limits=GRAPH.GraphLimits(maximum_array_count=1))
        self.assertEqual(form_cap_error.exception.code, "graph-array-cap")

    def test_empty_graph_and_structural_aliases_refuse(self) -> None:
        fixture = self.fixture()
        root = bytearray(0x90)
        for index in range(3):
            struct.pack_into("<QIIIIQQQ", root, index * 0x30, 0, 0, 0, 0, 0, fixture.sentinel_address, 0, 0)
        empty = GRAPH.decode_graph_image(
            fixture.root_address,
            [GRAPH.GraphSection("root", fixture.root_address, bytes(root)), next(section for section in fixture.sections if section.name == GRAPH.GRAPH_SENTINEL_NAME)],
            sentinel_address=fixture.sentinel_address,
        )
        self.assertEqual(empty["maps"]["full"]["iteration"], [])
        self.assertEqual(empty["maps"]["reverse"]["canonical"], [])

        root_alias = bytearray(next(section for section in fixture.sections if section.name == "root").data)
        full_entries = next(section for section in fixture.sections if section.name == "full-entries")
        struct.pack_into("<Q", root_alias, 0x60 + 0x28, full_entries.remote_address)
        alias_sections = [GRAPH.GraphSection(section.name, section.remote_address, bytes(root_alias) if section.name == "root" else section.data) for section in fixture.sections]
        with self.assertRaises(GRAPH.GraphError) as entry_alias:
            GRAPH.decode_graph_image(fixture.root_address, alias_sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(entry_alias.exception.code, "graph-alias")

        full = next(section for section in fixture.sections if section.name == "full-entries")
        array_pointer = struct.unpack_from("<Q", full.data, 8)[0]
        payload_alias = bytearray(full.data)
        struct.pack_into("<Q", payload_alias, 1 * 0x18 + 8, array_pointer)
        payload_sections = [GRAPH.GraphSection(section.name, section.remote_address, bytes(payload_alias) if section.name == full.name else section.data) for section in fixture.sections]
        with self.assertRaises(GRAPH.GraphError) as payload_error:
            GRAPH.decode_graph_image(fixture.root_address, payload_sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(payload_error.exception.code, "graph-alias")

    def test_pointer_and_header_invariants_refuse(self) -> None:
        fixture = self.fixture()
        root_section = next(section for section in fixture.sections if section.name == "root")
        full_section = next(section for section in fixture.sections if section.name == "full-entries")

        for field, value, expected in ((0x0C, 3, "graph-capacity"), (0x10, 0, "graph-occupied"), (0x14, 8, "graph-header")):
            root = bytearray(root_section.data)
            struct.pack_into("<I", root, field, value)
            altered = [GRAPH.GraphSection(section.name, section.remote_address, bytes(root) if section.name == "root" else section.data) for section in fixture.sections]
            with self.assertRaises(GRAPH.GraphError) as error:
                GRAPH.decode_graph_image(fixture.root_address, altered, sentinel_address=fixture.sentinel_address)
            self.assertEqual(error.exception.code, expected)

        for pointer, expected in ((0, "graph-number"), (full_section.remote_address + 2, "graph-pointer"), (0xFFFFFFFFFFFFFFFC, "graph-unreadable")):
            entries = bytearray(full_section.data)
            struct.pack_into("<Q", entries, 8, pointer)
            altered = [GRAPH.GraphSection(section.name, section.remote_address, bytes(entries) if section.name == full_section.name else section.data) for section in fixture.sections]
            with self.assertRaises(GRAPH.GraphError) as error:
                GRAPH.decode_graph_image(fixture.root_address, altered, sentinel_address=fixture.sentinel_address)
            self.assertEqual(error.exception.code, expected)
        with self.assertRaises(GRAPH.GraphError) as overflow:
            GRAPH.decode_graph_image(0xFFFFFFFFFFFFFFF0, fixture.sections, sentinel_address=fixture.sentinel_address)
        self.assertEqual(overflow.exception.code, "graph-pointer-overflow")

    def test_target_revalidation_refuses_identity_membership_and_freeze_drift(self) -> None:
        fixture = self.fixture()
        lease = {"target_device": 1, "target_inode": 2, "target_pid": 3, "target_starttime": 4, "target_uid": 5, "target_executable": "/fixture", "target_executable_sha256": "a" * 64, "fixture_script": "/script", "fixture_sha256": "b" * 64}
        common = mock.patch.multiple(
            GRAPH.TRANSPORT,
            cgroup_identity=mock.Mock(return_value=(1, 2)),
            proc_starttime=mock.Mock(return_value=4),
            proc_uid=mock.Mock(return_value=5),
            proc_exe=mock.Mock(return_value=pathlib.Path("/fixture")),
            sha256_file=mock.Mock(side_effect=lambda path: "a" * 64 if str(path) == "/fixture" else "b" * 64),
        )
        with common:
            with mock.patch.object(GRAPH.TRANSPORT, "cgroup_state", return_value={"freeze": 1, "frozen": 1, "populated": 1}), mock.patch.object(GRAPH.TRANSPORT, "cgroup_members", return_value=[99]):
                with self.assertRaises(GRAPH.GraphError) as membership:
                    GRAPH._graph_target_revalidate(10, lease, True)
            self.assertEqual(membership.exception.code, "target-state")
        with common:
            with mock.patch.object(GRAPH.TRANSPORT, "cgroup_state", return_value={"freeze": 0, "frozen": 0, "populated": 1}), mock.patch.object(GRAPH.TRANSPORT, "cgroup_members", return_value=[3]):
                with self.assertRaises(GRAPH.GraphError) as frozen:
                    GRAPH._graph_target_revalidate(10, lease, True)
            self.assertEqual(frozen.exception.code, "target-state")
        with mock.patch.object(GRAPH.TRANSPORT, "cgroup_identity", return_value=(9, 9)):
            with self.assertRaises(GRAPH.GraphError) as identity:
                GRAPH._graph_target_revalidate(10, lease, True)
        self.assertEqual(identity.exception.code, "cgroup-substitution")

    def test_artifact_replacement_refuses_before_acceptance(self) -> None:
        fixture = self.fixture()
        decoded = GRAPH.decode_graph_image(fixture.root_address, fixture.sections, sentinel_address=fixture.sentinel_address)
        summary = GRAPH.summarize_semantic(decoded["maps"], case_id="fixture-order-a")
        raw = b"".join(section.data for section in fixture.sections)
        identity = {
            "nonce": "n" * 24,
            "target_pid": 123,
            "target_starttime": 456,
            "target_uid": os.getuid(),
            "target_unit": "ogc-rnam-freeze-target-20260824T180000Z-000123.service",
            "reader_unit": "ogc-rnam-freeze-reader-20260824T180000Z-000124.service",
            "target_cgroup": {"path": GRAPH.TRANSPORT.expected_cgroup_path("ogc-rnam-freeze-target-20260824T180000Z-000123.service"), "device": 1, "inode": 2},
            "root_address": fixture.root_address,
            "sentinel_address": fixture.sentinel_address,
        }
        with tempfile.TemporaryDirectory() as temporary:
            fd = GRAPH.TRANSPORT.open_absolute_dir(pathlib.Path(temporary))
            try:
                raw_info = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_RAW_NAME, raw, maximum=GRAPH.MAX_GRAPH_AGGREGATE)
                raw_identity = {"name": GRAPH.GRAPH_RAW_NAME, "device": raw_info[0], "inode": raw_info[1], "size": raw_info[2], "sha256": GRAPH.hashlib.sha256(raw).hexdigest()}
                artifact = {
                    "schema": GRAPH.GRAPH_SCHEMA,
                    "event": GRAPH.GRAPH_EVENT,
                    "status": "captured",
                    **identity,
                    "decode_schema": 1,
                    "sections": decoded["sections"],
                    "aggregate_size": decoded["aggregate_size"],
                    "aggregate_sha256": decoded["aggregate_sha256"],
                    "canonical_sha256": summary["canonical_sha256"],
                    "canonical_content_sha256": summary["canonical_content_sha256"],
                    "iteration_sha256": summary["iteration_sha256"],
                    "semantic": summary["record"],
                    "raw_snapshot": raw_identity,
                    "remote_read_bytes": decoded["aggregate_size"],
                }
                artifact_payload = GRAPH._json_frame(artifact)
                semantic_payload = GRAPH._json_frame(summary["record"])
                artifact_info = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_ARTIFACT_NAME, artifact_payload)
                semantic_info = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_SEMANTIC_NAME, semantic_payload)
                result = {
                    **identity,
                    "aggregate_size": artifact["aggregate_size"],
                    "aggregate_sha256": artifact["aggregate_sha256"],
                    "canonical_sha256": artifact["canonical_sha256"],
                    "canonical_content_sha256": artifact["canonical_content_sha256"],
                    "iteration_sha256": artifact["iteration_sha256"],
                    "remote_read_bytes": artifact["remote_read_bytes"],
                    "artifact": {"name": GRAPH.GRAPH_ARTIFACT_NAME, "device": artifact_info[0], "inode": artifact_info[1], "size": artifact_info[2], "sha256": GRAPH.hashlib.sha256(artifact_payload).hexdigest()},
                    "raw_snapshot": raw_identity,
                    "semantic_artifact": {"name": GRAPH.GRAPH_SEMANTIC_NAME, "device": semantic_info[0], "inode": semantic_info[1], "size": semantic_info[2], "sha256": GRAPH.hashlib.sha256(semantic_payload).hexdigest()},
                }
                self.assertEqual(GRAPH.read_graph_artifact(fd, result)["aggregate_sha256"], artifact["aggregate_sha256"])
                os.unlink(pathlib.Path(temporary) / GRAPH.GRAPH_ARTIFACT_NAME)
                GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_ARTIFACT_NAME, artifact_payload)
                with self.assertRaises(GRAPH.GraphError) as replaced:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(replaced.exception.code, "graph-artifact-identity")
            finally:
                os.close(fd)

    def test_remote_reader_chunks_and_rejects_unlisted_range(self) -> None:
        fixture = self.fixture()
        calls: list[tuple[int, int]] = []
        def fake_read(_pid: int, address: int, length: int) -> bytes:
            calls.append((address, length))
            section = next(section for section in fixture.sections if section.remote_address <= address < section.remote_address + section.size)
            offset = address - section.remote_address
            return section.data[offset : offset + length]
        with mock.patch.object(GRAPH.TRANSPORT, "process_vm_read", side_effect=fake_read):
            payload = GRAPH._read_remote(1234, fixture.root_address, 0x90, limits=GRAPH.GraphLimits())
        self.assertEqual(payload, next(section for section in fixture.sections if section.name == "root").data)
        self.assertTrue(calls)
        with mock.patch.object(GRAPH.TRANSPORT, "process_vm_read", side_effect=GRAPH.TRANSPORT.TransportError("graph-unreadable", "outside process image")):
            with self.assertRaises(GRAPH.GraphError) as unreadable:
                GRAPH._read_remote(1234, 0x100000, 4, limits=GRAPH.GraphLimits())
        self.assertEqual(unreadable.exception.code, "graph-unreadable")

        large_address = 0x200000
        large_size = GRAPH.MAX_GRAPH_READ * 2
        large_calls: list[int] = []
        with mock.patch.object(GRAPH.TRANSPORT, "process_vm_read", side_effect=lambda _pid, _address, length: (large_calls.append(length) or b"x" * length)):
            large_payload = GRAPH._read_remote(1234, large_address, large_size, limits=GRAPH.GraphLimits())
        self.assertEqual(len(large_payload), large_size)
        self.assertEqual(large_calls, [GRAPH.MAX_GRAPH_READ, GRAPH.MAX_GRAPH_READ])
        with mock.patch.object(GRAPH.TRANSPORT, "process_vm_read", return_value=b"short"):
            with self.assertRaises(GRAPH.GraphError) as short:
                GRAPH._read_remote(1234, fixture.root_address, 4, limits=GRAPH.GraphLimits())
        self.assertEqual(short.exception.code, "graph-read-short")

    def test_dynamic_capture_follows_remote_pointers_without_child_manifest(self) -> None:
        fixture = self.fixture("order-a")
        metadata = fixture.metadata("n" * 24, os.getpid())
        self.assertNotIn("sections", metadata)
        self.assertNotIn("sentinel_address", metadata)
        memory = {section.remote_address: section for section in fixture.sections}
        reads: list[tuple[int, int]] = []
        revalidations: list[int] = []

        def read(address: int, size: int) -> bytes:
            reads.append((address, size))
            for section in memory.values():
                if section.remote_address <= address and address + size <= section.remote_address + section.size:
                    offset = address - section.remote_address
                    return section.data[offset : offset + size]
            raise GRAPH.GraphError("graph-unreadable", "test memory miss")

        sections, aggregate, headers, _occupied = GRAPH._capture_dynamic_graph(
            fixture.root_address, read=read, revalidate=lambda: revalidations.append(len(reads)), limits=GRAPH.GraphLimits()
        )
        self.assertEqual([section.name for section in sections], ["root", GRAPH.GRAPH_SENTINEL_NAME, "full-entries", "reverse-entries", "filtered-entries", "full-array-0", "full-array-1", "full-array-2", "filtered-array-0", "filtered-array-1", "filtered-array-2"])
        self.assertEqual(reads[0], (fixture.root_address, 0x90))
        self.assertEqual(reads[1], (fixture.sentinel_address, 4))
        self.assertEqual([size for _address, size in reads[2:5]], [0xC0, 0x80, 0xC0])
        self.assertEqual(len(revalidations), len(reads) * 2)
        self.assertEqual(aggregate, sum(size for _address, size in reads))
        decoded = GRAPH.decode_graph_image(fixture.root_address, sections, sentinel_address=headers[0]["sentinel"])
        self.assertEqual(decoded["maps"]["full"]["canonical"], fixture.semantic()["maps"]["full"]["canonical"])
        capped_reads: list[tuple[int, int]] = []
        with self.assertRaises(GRAPH.GraphError) as section_cap:
            GRAPH._capture_dynamic_graph(
                fixture.root_address,
                read=lambda address, size: (capped_reads.append((address, size)) or read(address, size)),
                revalidate=lambda: None,
                limits=GRAPH.GraphLimits(maximum_sections=1),
            )
        self.assertEqual(section_cap.exception.code, "graph-section-cap")
        self.assertEqual(capped_reads, [(fixture.root_address, 0x90)])
        occupied_cap_reads: list[tuple[int, int]] = []
        with self.assertRaises(GRAPH.GraphError) as occupied_cap:
            GRAPH._capture_dynamic_graph(
                fixture.root_address,
                read=lambda address, size: (occupied_cap_reads.append((address, size)) or read(address, size)),
                revalidate=lambda: None,
                limits=GRAPH.GraphLimits(maximum_occupied=1),
            )
        self.assertEqual(occupied_cap.exception.code, "graph-occupied-cap")
        self.assertEqual(occupied_cap_reads, [(fixture.root_address, 0x90)])

    def test_schema_one_recovery_cannot_use_graph_environment_selector(self) -> None:
        path = ROOT / "scripts" / "rnam-freeze-thaw-recovery.py"
        self.assertEqual(GRAPH.hashlib.sha256(path.read_bytes()).hexdigest(), "fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea")
        self.assertNotIn("OGC_RNAM_GRAPH", path.read_text(encoding="utf-8"))
        graph_recovery = ROOT / "scripts" / "rnam-graph-thaw-recovery.py"
        self.assertIn("graph_recovery_main_from_env", graph_recovery.read_text(encoding="utf-8"))

    def test_graph_service_uses_separate_recovery_without_changing_schema_one_default(self) -> None:
        completed = GRAPH.TRANSPORT.subprocess.CompletedProcess(["systemd-run"], 0, "", "")
        with mock.patch.object(GRAPH.TRANSPORT.subprocess, "run", return_value=completed) as run:
            GRAPH.TRANSPORT.systemd_run("ogc-rnam-freeze-reader-20260824T000000Z-000002.service", ["true"], wait=True, env={}, stop_post=True, recovery_script=GRAPH.GRAPH_RECOVERY_SCRIPT)
            graph_command = run.call_args.args[0]
            self.assertTrue(any("rnam-graph-thaw-recovery.py" in value for value in graph_command))
            GRAPH.TRANSPORT.systemd_run("ogc-rnam-freeze-reader-20260824T000000Z-000002.service", ["true"], wait=True, env={}, stop_post=True)
            schema_one_command = run.call_args.args[0]
            self.assertTrue(any("rnam-freeze-thaw-recovery.py" in value for value in schema_one_command))

    def test_graph_harness_refuses_preexisting_regular_symlink_and_replaced_report(self) -> None:
        for kind in ("regular", "symlink", "replaced"):
            with self.subTest(kind=kind), tempfile.TemporaryDirectory() as temporary:
                directory = pathlib.Path(temporary)
                report = directory / GRAPH.GRAPH_HARNESS_NAME
                if kind == "symlink":
                    target = directory / "report-target"
                    target.write_bytes(b"foreign\n")
                    report.symlink_to(target.name)
                else:
                    report.write_bytes(b"foreign\n" if kind == "regular" else b"old-report\n")
                original = os.readlink(report) if report.is_symlink() else report.read_bytes()
                with mock.patch.object(GRAPH.TRANSPORT, "systemd_run") as systemd_run:
                    status = GRAPH.graph_harness_main(SimpleNamespace(work_dir=str(directory), scenario="success", order="order-a"))
                self.assertEqual(status, 1)
                systemd_run.assert_not_called()
                current = os.readlink(report) if report.is_symlink() else report.read_bytes()
                self.assertEqual(current, original)

    def test_graph_harness_report_validator_rejects_forged_operation_or_nested_evidence(self) -> None:
        expected = {"scenario": "success", "nonce": "n" * 24, "target_unit": "", "reader_unit": "", "target_pid": 0, "target_starttime": 0, "target_uid": 0, "target_cgroup": {"path": "", "device": 0, "inode": 0, "members": []}}
        result = {"schema": GRAPH.GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": "success", "status": 1}
        report = GRAPH._graph_harness_report(result, expected=expected, cleanup=[], cleanup_errors=[], accepted=None)
        GRAPH._validate_graph_harness_report(report, expected=expected, expected_result=result, expected_accepted=None)
        for field, value in (("nonce", "f" * 24), ("scenario", "pre-frozen")):
            forged = dict(report, **{field: value})
            with self.assertRaises(GRAPH.GraphError) as error:
                GRAPH._validate_graph_harness_report(forged, expected=expected, expected_result=result, expected_accepted=None)
            self.assertEqual(error.exception.code, "graph-harness-identity")
        nested = dict(report, result=dict(result, detail="forged"))
        with self.assertRaises(GRAPH.GraphError) as nested_error:
            GRAPH._validate_graph_harness_report(nested, expected=expected, expected_result=result, expected_accepted=None)
        self.assertEqual(nested_error.exception.code, "graph-harness-report")

    def test_graph_recovery_entrypoint_authenticates_all_pre_thaw_and_post_thaw_paths(self) -> None:
        fixture = self.fixture()
        target = "ogc-rnam-freeze-target-20260824T180000Z-000123.service"
        reader = "ogc-rnam-freeze-reader-20260824T180000Z-000124.service"
        target_path = GRAPH.TRANSPORT.expected_cgroup_path(target)
        reader_path = GRAPH.TRANSPORT.expected_cgroup_path(reader)
        args = SimpleNamespace(nonce="n" * 24, executable="/fixture-exe", executable_sha256="a" * 64, fixture_script="/fixture-script", fixture_sha256="b" * 64, work_device=701, work_inode=702)
        metadata = {"pid": 4242, "starttime": 9898, "root_address": fixture.root_address, "case_id": "fixture-order-a", "worldspace_form_id": "00037EDF"}
        valid = GRAPH._graph_lease(metadata, args, target, reader, target_path, 301, 302, reader_path, 401, 402)

        status, write, writes = self._invoke_graph_recovery(lease_present=False)
        self.assertEqual(status, 1)
        write.assert_not_called()
        self.assertEqual([name for name, _payload in writes], [GRAPH.GRAPH_RECOVERY_NAME])

        for field, value in (("schema", 1), ("kind", "wrong-kind"), ("nonce", "f" * 24), ("target_unit", "ogc-rnam-freeze-target-20260824T180000Z-000999.service")):
            altered = dict(valid, **{field: value})
            with self.subTest(forged=field):
                status, cgroup_write, _writes = self._invoke_graph_recovery(lease=altered)
                self.assertEqual(status, 1)
                cgroup_write.assert_not_called()

        status, cgroup_write, _writes = self._invoke_graph_recovery(work_error=GRAPH.GraphError("work-dir", "wrong work directory"))
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()
        altered = dict(valid, work_device=999)
        status, cgroup_write, _writes = self._invoke_graph_recovery(lease=altered)
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()

        status, cgroup_write, _writes = self._invoke_graph_recovery(target_path=target_path + ".foreign")
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()
        status, cgroup_write, _writes = self._invoke_graph_recovery(target_identity=(999, 999))
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()

        for label, kwargs in (
            ("pid", {"proc_starttime": 1}),
            ("uid", {"lease": dict(valid, target_uid=os.getuid() + 1)}),
            ("executable", {"lease": dict(valid, target_executable="/different-exe")}),
            ("membership", {"members": [999]}),
        ):
            with self.subTest(identity=label):
                status, cgroup_write, _writes = self._invoke_graph_recovery(**kwargs)
                self.assertEqual(status, 1)
                cgroup_write.assert_not_called()

        malformed_state = [{"freeze": 2, "frozen": 2, "populated": 1}]
        status, cgroup_write, _writes = self._invoke_graph_recovery(states=malformed_state)
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()
        status, cgroup_write, _writes = self._invoke_graph_recovery(states=[{"freeze": 1, "frozen": 1, "populated": 1}], cgroup_write_error=GRAPH.GraphError("write", "cannot thaw"))
        self.assertEqual(status, 1)
        self.assertEqual(cgroup_write.call_count, 1)
        status, cgroup_write, _writes = self._invoke_graph_recovery(states=[{"freeze": 1, "frozen": 1, "populated": 1}, {"freeze": 1, "frozen": 1, "populated": 1}])
        self.assertEqual(status, 1)
        self.assertEqual(cgroup_write.call_count, 1)

        replaced = dict(valid, nonce="r" * 24)
        status, cgroup_write, _writes = self._invoke_graph_recovery(current_lease=replaced, states=[{"freeze": 1, "frozen": 1, "populated": 1}, {"freeze": 0, "frozen": 0, "populated": 1}])
        self.assertEqual(status, 1)
        self.assertEqual(cgroup_write.call_count, 1)
        status, cgroup_write, writes = self._invoke_graph_recovery(receipt_mutated=True, states=[{"freeze": 1, "frozen": 1, "populated": 1}, {"freeze": 0, "frozen": 0, "populated": 1}])
        self.assertEqual(status, 1)
        self.assertEqual(cgroup_write.call_count, 1)
        self.assertEqual([name for name, _payload in writes], [GRAPH.GRAPH_RECOVERY_NAME])
        status, cgroup_write, writes = self._invoke_graph_recovery(receipt_present=True)
        self.assertEqual(status, 1)
        cgroup_write.assert_not_called()
        self.assertEqual(writes, [])

        status, cgroup_write, writes = self._invoke_graph_recovery(states=[{"freeze": 1, "frozen": 1, "populated": 1}, {"freeze": 0, "frozen": 0, "populated": 1}])
        self.assertEqual(status, 0)
        self.assertEqual(cgroup_write.call_count, 1)
        self.assertEqual([name for name, _payload in writes], [GRAPH.GRAPH_RECOVERY_NAME])
        status, cgroup_write, writes = self._invoke_graph_recovery(states=[{"freeze": 0, "frozen": 0, "populated": 1}, {"freeze": 0, "frozen": 0, "populated": 1}])
        self.assertEqual(status, 0)
        cgroup_write.assert_not_called()
        self.assertEqual([name for name, _payload in writes], [GRAPH.GRAPH_RECOVERY_NAME])

    def test_graph_recovery_lease_and_receipt_mutations_refuse(self) -> None:
        fixture = self.fixture()
        nonce = "n" * 24
        executable = GRAPH.TRANSPORT.proc_exe(os.getpid())
        args = SimpleNamespace(
            nonce=nonce,
            executable=str(executable),
            executable_sha256=GRAPH.TRANSPORT.sha256_file(executable),
            fixture_script=str(GRAPH.SCRIPT),
            fixture_sha256=GRAPH.TRANSPORT.sha256_file(GRAPH.SCRIPT),
            work_device=1,
            work_inode=2,
        )
        target = "ogc-rnam-freeze-target-20260824T180000Z-000123.service"
        reader = "ogc-rnam-freeze-reader-20260824T180000Z-000124.service"
        target_path = GRAPH.TRANSPORT.expected_cgroup_path(target)
        reader_path = GRAPH.TRANSPORT.expected_cgroup_path(reader)
        lease = GRAPH._graph_lease(fixture.metadata(nonce, os.getpid()), args, target, reader, target_path, 3, 4, reader_path, 5, 6)
        GRAPH._validate_graph_lease(lease, {"nonce": nonce, "target_cgroup": target_path, "root_address": fixture.root_address})
        missing = dict(lease)
        missing.pop("raw_name")
        with self.assertRaises(GRAPH.GraphError) as missing_error:
            GRAPH._validate_graph_lease(missing)
        self.assertEqual(missing_error.exception.code, "graph-lease-protocol")
        forged = dict(lease, nonce="f" * 24)
        with self.assertRaises(GRAPH.GraphError) as forged_error:
            GRAPH._validate_graph_lease(forged, {"nonce": nonce})
        self.assertEqual(forged_error.exception.code, "graph-lease-identity")

        expected = {
            "scenario": "success",
            "nonce": nonce,
            "target_unit": target,
            "reader_unit": reader,
            "target_pid": lease["target_pid"],
            "target_starttime": lease["target_starttime"],
            "target_cgroup": {"path": target_path, "device": 3, "inode": 4, "members": [lease["target_pid"]]},
            "work_device": 1,
            "work_inode": 2,
        }
        receipt = GRAPH._graph_recovery_record(
            scenario="success",
            status=0,
            action="already-thawed",
            nonce=nonce,
            target=target,
            reader=reader,
            pid=lease["target_pid"],
            starttime=lease["target_starttime"],
            target_path=target_path,
            target_device=3,
            target_inode=4,
            work_device=1,
            work_inode=2,
            lease_device=1,
            lease_inode=7,
            lease_size=128,
            lease_sha256="a" * 64,
            lease_retained=True,
            after={"freeze": 0, "frozen": 0, "populated": 1},
        )
        GRAPH._validate_graph_recovery(receipt, 0, expected)
        for field, value in (("lease_retained", False), ("action", "refused"), ("after", {"freeze": 1, "frozen": 1, "populated": 1})):
            altered = dict(receipt, **{field: value})
            with self.assertRaises(GRAPH.GraphError, msg=field) as error:
                GRAPH._validate_graph_recovery(altered, 0, expected)
            self.assertEqual(error.exception.code, "graph-recovery-protocol")
        altered_target = dict(receipt, target_cgroup={"path": target_path + ".foreign", "device": 3, "inode": 4, "members": [lease["target_pid"]]})
        with self.assertRaises(GRAPH.GraphError) as target_error:
            GRAPH._validate_graph_recovery(altered_target, 0, expected)
        self.assertEqual(target_error.exception.code, "graph-recovery-identity")

    def test_raw_snapshot_replay_rejects_mutation_append_and_symlink(self) -> None:
        fixture = self.fixture()
        decoded = GRAPH.decode_graph_image(fixture.root_address, fixture.sections, sentinel_address=fixture.sentinel_address)
        summary = GRAPH.summarize_semantic(decoded["maps"], case_id="fixture-order-a")
        raw = b"".join(section.data for section in fixture.sections)
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            fd = GRAPH.TRANSPORT.open_absolute_dir(directory)
            try:
                raw_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_RAW_NAME, raw, maximum=GRAPH.MAX_GRAPH_AGGREGATE)
                raw_identity = {"name": GRAPH.GRAPH_RAW_NAME, "device": raw_stat[0], "inode": raw_stat[1], "size": raw_stat[2], "sha256": GRAPH.hashlib.sha256(raw).hexdigest()}
                artifact = {"schema": 2, "event": GRAPH.GRAPH_EVENT, "status": "captured", "nonce": "n" * 24, "target_pid": 1, "target_starttime": 2, "target_uid": os.getuid(), "target_unit": "ogc-rnam-freeze-target-20260824T180000Z-000123.service", "reader_unit": "ogc-rnam-freeze-reader-20260824T180000Z-000124.service", "target_cgroup": {"path": GRAPH.TRANSPORT.expected_cgroup_path("ogc-rnam-freeze-target-20260824T180000Z-000123.service"), "device": 1, "inode": 2}, "root_address": fixture.root_address, "sentinel_address": fixture.sentinel_address, "decode_schema": 1, "sections": decoded["sections"], "aggregate_size": len(raw), "aggregate_sha256": GRAPH.hashlib.sha256(raw).hexdigest(), "canonical_sha256": summary["canonical_sha256"], "canonical_content_sha256": summary["canonical_content_sha256"], "iteration_sha256": summary["iteration_sha256"], "semantic": summary["record"], "raw_snapshot": raw_identity, "remote_read_bytes": len(raw)}
                artifact_bytes = GRAPH._json_frame(artifact)
                semantic_bytes = GRAPH._json_frame(summary["record"])
                artifact_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_ARTIFACT_NAME, artifact_bytes)
                semantic_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_SEMANTIC_NAME, semantic_bytes)
                result = {key: artifact[key] for key in ("nonce", "target_pid", "target_starttime", "target_uid", "target_unit", "reader_unit", "target_cgroup", "root_address", "sentinel_address", "aggregate_size", "aggregate_sha256", "canonical_sha256", "canonical_content_sha256", "iteration_sha256", "remote_read_bytes")}
                result.update({"artifact": {"name": GRAPH.GRAPH_ARTIFACT_NAME, "device": artifact_stat[0], "inode": artifact_stat[1], "size": artifact_stat[2], "sha256": GRAPH.hashlib.sha256(artifact_bytes).hexdigest()}, "raw_snapshot": raw_identity, "semantic_artifact": {"name": GRAPH.GRAPH_SEMANTIC_NAME, "device": semantic_stat[0], "inode": semantic_stat[1], "size": semantic_stat[2], "sha256": GRAPH.hashlib.sha256(semantic_bytes).hexdigest()}})
                self.assertEqual(GRAPH.read_graph_artifact(fd, result)["raw_snapshot"], raw_identity)
                raw_path = directory / GRAPH.GRAPH_RAW_NAME
                raw_path.unlink()
                with self.assertRaises(GRAPH.GraphError) as missing:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(missing.exception.code, "graph-raw-identity")
                GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_RAW_NAME, raw, maximum=GRAPH.MAX_GRAPH_AGGREGATE)
                with raw_path.open("r+b") as stream:
                    stream.truncate(len(raw) - 1)
                with self.assertRaises(GRAPH.GraphError) as truncated:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(truncated.exception.code, "graph-raw-identity")
                raw_path.unlink()
                GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_RAW_NAME, raw, maximum=GRAPH.MAX_GRAPH_AGGREGATE)
                with raw_path.open("r+b") as stream:
                    stream.seek(10)
                    stream.write(b"X")
                with self.assertRaises(GRAPH.GraphError) as mutated:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(mutated.exception.code, "graph-raw-identity")
                with raw_path.open("ab") as stream:
                    stream.write(b"tail")
                with self.assertRaises(GRAPH.GraphError) as appended:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(appended.exception.code, "graph-raw-identity")
                raw_path.unlink()
                (directory / "raw-target").write_bytes(raw)
                raw_path.symlink_to("raw-target")
                with self.assertRaises(GRAPH.GraphError) as linked:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertIn(linked.exception.code, {"graph-raw-identity", "protocol-open"})
            finally:
                os.close(fd)

    def test_raw_replay_rejects_descriptor_hash_offset_overlap_aggregate_and_semantic_tamper(self) -> None:
        fixture = self.fixture()
        decoded = GRAPH.decode_graph_image(fixture.root_address, fixture.sections, sentinel_address=fixture.sentinel_address)
        summary = GRAPH.summarize_semantic(decoded["maps"], case_id="fixture-order-a")
        raw = b"".join(section.data for section in fixture.sections)
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            fd = GRAPH.TRANSPORT.open_absolute_dir(directory)
            try:
                raw_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_RAW_NAME, raw, maximum=GRAPH.MAX_GRAPH_AGGREGATE)
                raw_identity = {"name": GRAPH.GRAPH_RAW_NAME, "device": raw_stat[0], "inode": raw_stat[1], "size": raw_stat[2], "sha256": GRAPH.hashlib.sha256(raw).hexdigest()}
                artifact = {"schema": 2, "event": GRAPH.GRAPH_EVENT, "status": "captured", "nonce": "n" * 24, "target_pid": 1, "target_starttime": 2, "target_uid": os.getuid(), "target_unit": "ogc-rnam-freeze-target-20260824T180000Z-000123.service", "reader_unit": "ogc-rnam-freeze-reader-20260824T180000Z-000124.service", "target_cgroup": {"path": GRAPH.TRANSPORT.expected_cgroup_path("ogc-rnam-freeze-target-20260824T180000Z-000123.service"), "device": 1, "inode": 2}, "root_address": fixture.root_address, "sentinel_address": fixture.sentinel_address, "decode_schema": 1, "sections": decoded["sections"], "aggregate_size": len(raw), "aggregate_sha256": GRAPH.hashlib.sha256(raw).hexdigest(), "canonical_sha256": summary["canonical_sha256"], "canonical_content_sha256": summary["canonical_content_sha256"], "iteration_sha256": summary["iteration_sha256"], "semantic": summary["record"], "raw_snapshot": raw_identity, "remote_read_bytes": len(raw)}
                semantic_bytes = GRAPH._json_frame(summary["record"])

                def publish(value: dict[str, object], semantic_payload: bytes = semantic_bytes) -> dict[str, object]:
                    artifact_payload = GRAPH._json_frame(value)
                    artifact_path = directory / GRAPH.GRAPH_ARTIFACT_NAME
                    if artifact_path.exists():
                        artifact_path.unlink()
                    artifact_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_ARTIFACT_NAME, artifact_payload)
                    semantic_path = directory / GRAPH.GRAPH_SEMANTIC_NAME
                    if semantic_path.exists():
                        semantic_path.unlink()
                    semantic_stat = GRAPH.TRANSPORT.write_exclusive(fd, GRAPH.GRAPH_SEMANTIC_NAME, semantic_payload)
                    return {"nonce": value["nonce"], "target_pid": value["target_pid"], "target_starttime": value["target_starttime"], "target_uid": value["target_uid"], "target_unit": value["target_unit"], "reader_unit": value["reader_unit"], "target_cgroup": value["target_cgroup"], "root_address": value["root_address"], "sentinel_address": value["sentinel_address"], "aggregate_size": value["aggregate_size"], "aggregate_sha256": value["aggregate_sha256"], "canonical_sha256": value["canonical_sha256"], "canonical_content_sha256": value["canonical_content_sha256"], "iteration_sha256": value["iteration_sha256"], "remote_read_bytes": value["remote_read_bytes"], "artifact": {"name": GRAPH.GRAPH_ARTIFACT_NAME, "device": artifact_stat[0], "inode": artifact_stat[1], "size": artifact_stat[2], "sha256": GRAPH.hashlib.sha256(artifact_payload).hexdigest()}, "raw_snapshot": raw_identity, "semantic_artifact": {"name": GRAPH.GRAPH_SEMANTIC_NAME, "device": semantic_stat[0], "inode": semantic_stat[1], "size": semantic_stat[2], "sha256": GRAPH.hashlib.sha256(semantic_payload).hexdigest()}}

                result = publish(artifact)
                for label, mutate, expected in (
                    ("section hash", lambda value: value["sections"][0].__setitem__("sha256", "0" * 64), "graph-raw-integrity"),
                    ("local offset", lambda value: value["sections"][1].__setitem__("local_offset", 1), "graph-artifact-sections"),
                    ("remote overlap", lambda value: value["sections"][1].__setitem__("remote_address", value["sections"][0]["remote_address"]), "graph-overlap"),
                    ("aggregate", lambda value: value.__setitem__("aggregate_size", len(raw) + 1), "graph-read-cap"),
                ):
                    altered = copy.deepcopy(artifact)
                    mutate(altered)
                    result = publish(altered)
                    with self.subTest(label=label):
                        with self.assertRaises(GRAPH.GraphError) as error:
                            GRAPH.read_graph_artifact(fd, result)
                        self.assertEqual(error.exception.code, expected)
                altered = copy.deepcopy(artifact)
                altered["semantic"]["maps"]["full"]["iteration"][0]["form_ids"][0] = 999
                altered_semantic = GRAPH._json_frame(altered["semantic"])
                result = publish(altered, altered_semantic)
                with self.assertRaises(GRAPH.GraphError) as semantic_error:
                    GRAPH.read_graph_artifact(fd, result)
                self.assertEqual(semantic_error.exception.code, "graph-artifact-semantic")
            finally:
                os.close(fd)


if __name__ == "__main__":
    unittest.main()
