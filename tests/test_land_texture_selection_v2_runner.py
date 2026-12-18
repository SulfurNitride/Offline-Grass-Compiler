"""Offline admission and launch-boundary tests for the LAND v2 runner."""

from __future__ import annotations

import hashlib
import io
import importlib.util
import itertools
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import time
from unittest.mock import patch
import unittest


ROOT = Path(__file__).resolve().parents[1]


def load(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


RUNNER = load(ROOT / "tools" / "run_land_texture_selection_v2.py", "land_runner_admission")
NORMALIZER = load(ROOT / "tools" / "normalize_land_texture_selection_v2.py", "land_runner_normalizer")
CONTRACT = load(ROOT / "tools" / "land_texture_selection_experiment_v2.py", "land_runner_contract")


class LandRunnerAdmissionTests(unittest.TestCase):
    @staticmethod
    def _steam_inputs(root: Path) -> tuple[Path, Path, str, str, int, int]:
        source64 = root / "steamclient64.so"
        source32 = root / "steamclient32.so"
        source64.write_bytes(b"synthetic-64-steam-client")
        source32.write_bytes(b"synthetic-32-steam-client")
        source64.chmod(0o600)
        source32.chmod(0o600)
        return (
            source64,
            source32,
            hashlib.sha256(source64.read_bytes()).hexdigest(),
            hashlib.sha256(source32.read_bytes()).hexdigest(),
            source64.stat().st_size,
            source32.stat().st_size,
        )

    def test_private_steam_clients_stage_exact_home_paths_and_revalidate(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            home = root / "home"
            home.mkdir(mode=0o700)
            source64, source32, hash64, hash32, size64, size32 = self._steam_inputs(root)
            staged = RUNNER.stage_private_steam_clients(
                home, source64, hash64, source32, hash32, size64, size32
            )
            self.assertEqual(staged["status"], "private-steamclient-staged-no-launch")
            self.assertEqual(
                (home / ".steam" / "sdk64" / "steamclient.so").read_bytes(),
                source64.read_bytes(),
            )
            self.assertEqual(
                (home / ".steam" / "sdk32" / "steamclient.so").read_bytes(),
                source32.read_bytes(),
            )
            for directory in (home, home / ".steam", home / ".steam" / "sdk64", home / ".steam" / "sdk32"):
                self.assertEqual(directory.stat().st_mode & 0o777, 0o700)
            for client in (home / ".steam" / "sdk64" / "steamclient.so", home / ".steam" / "sdk32" / "steamclient.so"):
                self.assertEqual(client.stat().st_mode & 0o777, 0o600)
            checked = RUNNER.validate_private_steam_clients(
                home, hash64, hash32, size64, size32
            )
            self.assertEqual(checked["steamclient64"]["size"], size64)
            self.assertEqual(checked["steamclient32"]["size"], size32)

    def test_private_steam_client_admission_refuses_missing_wrong_size_hash_and_symlink_sources(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source64, source32, hash64, hash32, size64, size32 = self._steam_inputs(root)
            cases = (
                ("missing", root / "missing-64.so", source32, hash64, hash32, size64, size32),
                ("wrong-size", source64, source32, hash64, hash32, size64 + 1, size32),
                ("wrong-hash", source64, source32, "0" * 64, hash32, size64, size32),
            )
            for name, candidate64, candidate32, candidate_hash64, candidate_hash32, candidate_size64, candidate_size32 in cases:
                with self.subTest(name=name):
                    home = root / f"home-{name}"
                    home.mkdir(mode=0o700)
                    with self.assertRaises(ValueError):
                        RUNNER.stage_private_steam_clients(
                            home,
                            candidate64,
                            candidate_hash64,
                            candidate32,
                            candidate_hash32,
                            candidate_size64,
                            candidate_size32,
                        )
                    self.assertTrue((home / ".steam" / "sdk64").is_dir())
                    self.assertTrue((home / ".steam" / "sdk32").is_dir())
            symlink = root / "steamclient64-link.so"
            symlink.symlink_to(source64)
            home = root / "home-symlink"
            home.mkdir(mode=0o700)
            with self.assertRaises(ValueError):
                RUNNER.stage_private_steam_clients(
                    home, symlink, hash64, source32, hash32, size64, size32
                )
            self.assertTrue((home / ".steam" / "sdk64").is_dir())
            self.assertTrue((home / ".steam" / "sdk32").is_dir())

    def test_private_steam_client_destination_collisions_symlinks_and_mutations_refuse(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source64, source32, hash64, hash32, size64, size32 = self._steam_inputs(root)
            collision_home = root / "collision-home"
            collision_home.mkdir(mode=0o700)
            (collision_home / ".steam").mkdir(mode=0o700)
            with self.assertRaises(ValueError):
                RUNNER.stage_private_steam_clients(
                    collision_home, source64, hash64, source32, hash32, size64, size32
                )
            symlink_home = root / "symlink-home"
            symlink_home.mkdir(mode=0o700)
            target = root / "steam-target"
            target.mkdir(mode=0o700)
            (symlink_home / ".steam").symlink_to(target, target_is_directory=True)
            with self.assertRaises(ValueError):
                RUNNER.stage_private_steam_clients(
                    symlink_home, source64, hash64, source32, hash32, size64, size32
                )

            home = root / "mutation-home"
            home.mkdir(mode=0o700)
            RUNNER.stage_private_steam_clients(
                home, source64, hash64, source32, hash32, size64, size32
            )
            staged64 = home / ".steam" / "sdk64" / "steamclient.so"
            staged64.write_bytes(b"post-stage mutation")
            with self.assertRaises(ValueError):
                RUNNER.validate_private_steam_clients(
                    home, hash64, hash32, size64, size32
                )

            replaced = root / "replaced-home"
            replaced.mkdir(mode=0o700)
            RUNNER.stage_private_steam_clients(
                replaced, source64, hash64, source32, hash32, size64, size32
            )
            saved = root / "saved-home"
            replaced.rename(saved)
            replaced.mkdir(mode=0o700)
            with self.assertRaises(ValueError):
                RUNNER.validate_private_steam_clients(
                    replaced, hash64, hash32, size64, size32
                )

    def test_private_steam_client_source_mutation_preserves_failure_residue(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source64, source32, hash64, hash32, size64, size32 = self._steam_inputs(root)
            home = root / "home"
            home.mkdir(mode=0o700)
            original = RUNNER._source_descriptor_bound

            def mutate_after_open(*args, **kwargs):
                result = original(*args, **kwargs)
                if args[0] == source64:
                    source64.write_bytes(b"changed during bounded copy")
                return result

            with patch.object(RUNNER, "_source_descriptor_bound", side_effect=mutate_after_open):
                with self.assertRaises(ValueError):
                    RUNNER.stage_private_steam_clients(
                        home, source64, hash64, source32, hash32, size64, size32
                    )
            self.assertTrue((home / ".steam" / "sdk64" / "steamclient.so").is_file())
            self.assertTrue((home / ".steam" / "sdk32").is_dir())

    def test_private_steam_client_failure_preserves_replaced_directories(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source64, source32, hash64, hash32, size64, size32 = self._steam_inputs(root)
            original_copy = RUNNER._copy_exclusive
            replacement_targets = (
                ("steam", source64),
                ("sdk64", source64),
                ("sdk32", source32),
            )
            for target_name, failing_source in replacement_targets:
                with self.subTest(target=target_name):
                    home = root / f"home-replacement-{target_name}"
                    home.mkdir(mode=0o700)

                    def replace_and_fail(source, destination_name, parent_fd, *args, **kwargs):
                        if source == failing_source:
                            target = home / ".steam"
                            if target_name in {"sdk64", "sdk32"}:
                                target = target / target_name
                            saved = root / f"saved-{target_name}"
                            target.rename(saved)
                            target.mkdir(mode=0o700)
                            raise ValueError("forced failure after directory replacement")
                        return original_copy(
                            source, destination_name, parent_fd, *args, **kwargs
                        )

                    with patch.object(
                        RUNNER, "_copy_exclusive", side_effect=replace_and_fail
                    ), patch.object(
                        RUNNER.os, "unlink", side_effect=AssertionError("staging cleanup unlink")
                    ), patch.object(
                        RUNNER.os, "rmdir", side_effect=AssertionError("staging cleanup rmdir")
                    ), self.assertRaises(ValueError):
                        RUNNER.stage_private_steam_clients(
                            home, source64, hash64, source32, hash32, size64, size32
                        )
                    replacement = home / ".steam"
                    if target_name in {"sdk64", "sdk32"}:
                        replacement = replacement / target_name
                    self.assertTrue(replacement.is_dir())
                    self.assertEqual(list(replacement.iterdir()), [])

            normal_home = root / "home-normal-failure"
            normal_home.mkdir(mode=0o700)

            def fail_copy(*args, **kwargs):
                raise ValueError("forced normal staging failure")

            with patch.object(
                RUNNER, "_copy_exclusive", side_effect=fail_copy
            ), patch.object(
                RUNNER.os, "unlink", side_effect=AssertionError("staging cleanup unlink")
            ), patch.object(
                RUNNER.os, "rmdir", side_effect=AssertionError("staging cleanup rmdir")
            ):
                with self.assertRaises(ValueError):
                    RUNNER.stage_private_steam_clients(
                        normal_home, source64, hash64, source32, hash32, size64, size32
                    )
            self.assertTrue((normal_home / ".steam" / "sdk64").is_dir())
            self.assertTrue((normal_home / ".steam" / "sdk32").is_dir())

    def test_new_child_dir_failure_leaves_same_name_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            parent = root / "parent"
            parent.mkdir(mode=0o700)
            parent_fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY)
            def replace_then_fail(parent_fd_arg, name, label, **kwargs):
                created = parent / name
                created.rename(root / "original-created")
                created.mkdir(mode=0o700)
                raise ValueError("forced child-open failure")

            try:
                with patch.object(
                    RUNNER, "_safe_child_dir", side_effect=replace_then_fail
                ), patch.object(
                    RUNNER.os, "unlink", side_effect=AssertionError("staging cleanup unlink")
                ), patch.object(
                    RUNNER.os, "rmdir", side_effect=AssertionError("staging cleanup rmdir")
                ), self.assertRaises(ValueError):
                    RUNNER._new_child_dir(parent_fd, "created", "test-child")
                self.assertTrue((parent / "created").is_dir())
                self.assertEqual(list((parent / "created").iterdir()), [])
                self.assertTrue((root / "original-created").is_dir())
            finally:
                os.close(parent_fd)

    def test_environment_contract_is_exact_and_path_free(self) -> None:
        values = RUNNER.environment_contract("run-02")
        self.assertEqual(values["GRASS_ORACLE_MODE"], "land-texture-v2")
        self.assertEqual(values["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE"], "120978")
        self.assertEqual(values["GRASS_ORACLE_LAND_TEXTURE_ROLE"], "run-02")
        self.assertEqual(values["GRASS_ORACLE_LAND_TEXTURE_RUN_ID"], "run-02")
        encoded = json.dumps(values, sort_keys=True)
        self.assertNotIn("/", encoded)
        self.assertNotIn("0x", encoded)
        for bad in ("run-00", "run-04", "run-1", "run-01\n"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                RUNNER.environment_contract(bad)

    def test_identity_admission_binds_game_loader_dll_and_private_address_file(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game = root / "game"
            game.mkdir(mode=0o700)
            (game / "Data").mkdir(mode=0o700)
            exe = game / "SkyrimSE.exe"
            loader = game / "skse64_loader.exe"
            dll = root / "GrassOracle.dll"
            address = root / "versionlib.bin"
            for path, content in (
                (exe, b"audited-executable"),
                (loader, b"audited-skse-loader"),
                (dll, b"audited-release-dll"),
                (address, b"private-address-library"),
            ):
                path.write_bytes(content)
                path.chmod(0o600)
            hashes = [hashlib.sha256(path.read_bytes()).hexdigest() for path in (exe, loader, dll, address)]
            result = RUNNER.validate_input_identities(
                game, hashes[0], hashes[1], dll, hashes[2], address, hashes[3]
            )
            self.assertEqual(result["game_exe"]["sha256"], hashes[0])
            self.assertEqual(result["skse_loader"]["size"], len(b"audited-skse-loader"))
            address.write_bytes(b"changed")
            with self.assertRaises(ValueError):
                RUNNER.validate_input_identities(
                    game, hashes[0], hashes[1], dll, hashes[2], address, hashes[3]
                )
            address.write_bytes(b"private-address-library")
            (game / "Data").chmod(0o777)
            with self.assertRaises(ValueError):
                RUNNER.validate_input_identities(
                    game, hashes[0], hashes[1], dll, hashes[2], address, hashes[3]
                )

    def test_activation_is_exact_owner_only_and_exclusive(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            activation_parent = root / "AppData" / "Local" / "Skyrim Special Edition"
            activation_parent.mkdir(mode=0o700, parents=True)
            activation = activation_parent / "Plugins.txt"
            result = RUNNER.stage_activation_file(activation)
            self.assertEqual(result["method"], RUNNER.ACTIVATION_METHOD)
            self.assertEqual(activation.read_bytes(), RUNNER.activation_contents())
            self.assertEqual(activation.stat().st_mode & 0o777, 0o600)
            with self.assertRaises(ValueError):
                RUNNER.stage_activation_file(activation)

    def test_stage_binds_address_library_when_requested(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            overlay = root / "overlay"
            (overlay / "Data" / "SKSE" / "Plugins").mkdir(mode=0o700, parents=True)
            dll = root / "GrassOracle.dll"
            address = root / "versionlib.bin"
            dll.write_bytes(b"release")
            address.write_bytes(b"address-library")
            dll.chmod(0o600)
            address.chmod(0o600)
            result = RUNNER.stage(
                overlay,
                dll,
                hashlib.sha256(dll.read_bytes()).hexdigest(),
                address_library=address,
                address_library_hash=hashlib.sha256(address.read_bytes()).hexdigest(),
            )
            self.assertIn("versionlib-1-6-1170-0.bin", result["stage_layout"])
            self.assertEqual(
                (overlay / "Data" / "SKSE" / "Plugins" / "versionlib-1-6-1170-0.bin").read_bytes(),
                address.read_bytes(),
            )

    def test_stage_failure_preserves_partial_owner_only_files(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            overlay = root / "overlay"
            plugins = overlay / "Data" / "SKSE" / "Plugins"
            plugins.mkdir(mode=0o700, parents=True)
            dll = root / "GrassOracle.dll"
            address = root / "versionlib.bin"
            dll.write_bytes(b"release")
            address.write_bytes(b"address-library")
            dll.chmod(0o600)
            address.chmod(0o600)
            with patch.object(
                RUNNER.os, "unlink", side_effect=AssertionError("staging cleanup unlink")
            ), patch.object(
                RUNNER.os, "rmdir", side_effect=AssertionError("staging cleanup rmdir")
            ), self.assertRaises(ValueError):
                RUNNER.stage(
                    overlay,
                    dll,
                    hashlib.sha256(dll.read_bytes()).hexdigest(),
                    address_library=address,
                    address_library_hash="0" * 64,
                )
            for output in (
                overlay / "Data" / RUNNER.ESP_NAME,
                plugins / RUNNER.DLL_NAME,
                plugins / "versionlib-1-6-1170-0.bin",
            ):
                self.assertTrue(output.is_file())
                self.assertEqual(output.stat().st_mode & 0o777, 0o600)

    def test_staged_launch_surface_is_held_and_replacement_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game = root / "game"
            (game / "Data").mkdir(mode=0o700, parents=True)
            exe = game / "SkyrimSE.exe"
            loader = game / "skse64_loader.exe"
            exe.write_bytes(b"audited executable")
            loader.write_bytes(b"audited loader")
            exe.chmod(0o600)
            loader.chmod(0o600)
            overlay = root / "overlay"
            (overlay / "Data" / "SKSE" / "Plugins").mkdir(mode=0o700, parents=True)
            (overlay / "SkyrimSE.exe").symlink_to(exe)
            (overlay / "skse64_loader.exe").symlink_to(loader)
            dll = root / "GrassOracle.dll"
            address = root / "versionlib.bin"
            dll.write_bytes(b"release")
            address.write_bytes(b"address")
            dll.chmod(0o600)
            address.chmod(0o600)
            RUNNER.stage(
                overlay,
                dll,
                hashlib.sha256(dll.read_bytes()).hexdigest(),
                address_library=address,
                address_library_hash=hashlib.sha256(address.read_bytes()).hexdigest(),
            )
            prefix = root / "prefix"
            activation = prefix / "drive_c" / "users" / "steamuser" / "AppData" / "Local" / "Skyrim Special Edition" / "Plugins.txt"
            activation.parent.mkdir(mode=0o700, parents=True)
            RUNNER.stage_activation_file(activation)
            profile = root / "profile.py"
            launcher = root / "launcher.sh"
            profile.write_bytes(b"profile")
            launcher.write_bytes(b"launcher")
            profile.chmod(0o600)
            launcher.chmod(0o600)
            arguments = (
                overlay,
                game,
                prefix,
                activation,
                hashlib.sha256(exe.read_bytes()).hexdigest(),
                hashlib.sha256(loader.read_bytes()).hexdigest(),
                RUNNER.contract.ARTIFACT_SHA256,
                hashlib.sha256(dll.read_bytes()).hexdigest(),
                hashlib.sha256(address.read_bytes()).hexdigest(),
                profile,
                hashlib.sha256(profile.read_bytes()).hexdigest(),
                launcher,
                hashlib.sha256(launcher.read_bytes()).hexdigest(),
            )
            # The actual controlled Gamescope is read and hashed only; it is
            # never executed by this test.
            arguments += (
                Path("/usr/bin/gamescope"),
                "b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082",
            )
            result = RUNNER.validate_staged_overlay(*arguments)
            self.assertEqual(result["status"], "staged-launch-surface-ready-no-launch")
            self.assertNotIn(str(root), json.dumps(result, sort_keys=True))
            (overlay / "Data" / "SKSE" / "Plugins" / RUNNER.DLL_NAME).write_bytes(b"tampered")
            with self.assertRaises(ValueError):
                RUNNER.validate_staged_overlay(*arguments)

    def test_launch_rejects_every_identity_override_without_runtime_admission(self) -> None:
        script = ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh"
        options = (
            ("--game-root", "/tmp/foreign-game"),
            ("--game-exe-sha256", "0" * 64),
            ("--skse-loader-sha256", "0" * 64),
            ("--dll", "/tmp/foreign-dll"),
            ("--dll-sha256", "0" * 64),
            ("--address-library", "/tmp/foreign-address"),
            ("--address-library-sha256", "0" * 64),
        )
        for option, value in options:
            with self.subTest(option=option):
                completed = subprocess.run(
                    [
                        str(script),
                        "run-01",
                        "/tmp/land-v2-capture-never-created",
                        "--launch",
                        "--runtime-root",
                        "/tmp/land-v2-runtime-never-created",
                        option,
                        value,
                    ],
                    cwd=ROOT,
                    env={"PATH": "/usr/bin:/bin", "HOSTILE_WRAPPER": "1"},
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    text=True,
                    check=False,
                )
                self.assertEqual(completed.returncode, 2)
                self.assertIn("rejects identity/path overrides", completed.stderr)

    def test_launch_admission_boundary_overwrites_hostile_scanner_without_runtime(self) -> None:
        script = ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh"
        runtime = Path(tempfile.gettempdir()) / f"ogc-land-admission-test-{os.getpid()}"
        runtime.unlink(missing_ok=True)
        completed = subprocess.run(
            [
                str(script),
                "run-01",
                "/tmp/land-v2-admission-capture-never-created",
                "--launch",
                "--runtime-root",
                str(runtime),
                "--admission-test",
            ],
            cwd=ROOT,
            env={
                "PATH": "/usr/bin:/bin",
                "observer_prefix_scan_tool": "/tmp/hostile-lowercase-scanner",
                "OBSERVER_PREFIX_SCAN_TOOL": "/tmp/hostile-uppercase-scanner",
                "GRASS_ORACLE_MODE": "foreign-mode",
                "MOD_MANAGER_STATE": "/tmp/foreign-mod-manager",
            },
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(completed.returncode, 0, completed.stderr)
        self.assertEqual(completed.stdout.strip(), "launch-admission-ready-no-runtime")
        self.assertNotIn("hostile", completed.stdout + completed.stderr)
        self.assertFalse(runtime.exists())

        conflicting = subprocess.run(
            [
                str(script),
                "run-01",
                "/tmp/land-v2-admission-capture-never-created",
                "--preflight",
                "--admission-test",
            ],
            cwd=ROOT,
            env={"PATH": "/usr/bin:/bin"},
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(conflicting.returncode, 2)
        self.assertIn("only valid with --launch", conflicting.stderr)

    def test_preflight_mode_is_process_free_with_hostile_environment(self) -> None:
        script = ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh"
        completed = subprocess.run(
            [str(script), "run-03", "ignored", "--preflight"],
            cwd=ROOT,
            env={
                "PATH": "/usr/bin:/bin",
                "LD_PRELOAD": "/tmp/foreign.so",
                "LD_LIBRARY_PATH": "/tmp/foreign-libs",
                "PYTHONPATH": "/tmp/foreign-python",
                "GRASS_ORACLE_MODE": "foreign-mode",
                "MOD_MANAGER_STATE": "/tmp/foreign-mod-manager",
            },
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(completed.returncode, 0)
        self.assertNotIn("foreign", completed.stdout)
        # The dynamic loader may report an unusable hostile LD_PRELOAD before
        # the shell can establish its deliberate child environment; this is
        # not a child contract leak.  The process-free command still succeeds.

    def test_stage_only_shell_path_stages_synthetic_overlay_without_runtime(self) -> None:
        script = ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh"
        private_root = ROOT / "runtime" / "private"
        destination = Path(tempfile.mkdtemp(prefix="land-v2-shell-", dir=private_root))
        address_fd, address_name = tempfile.mkstemp(prefix="land-v2-address-")
        os.close(address_fd)
        Path(address_name).chmod(0o600)
        try:
            address = Path(address_name)
            address.write_bytes(b"synthetic address library")
            (destination / "Data" / "SKSE" / "Plugins").mkdir(mode=0o700, parents=True)
            completed = subprocess.run(
                [
                    str(script), "run-03", "ignored", "--stage-only",
                    "--destination", str(destination),
                    "--address-library", str(address),
                    "--address-library-sha256",
                    hashlib.sha256(address.read_bytes()).hexdigest(),
                ],
                cwd=ROOT,
                env={"PATH": "/usr/bin:/bin", "GRASS_ORACLE_MODE": "foreign"},
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                check=False,
            )
            self.assertEqual(completed.returncode, 0, completed.stderr)
            self.assertIn("staged-no-launch", completed.stdout)
            self.assertTrue((destination / "Data" / RUNNER.ESP_NAME).is_file())
            self.assertFalse(
                (destination / "Data" / "SKSE" / "Plugins" / "NGIO-NG.dll").exists()
            )
        finally:
            shutil.rmtree(destination)
            Path(address_name).unlink(missing_ok=True)

    def test_exact_lock_serialization_is_process_free(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            lock = Path(temporary) / "native.lock"
            holder = subprocess.Popen(
                ["bash", "-c", "exec 9<>\"$1\"; flock -n 9; read -r _", "lock-holder", str(lock)],
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                for _ in range(40):
                    if lock.exists():
                        break
                    time.sleep(0.01)
                self.assertTrue(lock.exists())
                contender = subprocess.run(
                    ["flock", "-n", str(lock), "true"],
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    check=False,
                )
                self.assertNotEqual(contender.returncode, 0)
            finally:
                if holder.stdin is not None:
                    holder.stdin.write("release\n")
                    holder.stdin.flush()
                self.assertEqual(holder.wait(timeout=2), 0)
                for stream in (holder.stdin, holder.stdout, holder.stderr):
                    if stream is not None:
                        stream.close()

    def test_private_root_and_lock_admission_reject_writable_or_foreign_inputs(self) -> None:
        helper = ROOT / "scripts" / "observer-land-private-root.sh"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "private"
            root.mkdir(mode=0o700)
            command = f"""
set -euo pipefail
source {shlex.quote(str(helper))}
uid=$(id -u)
identity=$(observer_land_private_root_identity {shlex.quote(str(root))})
observer_land_private_root_is_safe {shlex.quote(str(root))} "$identity" "$uid"
chmod 777 {shlex.quote(str(root))}
changed_identity=$(observer_land_private_root_identity {shlex.quote(str(root))})
if observer_land_private_root_is_safe {shlex.quote(str(root))} "$changed_identity" "$uid"; then exit 11; fi
chmod 700 {shlex.quote(str(root))}
lock={shlex.quote(str(root / 'lock'))}
: > "$lock"
chmod 666 "$lock"
if observer_land_lock_is_safe "$lock" "$uid"; then exit 12; fi
chmod 600 "$lock"
observer_land_lock_is_safe "$lock" "$uid"
if observer_land_lock_is_safe "$lock" "$((uid + 1))"; then exit 13; fi
"""
            result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_lifecycle_admission_staging_failure_is_allowlisted(self) -> None:
        lifecycle = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
        completed = subprocess.run(
            [
                "bash", "-c",
                "source \"$1\"; observer_native_outcome_set_progress admission staging-failed; printf '%s:%s\\n' \"$OBSERVER_NATIVE_OUTCOME_STAGE\" \"$OBSERVER_NATIVE_OUTCOME_REASON\"; trap - EXIT INT TERM",
                "lifecycle-harness", str(lifecycle),
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(completed.returncode, 0, completed.stderr)
        self.assertEqual(completed.stdout.strip(), "admission:staging-failed")

    def test_hold_log_is_bounded_exclusive_and_path_free_in_metadata(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "private.log"
            destination = root / "held.log"
            source.write_bytes(b"logger text\n")
            source.chmod(0o600)
            result = RUNNER.hold_log(source, destination)
            self.assertEqual(result["status"], "held-private-no-launch")
            self.assertEqual(result["sha256"], hashlib.sha256(source.read_bytes()).hexdigest())
            self.assertEqual(destination.read_bytes(), source.read_bytes())
            with self.assertRaises(ValueError):
                RUNNER.hold_log(source, destination)

    def test_hold_log_cli_mode_does_not_fall_through_to_preflight(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "native.log"
            destination = root / "held.log"
            source.write_bytes(b"terminal candidate\n")
            source.chmod(0o600)
            stdout = type("StdoutSink", (), {"buffer": io.BytesIO()})()
            with patch.object(RUNNER.sys, "stdout", stdout):
                self.assertEqual(
                    RUNNER.main([
                        "--hold-log",
                        "--source", str(source),
                        "--destination", str(destination),
                    ]),
                    0,
                )
            self.assertEqual(destination.read_bytes(), source.read_bytes())

    def test_terminal_detection_accepts_complete_and_typed_refusal(self) -> None:
        spec, _ = CONTRACT.load_spec()
        common = {
            "schema": 2,
            "contract": CONTRACT.CONTRACT,
            "runtime_target": spec["runtime_target_label"],
            "fixture_sha256": spec["fixture_sha256"],
            "artifact_id": CONTRACT.ARTIFACT_ID,
            "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
            "run_id": "run-01",
            "role": "run-01",
            "repetition": 1,
            "native_execution": True,
        }
        complete = dict(common, event=NORMALIZER.TERMINAL_EVENT, status="complete", observation_count=25)
        self.assertEqual(NORMALIZER.detect_terminal(json.dumps(complete)), {"status": "complete", "run_id": "run-01", "repetition": 1})
        refused = dict(common, event=NORMALIZER.TERMINAL_EVENT, status="refused", observation_count=0, failure="task-budget-timeout")
        result = NORMALIZER.detect_terminal("logger prefix " + json.dumps(refused), "run-01")
        self.assertEqual(result["status"], "refused")
        self.assertEqual(result["failure"], "task-budget-timeout")
        with self.assertRaises(ValueError):
            NORMALIZER.detect_terminal(
                json.dumps({"event": NORMALIZER.OBSERVATION_EVENT}) + "\n" + json.dumps(refused)
            )
        refused["failure"] = "/private/path"
        with self.assertRaises(ValueError):
            NORMALIZER.detect_terminal(json.dumps(refused))

    def test_fixture_admission_failures_are_closed_and_identity_free(self) -> None:
        source = (ROOT / "src" / "LandTextureSelectionProbe.cpp").read_text()
        self.assertIn("dataHandler->LookupForm(localFormId, kPluginName)", source)
        self.assertIn("form->Is(T::FORMTYPE)", source)
        self.assertIn("form->GetLocalFormID() != localFormId", source)
        self.assertIn("firstSource != plugin", source)
        self.assertIn("form->sourceFiles.array", source)
        self.assertIn("sources->size() > 1u", source)
        self.assertIn("(*sources)[0]", source)
        self.assertNotIn("kMaximumSourceFiles", source)
        self.assertNotIn("GetFile(static_cast", source)
        self.assertIn("kAdditionalSource", source)
        current_codes = NORMALIZER.FIXTURE_ADMISSION_FAILURES
        self.assertTrue(current_codes)
        for code in current_codes:
            self.assertIn(code, source)
            self.assertNotIn("0x", code)
            self.assertNotIn("/", code)
        self.assertNotIn('Refuse("fixture-admission-refused")', source)

        spec, _ = CONTRACT.load_spec()
        common = {
            "schema": 2,
            "event": NORMALIZER.TERMINAL_EVENT,
            "contract": CONTRACT.CONTRACT,
            "runtime_target": spec["runtime_target_label"],
            "fixture_sha256": spec["fixture_sha256"],
            "artifact_id": CONTRACT.ARTIFACT_ID,
            "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
            "run_id": "run-01",
            "role": "run-01",
            "repetition": 1,
            "status": "refused",
            "observation_count": 0,
            "native_execution": True,
        }
        for code in current_codes:
            with self.subTest(failure=code):
                result = NORMALIZER.detect_terminal(
                    json.dumps(dict(common, failure=code)), "run-01"
                )
                self.assertEqual(result["failure"], code)
        for code in (
            "fixture-cell-14-lookup-refused",
            "fixture-cell-00-lookup-refused-0x400001",
            "fixture-land-00-parent-refused-/private",
            "fixture-runtime-pointer-0x123456-refused",
            "fixture-texture-k0-refused",
            "fixture-cell-00-refused",
            "fixture-texture-k0-lookup-refused-legacy",
            *NORMALIZER.HISTORICAL_FIXTURE_ADMISSION_FAILURES,
        ):
            with self.subTest(rejected_failure=code), self.assertRaises(ValueError):
                NORMALIZER.detect_terminal(
                    json.dumps(dict(common, failure=code)), "run-01"
                )

    def test_historical_terminal_requires_exact_digest_failure_and_run(self) -> None:
        spec, _ = CONTRACT.load_spec()
        common = {
            "schema": 2,
            "event": NORMALIZER.TERMINAL_EVENT,
            "contract": CONTRACT.CONTRACT,
            "runtime_target": spec["runtime_target_label"],
            "fixture_sha256": spec["fixture_sha256"],
            "artifact_id": CONTRACT.ARTIFACT_ID,
            "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
            "run_id": "run-01",
            "role": "run-01",
            "repetition": 1,
            "status": "refused",
            "observation_count": 0,
            "native_execution": True,
        }
        runner = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        self.assertNotIn("detect_historical_terminal", runner)
        self.assertNotIn("--historical", runner)
        expected_provenance = {
            "d25765914032c6f34f0828050ec274714e23fd1789ca7a9565544530c6ba99da":
                ("fixture-admission-refused", "run-01"),
            "1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11":
                ("fixture-worldspace-refused", "run-01"),
        }
        self.assertEqual(dict(NORMALIZER.HISTORICAL_TERMINAL_PROVENANCE), expected_provenance)
        self.assertFalse(
            NORMALIZER.REFUSAL_FAILURES & NORMALIZER.HISTORICAL_FIXTURE_ADMISSION_FAILURES
        )
        for failure in NORMALIZER.HISTORICAL_FIXTURE_ADMISSION_FAILURES:
            payload = json.dumps(dict(common, failure=failure), separators=(",", ":")).encode("ascii")
            with self.subTest(failure=failure):
                with self.assertRaises(ValueError):
                    NORMALIZER.detect_terminal(payload, "run-01")
                # A self-hashed synthetic legacy payload is not trusted by the
                # production map.
                with self.assertRaises(ValueError):
                    NORMALIZER.detect_historical_terminal(payload)
        synthetic = json.dumps(
            dict(common, failure="fixture-worldspace-refused"),
            separators=(",", ":"),
        ).encode("ascii")
        synthetic_digest = hashlib.sha256(synthetic).hexdigest()
        with patch.object(
            NORMALIZER,
            "HISTORICAL_TERMINAL_PROVENANCE",
            {synthetic_digest: ("fixture-worldspace-refused", "run-01")},
        ):
            result = NORMALIZER.detect_historical_terminal(synthetic)
            self.assertEqual(result["failure"], "fixture-worldspace-refused")
            with self.assertRaises(ValueError):
                NORMALIZER.detect_historical_terminal(
                    synthetic.replace(b"run-01", b"run-02")
                )
            with self.assertRaises(ValueError):
                NORMALIZER.detect_historical_terminal(
                    json.dumps(
                        dict(common, failure="fixture-admission-refused"),
                        separators=(",", ":"),
                    ).encode("ascii")
                )
        self.assertEqual(dict(NORMALIZER.HISTORICAL_TERMINAL_PROVENANCE), expected_provenance)

    def test_source_uses_exact_commonlib_source_array_semantics(self) -> None:
        source = (ROOT / "src" / "LandTextureSelectionProbe.cpp").read_text()
        pinned = (ROOT / "research" / "upstream" / "commonlibsse-ng" /
                  "include" / "RE" / "T" / "TESForm.h").read_text()
        self.assertIn("return array->back();", pinned)
        self.assertIn(
            "static_cast<std::uint32_t>(a_idx) >= array->size()", pinned
        )
        self.assertIn("auto* sources = form->sourceFiles.array;", source)
        missing = source.index("if (!sources || sources->empty())")
        override = source.index("if (sources->size() > 1u)")
        owner = source.index("auto* firstSource = (*sources)[0];")
        success = source.index("return { static_cast<T*>(form), RecordResolutionFailure::kNone }")
        self.assertLess(missing, override)
        self.assertLess(override, owner)
        self.assertLess(owner, success)
        self.assertNotIn("for (std::size_t index = 1u", source)

    def test_fixture_admission_vocabulary_matches_reachable_producer_set(self) -> None:
        spec, _ = CONTRACT.load_spec()
        case_count = len(spec["cases"])
        reachable_land_indexes = {
            index
            for index, case in enumerate(spec["cases"])
            if case["land"]["presence"] == "present"
        }
        # AdmitFixture also checks the guard-cell neighbor at kCaseCount, while
        # the fixture's index-11 case intentionally has no LAND record.
        reachable_land_indexes.add(case_count)
        self.assertEqual(
            tuple(sorted(reachable_land_indexes)),
            (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13),
        )
        expected = {
            "fixture-admission-internal-refused",
            "fixture-plugin-handler-refused",
            "fixture-plugin-lookup-refused",
            "fixture-plugin-identity-refused",
            "fixture-plugin-list-refused",
            "fixture-plugin-multiplicity-refused",
            "fixture-plugin-index-refused",
            "fixture-contract-refused",
        }
        expected |= {
            f"fixture-worldspace-{kind}-refused"
            for kind in ("lookup", "type", "local-id", "owner", "override")
        }
        expected |= {
            f"fixture-texture-{label}-{kind}-refused"
            for label in ("k0", "k1", "k2")
            for kind in ("lookup", "type", "local-id", "owner", "override")
        }
        expected |= {
            f"fixture-cell-{index:02d}-{kind}-refused"
            for index in range(case_count + 1)
            for kind in ("lookup", "type", "local-id", "owner", "override",
                         "coordinates", "exterior")
        }
        expected |= {
            f"fixture-land-{index:02d}-{kind}-refused"
            for index in sorted(reachable_land_indexes)
            for kind in ("lookup", "type", "local-id", "owner", "override",
                         "parent")
        }
        actual = NORMALIZER.FIXTURE_ADMISSION_FAILURES
        self.assertEqual(actual, expected)
        self.assertEqual(len(actual), 204)
        self.assertNotIn("fixture-land-11-lookup-refused", actual)
        self.assertNotIn("fixture-land-11-parent-refused", actual)

        spec, _ = CONTRACT.load_spec()
        common = {
            "schema": 2,
            "event": NORMALIZER.TERMINAL_EVENT,
            "contract": CONTRACT.CONTRACT,
            "runtime_target": spec["runtime_target_label"],
            "fixture_sha256": spec["fixture_sha256"],
            "artifact_id": CONTRACT.ARTIFACT_ID,
            "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
            "run_id": "run-01",
            "role": "run-01",
            "repetition": 1,
            "status": "refused",
            "observation_count": 0,
            "native_execution": True,
        }
        for code in (
            "fixture-land-11-lookup-refused",
            "fixture-land-11-parent-refused",
        ):
            with self.subTest(unreachable_failure=code), self.assertRaises(ValueError):
                NORMALIZER.detect_terminal(
                    json.dumps(dict(common, failure=code)), "run-01"
                )

    def test_normalizer_output_is_exclusive_owner_only(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "result.json"
            NORMALIZER.write_exclusive(output, b"{}\n")
            self.assertEqual(output.read_bytes(), b"{}\n")
            self.assertEqual(output.stat().st_mode & 0o777, 0o600)
            with self.assertRaises(ValueError):
                NORMALIZER.write_exclusive(output, b"{}\n")

    def test_dedicated_shell_runner_has_offline_boundary_and_shared_cleanup(self) -> None:
        source = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        self.assertIn("--preflight", source)
        self.assertIn("--stage-only", source)
        self.assertIn("--launch", source)
        self.assertIn("--admission-test", source)
        self.assertIn("launch-admission-ready-no-runtime", source)
        self.assertIn("initialize_land_lifecycle_tool_state", source)
        self.assertIn('observer_prefix_scan_tool="${project_root}/scripts/observer-prefix-process-scan.py"', source)
        self.assertLess(
            source.index('observer_prefix_scan_tool="${project_root}/scripts/observer-prefix-process-scan.py"'),
            source.index('OBSERVER_PREFIX_SCAN_TOOL="${observer_prefix_scan_tool}"'),
        )
        self.assertLess(source.index("if (( admission_test )); then"), source.index("observer_scope_bootstrap"))
        self.assertIn("observer-collision-runner-lifecycle.sh", source)
        self.assertIn("observer-collision-prelaunch-setup.sh", source)
        self.assertIn("GRASS_ORACLE_LAND_TEXTURE_ROLE", source)
        self.assertIn("Plugins.txt", source)
        self.assertIn("flock -n", source)
        self.assertIn("native_lock", source)
        self.assertIn("expected_wineserver_sha256", source)
        self.assertIn("expected_ntdll_windows_sha256", source)
        self.assertIn("steamclient64_size=46520512", source)
        self.assertIn("steamclient32_size=48880896", source)
        self.assertIn("--steamclient64-size", source)
        self.assertIn("--steamclient32-size", source)
        self.assertGreaterEqual(source.count("--validate-steam-client"), 4)
        self.assertLess(
            source.index("--validate-steam-client"),
            source.index("observer_collision_prelaunch_prefix_init"),
        )
        self.assertLess(
            source.index("observer_collision_prelaunch_registry_and_stage"),
            source.rindex("--validate-steam-client"),
        )
        self.assertIn("run cmd.exe /d /s /c", (ROOT / "scripts" / "observer-collision-prelaunch-setup.sh").read_text())
        self.assertNotIn('"runinprefix"', source)
        self.assertIn("stage destination must be an existing owner-only", source)
        self.assertIn("observer_runner_cleanup 0", source)
        self.assertIn("seq 1 180", source)
        self.assertIn("native-log-missing", source)
        self.assertIn('gamescope_bin="/usr/bin/gamescope"', source)
        self.assertIn("expected_gamescope_sha256", source)
        self.assertIn("proton_env=(env -i", source)
        self.assertIn('gamescope_env=("${proton_env[@]}")', source)
        self.assertIn('-- /usr/bin/bash "$headless_launcher"', source)
        self.assertNotIn(' -- "${proton_env[@]}" bash "$headless_launcher"', source)
        self.assertNotIn('command -v gamescope', source)
        self.assertLess(source.index('proton_env=(env -i'), source.index("observer_collision_prelaunch_prefix_init"))
        self.assertLess(source.index('source "${project_root}/scripts/observer-collision-runner-lifecycle.sh"'), source.index("observer_collision_prelaunch_prefix_init"))
        self.assertIn("observer_native_outcome_set_progress admission staging-failed", source)
        self.assertIn("observer_native_outcome_set_progress admission staged-surface-failed", source)
        self.assertIn("observer_native_outcome_set_progress native-log native-log-unreadable", source)
        self.assertIn("observer_native_outcome_set_progress native-log native-log-refused", source)
        self.assertIn("observer_native_outcome_set_progress publication publication-failed", source)
        self.assertIn("--validate-only", source)
        self.assertIn("--publish-validated", source)
        self.assertLess(source.index("terminal_payload=\"$(python3"), source.index("--publish-validated"))
        self.assertIn("native_lock_fd_identity", source)
        self.assertIn("observer-land-private-root.sh", source)
        self.assertIn("private_roots_still_held", source)
        lifecycle = (ROOT / "scripts" / "observer-collision-runner-lifecycle.sh").read_text()
        self.assertIn("admission:staging-failed", lifecycle)
        self.assertNotIn("pkill", source)
        self.assertNotIn("killall", source)
        self.assertLess(source.index("if [[ \"$mode\" == preflight ]]"), source.index("observer_scope_bootstrap"))
        self.assertLess(source.index("if [[ \"$mode\" == stage-only ]]"), source.index("observer_scope_bootstrap"))

    def test_gamescope_child_bridge_preserves_generated_display_and_allowlist(self) -> None:
        source = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        self.assertIn('gamescope_env=("${proton_env[@]}")', source)
        self.assertIn('observer_exec_without_sensitive_fds "${gamescope_env[@]}"', source)
        self.assertIn('-- /usr/bin/bash "$headless_launcher"', source)
        launch_tail = source[source.index('gamescope_env=("${proton_env[@]}")'):]
        self.assertNotIn(' -- "${proton_env[@]}"', launch_tail)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            fake_gamescope = root / "fake-gamescope.sh"
            fake_gamescope.write_text(
                "#!/usr/bin/env bash\n"
                "set -euo pipefail\n"
                "while [[ $# -gt 0 && $1 != -- ]]; do shift; done\n"
                "[[ $# -gt 0 ]] || exit 41\n"
                "shift\n"
                "export DISPLAY=gamescope-display\n"
                "export WAYLAND_DISPLAY=wayland-gamescope\n"
                "export GAMESCOPE_WAYLAND_DISPLAY=gamescope-wayland\n"
                "exec \"$@\"\n",
                encoding="ascii",
            )
            fake_gamescope.chmod(0o700)
            fake_child = root / "fake-child.sh"
            fake_child.write_text(
                "#!/usr/bin/env bash\n"
                "set -euo pipefail\n"
                "[[ \"${DISPLAY:-}\" == gamescope-display ]]\n"
                "[[ \"${WAYLAND_DISPLAY:-}\" == wayland-gamescope ]]\n"
                "[[ \"${GAMESCOPE_WAYLAND_DISPLAY:-}\" == gamescope-wayland ]]\n"
                "[[ \"${GRASS_ORACLE_MODE:-}\" == land-texture-v2 ]]\n"
                "[[ \"${OGC_SELECTED_PROTON_PROFILE_ID:-}\" == ogc.selected-proton-10.0-5-input-v1 ]]\n"
                "[[ \"${OUTER_HOSTILE_SENTINEL+x}\" != x ]]\n"
                "[[ ! -e \"/proc/self/fd/$1\" ]]\n",
                encoding="ascii",
            )
            fake_child.chmod(0o700)
            command = f"""\
set -euo pipefail
source {shlex.quote(str(ROOT / 'scripts' / 'observer-process-lifecycle.sh'))}
proton_env=(env -i HOME={shlex.quote(str(root / 'home'))} USER=steamuser LOGNAME=steamuser PATH=/usr/bin:/bin LC_ALL=C LANG=C TERM=dumb SHELL=/bin/bash GRASS_ORACLE_MODE=land-texture-v2 OGC_SELECTED_PROTON_PROFILE_ID=ogc.selected-proton-10.0-5-input-v1)
gamescope_env=("${{proton_env[@]}}")
exec {{sensitive_fd}}<"{root}"
observer_register_sensitive_fd "${{sensitive_fd}}"
OUTER_HOSTILE_SENTINEL=hostile observer_exec_without_sensitive_fds "${{gamescope_env[@]}}" {shlex.quote(str(fake_gamescope))} -- /usr/bin/bash {shlex.quote(str(fake_child))} "${{sensitive_fd}}"
"""
            result = subprocess.run(
                ["bash", "-c", command],
                cwd=ROOT,
                env={"PATH": "/usr/bin:/bin", "OUTER_HOSTILE_SENTINEL": "hostile"},
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_historical_v2_land_artifact_pin_remains_intact(self) -> None:
        expected_hash = "b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a"
        runner = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        self.assertIn('build/validation-win-land-v2/GrassOracle.dll', runner)
        self.assertIn(f'dll_sha256="{expected_hash}"', runner)
        artifact = ROOT / "build" / "validation-win-land-v2" / "GrassOracle.dll"
        if not artifact.is_file() or artifact.is_symlink():
            self.skipTest("dedicated LAND artifact has not been built")
        self.assertEqual(hashlib.sha256(artifact.read_bytes()).hexdigest(), expected_hash)
        pe = subprocess.run(
            ["file", str(artifact)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(pe.returncode, 0, pe.stderr)
        self.assertIn("PE32+", pe.stdout)
        strings = subprocess.run(
            ["strings", "-a", str(artifact)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        self.assertEqual(strings.returncode, 0, strings.stderr)
        self.assertIn("0.3.70", strings.stdout)
        self.assertIn("LAND texture v2 probe active", strings.stdout)
        self.assertIn("land-texture-observation-v2", strings.stdout)

    def test_python_cli_rejects_every_conflicting_mode_pair(self) -> None:
        modes = ("--preflight", "--stage-only", "--fixture-only", "--activation-only", "--hold-log", "--validate-staged-overlay", "--validate-regular")
        for left, right in itertools.combinations(modes, 2):
            with self.subTest(left=left, right=right):
                self.assertEqual(RUNNER.main([left, right]), 2)


if __name__ == "__main__":
    unittest.main()
