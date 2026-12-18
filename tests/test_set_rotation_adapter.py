from __future__ import annotations

import importlib.util
import json
import hashlib
import os
import pathlib
import sys
import threading
import types
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools" / "analyze_set_rotation_adapter.py"
PRIVATE_WINDOW = ROOT / "captures" / "private" / "20260823-motion-target-private-window2" / "GrassOracle.log"


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


ADAPTER = load_module(TOOL, "set_rotation_adapter_test")


class SetRotationAdapterTests(unittest.TestCase):
    @staticmethod
    def _window_payload() -> bytes:
        lines: list[str] = []
        for label in ("SetRotation", "SetRotation target"):
            for offset in range(0, 256, 16):
                lines.append(
                    f"historical Private motion {label} +0x{offset:03X}: "
                    f"{'00' * 16}"
                )
        return ("\n".join(lines) + "\n").encode("ascii")

    def test_parser_accepts_only_complete_bounded_labeled_windows(self) -> None:
        windows = ADAPTER._parse_window_lines(self._window_payload())
        self.assertEqual(set(windows), set(ADAPTER.WINDOW_LABELS))
        self.assertEqual({len(value) for value in windows.values()}, {256})
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(self._window_payload() + b"Private motion SetRotation +0x000: " + b"00" * 16 + b"\n")
        malformed = self._window_payload().replace(b"+0x000:", b"+0x000:")
        malformed = malformed.replace(b"Private motion SetRotation +0x010:", b"Private motion SetRotation +0x010: bad")
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(malformed)
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(b"x" * (ADAPTER.MAX_LOG_BYTES + 1))

    def test_parser_rejects_duplicate_or_missing_offsets(self) -> None:
        payload = self._window_payload()
        duplicate = payload.replace(
            b"historical Private motion SetRotation +0x010: " + b"00" * 16,
            b"historical Private motion SetRotation +0x010: " + b"00" * 16
            + b"\nhistorical Private motion SetRotation +0x010: " + b"00" * 16,
            1,
        )
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(duplicate)
        missing = payload.replace(b"historical Private motion SetRotation +0x0F0: " + b"00" * 16 + b"\n", b"", 1)
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(missing)

    def test_source_and_decoder_pins_fail_closed(self) -> None:
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._open_private_log(ROOT / "not-private.log")
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._read_project_source(ROOT / "src" / "CollisionProbe.cpp", "0" * 64, "test")
        expected = ADAPTER.ANALYZER_SHA256
        ADAPTER.ANALYZER_SHA256 = "0" * 64
        try:
            with self.assertRaises(ADAPTER.AdapterRefusal):
                ADAPTER._load_decoder()
        finally:
            ADAPTER.ANALYZER_SHA256 = expected

    def test_commonlib_and_historical_manifest_pins_fail_closed(self) -> None:
        original_headers = dict(ADAPTER.COMMONLIB_HEADER_SHA256)
        try:
            for name in original_headers:
                ADAPTER.COMMONLIB_HEADER_SHA256[name] = "0" * 64
                with self.subTest(header=name):
                    with self.assertRaises(ADAPTER.AdapterRefusal):
                        ADAPTER._commonlib_layout()
                ADAPTER.COMMONLIB_HEADER_SHA256[name] = original_headers[name]
        finally:
            ADAPTER.COMMONLIB_HEADER_SHA256.clear()
            ADAPTER.COMMONLIB_HEADER_SHA256.update(original_headers)
        original_log = ADAPTER.HISTORICAL_LOG_SHA256
        ADAPTER.HISTORICAL_LOG_SHA256 = "0" * 64
        try:
            with self.assertRaises(ADAPTER.AdapterRefusal):
                ADAPTER._open_private_log(PRIVATE_WINDOW)
        finally:
            ADAPTER.HISTORICAL_LOG_SHA256 = original_log
        original_manifest = ADAPTER.HISTORICAL_MANIFEST_SHA256
        ADAPTER.HISTORICAL_MANIFEST_SHA256 = "0" * 64
        try:
            with self.assertRaises(ADAPTER.AdapterRefusal):
                ADAPTER._open_private_log(PRIVATE_WINDOW)
        finally:
            ADAPTER.HISTORICAL_MANIFEST_SHA256 = original_manifest

    def test_wrong_range_hash_and_truncated_window_fail_closed(self) -> None:
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._decode_adapter(ADAPTER._load_decoder(), b"\0" * 256, "motion-set-rotation-entry")
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(self._window_payload()[:-3])
        wrong_offset = self._window_payload().replace(b"+0x0F0:", b"+0x100:", 1)
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._parse_window_lines(wrong_offset)

    def _decode_with_fake_process(self, output: bytes, *, expect_mutation_refusal: bool = False) -> tuple[dict[str, object], dict[str, object]]:
        original = ADAPTER.ADAPTERS["motion-set-rotation-entry"]
        data = b"\xCC"
        spec = {
            "rva": 0x1000,
            "size": 1,
            "sha256": hashlib.sha256(data).hexdigest(),
            "boundary_offset": 0,
            "instructions": ((0, 1, "ret", ""),),
            "tail_rva": 0x1001,
        }
        ADAPTER.ADAPTERS["motion-set-rotation-entry"] = spec
        state: dict[str, object] = {"command": None, "pass_fd": None, "mutation": None, "killed": False}

        class FakeProcess:
            def __init__(self, command: list[str], **kwargs: object) -> None:
                state["command"] = command
                pass_fds = tuple(kwargs["pass_fds"])
                state["pass_fd"] = pass_fds[0]
                if expect_mutation_refusal:
                    try:
                        fd_path = f"/proc/self/fd/{pass_fds[0]}"
                        mutation_fd = os.open(fd_path, os.O_WRONLY)
                        try:
                            os.write(mutation_fd, b"X")
                            state["mutation"] = "allowed"
                        finally:
                            os.close(mutation_fd)
                    except OSError:
                        state["mutation"] = "refused"
                out_read, out_write = os.pipe()
                err_read, err_write = os.pipe()
                self._writes = [out_write, err_write]
                self._returncode: int | None = None
                self.stdout = os.fdopen(out_read, "rb", closefd=True)
                self.stderr = os.fdopen(err_read, "rb", closefd=True)

                def publish() -> None:
                    try:
                        view = memoryview(output)
                        while view:
                            count = os.write(out_write, view[:65536])
                            view = view[count:]
                    except OSError:
                        pass
                    finally:
                        for fd in self._writes:
                            try:
                                os.close(fd)
                            except OSError:
                                pass

                self._thread = threading.Thread(target=publish, daemon=True)
                self._thread.start()

            def poll(self) -> int | None:
                return self._returncode

            def kill(self) -> None:
                state["killed"] = True
                self._returncode = -9
                for fd in self._writes:
                    try:
                        os.close(fd)
                    except OSError:
                        pass

            def wait(self) -> int:
                self._thread.join(timeout=1)
                if self._returncode is None:
                    self._returncode = 0
                return self._returncode

        original_popen = ADAPTER.subprocess.Popen
        ADAPTER.subprocess.Popen = FakeProcess
        try:
            decoder = types.SimpleNamespace(
                parse_objdump_listing=lambda _listing, rva, size: [
                    {"rva": rva, "size": size, "mnemonic": "ret", "operands": ""}
                ]
            )
            result = ADAPTER._decode_adapter(decoder, data, "motion-set-rotation-entry")
        finally:
            ADAPTER.subprocess.Popen = original_popen
            ADAPTER.ADAPTERS["motion-set-rotation-entry"] = original
        return result, state

    def test_decoder_uses_sealed_descriptor_and_rejects_content_mutation(self) -> None:
        result, state = self._decode_with_fake_process(b"bounded listing\n", expect_mutation_refusal=True)
        self.assertEqual(result["size"], 1)
        self.assertEqual(state["mutation"], "refused")
        command = state["command"]
        self.assertIsInstance(command, list)
        self.assertTrue(str(command[-1]).startswith("/proc/self/fd/"))
        self.assertNotIn("tmp", str(command[-1]))
        self.assertIsNotNone(state["pass_fd"])

    def test_decoder_kills_and_refuses_oversized_stream(self) -> None:
        with self.assertRaises(ADAPTER.AdapterRefusal) as context:
            self._decode_with_fake_process(b"X" * (ADAPTER.MAX_DECODER_OUTPUT + 1))
        self.assertEqual(str(context.exception), "adapter-decoder-output-oversize")

    def test_adapter_join_and_source_contract_mutations_refuse(self) -> None:
        entry = {
            "rva": 1,
            "size": 1,
            "sha256": "x",
            "tail_rva": 2,
            "instructions": [],
        }
        target = {"rva": 2, "tail_rva": 3}
        with self.assertRaises(ADAPTER.AdapterRefusal):
            ADAPTER._symbolic_attribution(
                entry,
                target,
                ADAPTER._commonlib_layout(),
                *ADAPTER._caller_helper_contract(ADAPTER._load_static_spec()),
            )
        layout = ADAPTER._commonlib_layout()
        prefix, stores = ADAPTER._caller_helper_contract(ADAPTER._load_static_spec())
        valid = ADAPTER._symbolic_attribution(
            {
                "tail_rva": ADAPTER.ADAPTERS["motion-set-rotation-target"]["rva"],
                "instructions": [list(item) for item in ADAPTER.ADAPTERS["motion-set-rotation-entry"]["instructions"]],
            },
            {
                "rva": ADAPTER.ADAPTERS["motion-set-rotation-target"]["rva"],
                "tail_rva": 0x0BE65D0,
                "instructions": [list(item) for item in ADAPTER.ADAPTERS["motion-set-rotation-target"]["instructions"]],
            },
            layout,
            prefix,
            stores,
        )
        self.assertEqual(valid["external_output_attribution"], "layout-and-source-bound-controlled-path")
        self.assertEqual(valid["general_engine_semantics"], "unknown")
        self.assertNotIn("captures/private", json.dumps(valid, sort_keys=True))

    @unittest.skipUnless(PRIVATE_WINDOW.is_file(), "retained private adapter window is unavailable")
    def test_retained_window_decodes_to_bounded_normalized_adapters(self) -> None:
        result = ADAPTER.analyze_adapter_log(PRIVATE_WINDOW)
        self.assertEqual(result["status"], "adapter-attribution-closed-controlled-path")
        self.assertEqual(result["entry_adapter"]["size"], 15)
        self.assertEqual(result["target_adapter"]["size"], 18)
        self.assertEqual(result["entry_adapter"]["instructions"][-1][-1], "tail-rva-0xbe65b0")
        self.assertEqual(result["target_adapter"]["instructions"][-1][-1], "tail-rva-0xbe65d0")
        self.assertEqual(result["attribution"]["implementation_entry"]["R8"], "hkpMotion*+0x20")
        self.assertEqual(result["attribution"]["layout_binding"]["rotation_column_offsets"], [0, 16, 32])
        self.assertFalse(result["evaluator_admissible"])
        self.assertNotIn("payload", json.dumps(result, sort_keys=True))
        self.assertNotIn(str(PRIVATE_WINDOW), json.dumps(result, sort_keys=True))

    @unittest.skipUnless(PRIVATE_WINDOW.is_file(), "retained private adapter window is unavailable")
    def test_retained_window_hash_or_instruction_mutation_refuses(self) -> None:
        original_hash = ADAPTER.ADAPTERS["motion-set-rotation-entry"]["sha256"]
        original_instructions = ADAPTER.ADAPTERS["motion-set-rotation-entry"]["instructions"]
        ADAPTER.ADAPTERS["motion-set-rotation-entry"]["sha256"] = "0" * 64
        try:
            with self.assertRaises(ADAPTER.AdapterRefusal):
                ADAPTER.analyze_adapter_log(PRIVATE_WINDOW)
        finally:
            ADAPTER.ADAPTERS["motion-set-rotation-entry"]["sha256"] = original_hash
        altered = list(original_instructions)
        altered[-1] = (altered[-1][0], altered[-1][1], altered[-1][2], "tail-rva-0x1")
        ADAPTER.ADAPTERS["motion-set-rotation-entry"]["instructions"] = tuple(altered)
        try:
            with self.assertRaises(ADAPTER.AdapterRefusal):
                ADAPTER.analyze_adapter_log(PRIVATE_WINDOW)
        finally:
            ADAPTER.ADAPTERS["motion-set-rotation-entry"]["instructions"] = original_instructions


if __name__ == "__main__":
    unittest.main()
