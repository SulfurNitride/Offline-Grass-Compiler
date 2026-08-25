from __future__ import annotations

import hashlib
import importlib.util
import os
import stat
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools" / "attest_selected_proton_profile.py"
RUNNER = ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh"


def load_tool():
    spec = importlib.util.spec_from_file_location("selected_proton_profile", TOOL)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load selected Proton profile tool")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


PROFILE = load_tool()


class SelectedProtonProfileTests(unittest.TestCase):
    def fixture(self):
        temporary = tempfile.TemporaryDirectory()
        root = Path(temporary.name)
        values = {
            "proton_script": b"proton-script\n",
            "wineserver": b"wineserver\n",
            "wine64": b"wine64\n",
            "ntdll_unix": b"unix-ntdll\n",
            "ntdll_windows": b"windows-ntdll\n",
        }
        paths: dict[str, str] = {}
        hashes: dict[str, str] = {}
        for name, value in values.items():
            path = root / name
            path.write_bytes(value)
            os.chmod(path, 0o600)
            paths[name] = str(path)
            hashes[name] = hashlib.sha256(value).hexdigest()
        digest = PROFILE.profile_digest(hashes)
        return temporary, root, paths, hashes, digest

    def attest(self, paths, hashes, digest):
        return PROFILE._open_and_attest(
            paths,
            expected_hashes=hashes,
            expected_profile_id=PROFILE.PROFILE_ID,
            expected_profile_digest=digest,
            enforce_public_contract=False,
        )

    def close(self, descriptors):
        for _, fd in descriptors:
            os.close(fd)

    def test_valid_profile_is_bounded_and_hashes_all_five_inputs(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            descriptors, observed = self.attest(paths, hashes, digest)
            try:
                self.assertEqual(observed, hashes)
                self.assertEqual(len(descriptors), 5)
                self.assertTrue(all(stat.S_ISREG(os.fstat(fd).st_mode) for _, fd in descriptors))
            finally:
                self.close(descriptors)
        finally:
            temporary.cleanup()

    def test_symlink_is_rejected_before_open(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            target = Path(paths["wine64"])
            replacement = root / "wine64-target"
            replacement.write_bytes(target.read_bytes())
            target.unlink()
            target.symlink_to(replacement)
            with self.assertRaises(PROFILE.ProfileError):
                self.attest(paths, hashes, digest)
        finally:
            temporary.cleanup()

    def test_huge_input_is_rejected_by_size_cap(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            huge = Path(paths["ntdll_windows"])
            with huge.open("r+b") as stream:
                stream.truncate(PROFILE.MAX_INPUT_BYTES + 1)
            with self.assertRaisesRegex(PROFILE.ProfileError, "bounded profile input size"):
                self.attest(paths, hashes, digest)
        finally:
            temporary.cleanup()

    def test_wrong_digest_and_in_place_mutation_refuse(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            wrong = dict(hashes)
            wrong["wine64"] = "0" * 64
            with self.assertRaises(PROFILE.ProfileError):
                self.attest(paths, wrong, digest)
            Path(paths["wine64"]).write_bytes(b"mutated\n")
            with self.assertRaises(PROFILE.ProfileError):
                self.attest(paths, hashes, digest)
        finally:
            temporary.cleanup()

    def test_namespace_replacement_after_hash_refuses(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            original_stat = PROFILE.os.stat
            replacement_done = False
            target = Path(paths["ntdll_unix"])
            replacement = root / "replacement"
            replacement.write_bytes(target.read_bytes())

            def replacing_stat(path, *args, **kwargs):
                nonlocal replacement_done
                result = original_stat(path, *args, **kwargs)
                if path == paths["ntdll_unix"] and not replacement_done:
                    replacement_done = True
                    os.replace(replacement, target)
                return result

            with mock.patch.object(PROFILE.os, "stat", side_effect=replacing_stat):
                with self.assertRaises(PROFILE.ProfileError):
                    self.attest(paths, hashes, digest)
        finally:
            temporary.cleanup()

    def test_public_contract_rejects_wrong_digest_without_weakening_fixture_gate(self):
        temporary, root, paths, hashes, digest = self.fixture()
        try:
            with self.assertRaises(PROFILE.ProfileError):
                PROFILE._open_and_attest(
                    paths, expected_hashes=hashes,
                    expected_profile_id=PROFILE.PROFILE_ID,
                    expected_profile_digest="0" * 64,
                )
            with self.assertRaises(PROFILE.ProfileError):
                PROFILE._open_and_attest(
                    paths, expected_hashes=hashes,
                    expected_profile_id="wrong-profile",
                    expected_profile_digest=PROFILE.PROFILE_DIGEST,
                )
        finally:
            temporary.cleanup()

    def test_all_five_attested_descriptors_survive_exec(self):
        temporary, root, paths, hashes, digest = self.fixture()
        descriptors = []
        try:
            descriptors, observed = self.attest(paths, hashes, digest)
            self.assertEqual(observed, hashes)
            for _, fd in descriptors:
                self.assertTrue(os.get_inheritable(fd))
            child = (
                "import os, sys\n"
                "values = sys.argv[1:]\n"
                "for index in range(0, len(values), 2):\n"
                "    fd = int(values[index])\n"
                "    expected = bytes.fromhex(values[index + 1])\n"
                "    os.lseek(fd, 0, os.SEEK_SET)\n"
                "    actual = os.read(fd, len(expected) + 1)\n"
                "    if actual != expected:\n"
                "        raise SystemExit(1)\n"
            )
            arguments: list[str] = []
            for name, fd in descriptors:
                arguments.extend((str(fd), Path(paths[name]).read_bytes().hex()))
            child_result = subprocess.run(
                [sys.executable, "-c", child, *arguments],
                close_fds=False, check=False, capture_output=True, text=True,
            )
            self.assertEqual(child_result.returncode, 0, child_result.stderr)
        finally:
            self.close(descriptors)
            temporary.cleanup()

    def test_descriptor_inheritance_failure_closes_new_fd(self):
        temporary, root, paths, hashes, digest = self.fixture()
        closed: list[int] = []
        original_close = PROFILE.os.close

        def tracked_close(fd: int) -> None:
            closed.append(fd)
            original_close(fd)

        try:
            with mock.patch.object(PROFILE.os, "set_inheritable", side_effect=OSError("blocked")), \
                    mock.patch.object(PROFILE.os, "close", side_effect=tracked_close):
                with self.assertRaises(PROFILE.ProfileError):
                    self.attest(paths, hashes, digest)
            self.assertTrue(closed)
        finally:
            temporary.cleanup()

    def test_runner_uses_fd_profile_wrapper_before_each_proton_use(self):
        source = RUNNER.read_text(encoding="utf-8")
        tool = TOOL.name
        self.assertIn(tool, source)
        self.assertIn("O_NOFOLLOW", PROFILE.__doc__ + TOOL.read_text(encoding="utf-8"))
        self.assertIn("MAX_INPUT_BYTES", TOOL.read_text(encoding="utf-8"))
        self.assertIn("os.fstat(fd)", TOOL.read_text(encoding="utf-8"))
        self.assertIn("os.execv(paths[\"proton_script\"]", TOOL.read_text(encoding="utf-8"))
        first_verify = source.index("verify_proton_inputs()")
        prefix = source.index("observer_run_tagged_helper prefix-initialization")
        registry = source.index("write_registry_and_verify ||")
        launch = source.index('"${gamescope_bin}" --backend headless')
        self.assertLess(first_verify, prefix)
        self.assertLess(prefix, registry)
        self.assertLess(registry, launch)
        self.assertIn('"${profile_attestor:-${proton_bin}}"', source)
        self.assertIn('bash "${launcher}" "${profile_attestor}"', source)


if __name__ == "__main__":
    unittest.main()
