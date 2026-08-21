#!/usr/bin/env python3
"""Synthetic containment and identity tests for the REFR runner helpers."""

from __future__ import annotations

import hashlib
import os
import json
import stat
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(TOOLS))
import refr_transform_runner_security as security  # noqa: E402


class RefrTransformRunnerContainmentTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.private = self.root / "private"
        self.private.mkdir(mode=0o700)
        os.chmod(self.private, 0o700)

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write(self, path: Path, value: bytes = b"fixture") -> str:
        path.write_bytes(value)
        os.chmod(path, 0o600)
        return hashlib.sha256(value).hexdigest()

    def documents(self) -> Path:
        documents = self.private / "Documents"
        documents.mkdir(mode=0o700, exist_ok=True)
        os.chmod(documents, 0o700)
        return documents

    def private_tree(self, *parts: str) -> Path:
        path = self.documents()
        for part in parts:
            path /= part
            path.mkdir(mode=0o700, exist_ok=True)
            os.chmod(path, 0o700)
        return path

    def test_hardlink_symlink_and_unsafe_mode_rejected(self) -> None:
        source = self.private / "source.bin"
        digest = self.write(source)
        os.link(source, self.private / "hardlink.bin")
        with self.assertRaisesRegex(ValueError, "hardlinked"):
            security.require_private_file(self.private / "hardlink.bin")

        os.symlink(source, self.private / "link.bin")
        with self.assertRaisesRegex(ValueError, "symlink"):
            security.require_private_file(self.private / "link.bin")
        (self.private / "hardlink.bin").unlink()

        os.chmod(source, 0o640)
        with self.assertRaisesRegex(ValueError, "owner-only"):
            security.require_private_file(source)
        os.chmod(source, 0o600)
        identity = security.require_private_file(source, expected_sha256=digest)
        self.assertEqual(identity.inode, source.stat().st_ino)

    def test_identity_and_hash_swap_rejected(self) -> None:
        source = self.private / "source.bin"
        digest = self.write(source, b"before")
        identity = security.require_private_file(source)
        source.write_bytes(b"after")
        with self.assertRaisesRegex(ValueError, "identity changed"):
            security.require_private_file(source, expected=identity)
        os.chmod(source, 0o600)
        with self.assertRaisesRegex(ValueError, "hash changed"):
            security.require_private_file(source, expected_sha256=digest)

    def test_secure_copy_and_output_containment(self) -> None:
        source = self.root / "SkyrimSE.exe"
        value = b"immutable executable snapshot"
        digest = self.write(source, value)
        source_identity = security.require_private_file(source, owner_only=False)
        destination = self.private / "SkyrimSE.exe"
        copied = security.secure_copy(
            source, destination, self.private, source_identity, digest
        )
        self.assertEqual(destination.read_bytes(), value)
        self.assertEqual(copied.inode, destination.stat().st_ino)
        self.assertEqual(stat.S_IMODE(destination.stat().st_mode), 0o600)

        outside = self.root / "outside"
        outside.mkdir(mode=0o700)
        with self.assertRaisesRegex(ValueError, "outside"):
            security.secure_write(outside / "leak", self.private, b"no")

        outside_target = self.root / "outside-target"
        outside_target.write_bytes(b"must remain unchanged")
        redirected = self.private / "redirected"
        os.symlink(outside_target, redirected)
        security.secure_write(redirected, self.private, b"private replacement")
        self.assertEqual(outside_target.read_bytes(), b"must remain unchanged")
        self.assertEqual(redirected.read_bytes(), b"private replacement")
        self.assertFalse(redirected.is_symlink())

    def test_path_replacement_and_dedicated_cleanup_reject(self) -> None:
        child, identity = security.create_private_dir(self.private, "run")
        replacement = self.private / "replacement"
        replacement.mkdir(mode=0o700)
        with self.assertRaisesRegex(ValueError, "identity changed"):
            security.remove_exact_child(self.private, replacement, identity)
        security.remove_exact_child(self.private, child, identity)
        self.assertFalse(child.exists())

        with self.assertRaisesRegex(ValueError, "single path"):
            security.create_private_dir(self.root, "../escape")

    def test_cleanup_quarantine_leaves_detected_basename_replacement(self) -> None:
        child, identity = security.create_private_dir(self.private, "run")
        (child / "expected-marker").write_bytes(b"expected")
        os.chmod(child / "expected-marker", 0o600)
        original_rename = security.os.rename

        def replace_before_quarantine(
            source: str,
            destination: str,
            *,
            src_dir_fd: int,
            dst_dir_fd: int,
        ) -> None:
            # Simulate a basename replacement after the held identity check
            # and immediately before the quarantine rename.
            original_rename(
                source,
                ".expected-residue",
                src_dir_fd=src_dir_fd,
                dst_dir_fd=dst_dir_fd,
            )
            os.mkdir(source, mode=0o700, dir_fd=src_dir_fd)
            marker = self.private / source / "replacement-marker"
            marker.write_bytes(b"replacement")
            os.chmod(marker, 0o600)
            original_rename(
                source,
                destination,
                src_dir_fd=src_dir_fd,
                dst_dir_fd=dst_dir_fd,
            )

        security.os.rename = replace_before_quarantine
        try:
            with self.assertRaisesRegex(ValueError, "quarantine identity changed"):
                security.remove_exact_child(self.private, child, identity)
        finally:
            security.os.rename = original_rename

        self.assertTrue((self.private / ".expected-residue" / "expected-marker").is_file())
        self.assertFalse((self.private / "run").exists())
        quarantine_dirs = list(self.private.glob(".refr-quarantine-*"))
        self.assertEqual(len(quarantine_dirs), 1)
        self.assertTrue((quarantine_dirs[0] / "replacement-marker").is_file())

    def test_oracle_log_discovery_accepts_historical_and_standard_candidates(self) -> None:
        documents = self.documents()
        historical = self.private_tree("My Games", "Skyrim.INI", "SKSE") / "GrassOracle.log"
        self.write(historical, b"historical")
        result = security.discover_oracle_log(documents)
        self.assertEqual(result.status, "found")
        self.assertEqual(result.path, historical)
        historical.unlink()

        standard = self.private_tree(
            "My Games", "Skyrim Special Edition", "SKSE"
        ) / "GrassOracle.log"
        self.write(standard, b"standard")
        result = security.discover_oracle_log(documents)
        self.assertEqual(result.status, "found")
        self.assertEqual(result.path, standard)

    def test_oracle_log_discovery_missing_and_multiple_are_explicit(self) -> None:
        documents = self.documents()
        self.assertEqual(security.discover_oracle_log(documents).status, "missing")
        first = self.private_tree("My Games", "Skyrim.INI", "SKSE") / "GrassOracle.log"
        second = self.private_tree(
            "My Games", "Skyrim Special Edition", "SKSE"
        ) / "GrassOracle.log"
        self.write(first)
        self.write(second)
        self.assertEqual(security.discover_oracle_log(documents).status, "multiple")

    def test_oracle_log_discovery_rejects_symlink_hardlink_oversize_and_escape(self) -> None:
        documents = self.documents()
        candidate_dir = self.private_tree("My Games", "Skyrim.INI", "SKSE")
        outside = self.root / "outside.log"
        self.write(outside, b"outside")
        os.symlink(outside, candidate_dir / "GrassOracle.log")
        self.assertEqual(security.discover_oracle_log(documents).status, "symlink")
        (candidate_dir / "GrassOracle.log").unlink()

        candidate = candidate_dir / "GrassOracle.log"
        self.write(candidate, b"hardlink")
        os.link(candidate, candidate_dir / "GrassOracle.copy")
        self.assertEqual(security.discover_oracle_log(documents).status, "hardlink")
        (candidate_dir / "GrassOracle.copy").unlink()

        self.write(candidate, b"oversize")
        self.assertEqual(
            security.discover_oracle_log(documents, max_bytes=4).status,
            "oversize",
        )

        linked_documents = self.private / "Documents-link"
        os.symlink(documents, linked_documents)
        with self.assertRaisesRegex(ValueError, "symlink"):
            security.discover_oracle_log(linked_documents)

    def test_oracle_log_discovery_bounds_and_unsafe_intermediate_directory(self) -> None:
        documents = self.documents()
        nested = self.private_tree("bounded", "deeper")
        self.write(nested / "GrassOracle.log")
        with self.assertRaisesRegex(ValueError, "entry bound"):
            security.discover_oracle_log(documents, max_entries=1)
        with self.assertRaisesRegex(ValueError, "depth bound"):
            security.discover_oracle_log(documents, max_depth=1)
        (nested / "GrassOracle.log").unlink()

        unsafe = self.private_tree("unsafe")
        os.chmod(unsafe, 0o755)
        self.write(unsafe / "GrassOracle.log")
        self.assertEqual(security.discover_oracle_log(documents).status, "unsafe")

        valid = self.private_tree("valid", "SKSE") / "GrassOracle.log"
        self.write(valid)
        os.symlink(self.root / "outside", documents / "untrusted-link")
        self.assertEqual(security.discover_oracle_log(documents).status, "symlink")

    def _run_finalizer_fixture(self, *, fail_write: str = "", mode: str = "normal") -> subprocess.CompletedProcess[str]:
        fixture = r'''
set -euo pipefail
root="${FIXTURE_ROOT}"
tool="${SECURITY_TOOL}"
capture_directory="${root}/capture"
runtime_private="${root}/runtime"
mkdir -m 700 -p "${capture_directory}" "${runtime_private}"
capture_directory_snapshot="$(python3 "${tool}" snapshot-dir "${capture_directory}")"
runtime_private_snapshot="$(python3 "${tool}" snapshot-dir "${runtime_private}")"
runtime_root_snapshot="$(python3 "${tool}" create-dir "${runtime_private}" runner "${runtime_private_snapshot}")"
runtime_root="${runtime_private}/runner"
prefix_pfx="${runtime_root}/pfx"
gamescope_output_file="${runtime_root}/gamescope-output.log"
gamescope_log="${capture_directory}/gamescope.log"
documents="${runtime_root}/missing-documents"
ini_directory="${runtime_root}/missing-inis"
timeout_bin="$(command -v timeout)"
wineserver_bin="/bin/false"
exe_hash="fixture-exe"
address_hash="fixture-address"
launcher_pid=""
launcher_status=125
launch_observed=1
process_cleanup_complete=1
runtime_cleanup_complete=0
termination_reason=""
oracle_log_path=""
oracle_log_identity=""
oracle_discovery_status="missing"
oracle_log_found=0
oracle_log_preserved=0
completion_marker_found=0
schema_record_found=0
gamescope_log_found=0
ini_found=0
prefs_found=0
required_artifacts_valid=0
cleanup_status=125
capture_complete=false
manifest_complete=false
run_failure_stage="required-artifact-invalid"
FAIL_WRITE="${FAIL_WRITE:-}"
security() {
    if [[ "$1" == secure-write && "$(basename -- "$2")" == "${FAIL_WRITE}" ]]; then
        return 77
    fi
    python3 "${tool}" "$@"
}
source "${FINALIZER}"
mode="${MODE}"
poll_oracle_log() {
    return 1
}
if [[ "${mode}" == complete ]]; then
    documents="${runtime_root}/Documents"
    ini_directory="${documents}/My Games/Skyrim Special Edition"
    oracle_directory="${documents}/My Games/Skyrim.INI/SKSE"
    mkdir -m 700 -p "${ini_directory}" "${oracle_directory}"
    printf '%s\n' 'gamescope fixture output' >"${gamescope_output_file}"
    printf '%s\n' '{"schema":2,"fixture":true}' 'REFR transform capture complete' >"${oracle_directory}/GrassOracle.log"
    printf '%s\n' 'fixture ini' >"${ini_directory}/Skyrim.ini"
    printf '%s\n' 'fixture prefs' >"${ini_directory}/SkyrimPrefs.ini"
    chmod 600 "${gamescope_output_file}" "${oracle_directory}/GrassOracle.log" \
        "${ini_directory}/Skyrim.ini" "${ini_directory}/SkyrimPrefs.ini"
    oracle_log_path="${oracle_directory}/GrassOracle.log"
    oracle_log_identity="$(security snapshot-private-file "${oracle_log_path}")"
    oracle_log_found=1
    oracle_discovery_status="found"
    poll_oracle_log() {
        if ! security validate-oracle-log "${oracle_log_path}" "${oracle_log_identity}" >/dev/null; then
            return 1
        fi
        completion_marker_found=1
        schema_record_found=1
        return 0
    }
fi
if [[ "${mode}" == hanging-cleanup ]]; then
    fake_wineserver="${root}/wineserver"
    printf '%s\n' '#!/usr/bin/env bash' 'sleep 30' >"${fake_wineserver}"
    chmod 700 "${fake_wineserver}"
    wineserver_bin="${fake_wineserver}"
    (exec -a "${runtime_root}/hanging-launcher" sleep 30) &
    launcher_pid="$!"
    cleanup
    if [[ "${process_cleanup_complete}" == 1 ]]; then
        remove_runtime_root
    fi
    printf 'cleanup=%s launcher=%s pid=%s runtime=%s\n' "${cleanup_status}" "${process_cleanup_complete}" "${launcher_pid}" \
        "$([[ -e "${runtime_root}" ]] && echo 1 || echo 0)"
    trap - EXIT INT TERM
    exit 0
fi
if [[ "${mode}" == signal ]]; then
    kill -TERM "$$"
elif [[ "${mode}" == abnormal ]]; then
    false
else
    if finalize_capture; then
        rc=0
    else
        rc=$?
    fi
    finalization_done=1
    trap - EXIT INT TERM
    exit "${rc}"
fi
'''
        environment = os.environ.copy()
        environment.update(
            {
                "FIXTURE_ROOT": str(self.root),
                "SECURITY_TOOL": str(TOOLS / "refr_transform_runner_security.py"),
                "FINALIZER": str(SCRIPTS / "refr-transform-runner-finalization.sh"),
                "FAIL_WRITE": fail_write,
                "MODE": mode,
            }
        )
        return subprocess.run(
            ["bash", "-c", fixture],
            env=environment,
            text=True,
            capture_output=True,
            timeout=20,
            check=False,
        )

    def _metadata(self) -> dict[str, object]:
        metadata = self.root / "capture" / "RunnerMetadata.json"
        self.assertTrue(metadata.is_file())
        return json.loads(metadata.read_text(encoding="utf-8"))

    def test_finalizer_manifest_write_failure_is_non_success_and_bounded(self) -> None:
        result = self._run_finalizer_fixture(fail_write="SHA256SUMS")
        self.assertNotEqual(result.returncode, 0)
        metadata = self._metadata()
        self.assertFalse(metadata["capture_complete"])
        self.assertFalse(metadata["manifest_complete"])
        self.assertFalse((self.root / "capture" / "SHA256SUMS").exists())

    def test_finalizer_metadata_write_failure_cannot_claim_success(self) -> None:
        result = self._run_finalizer_fixture(fail_write="RunnerMetadata.json")
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse((self.root / "capture" / "RunnerMetadata.json").exists())
        self.assertFalse((self.root / "capture" / "SHA256SUMS").exists())

    def test_finalizer_complete_fixture_verifies_exact_manifest_and_final_metadata(self) -> None:
        result = self._run_finalizer_fixture(mode="complete")
        self.assertEqual(result.returncode, 0, result.stderr)
        metadata = self._metadata()
        self.assertTrue(metadata["capture_complete"])
        self.assertTrue(metadata["manifest_complete"])
        self.assertEqual(metadata["failure_stage"], "complete")
        manifest = self.root / "capture" / "SHA256SUMS"
        self.assertTrue(manifest.is_file())
        lines = manifest.read_text(encoding="ascii").splitlines()
        names = [line.split(maxsplit=1)[1] for line in lines]
        expected = [
            "RunnerMetadata.json",
            "gamescope.log",
            "GrassOracle.log",
            "Skyrim.ini",
            "SkyrimPrefs.ini",
        ]
        self.assertEqual(set(names), set(expected))
        self.assertNotIn("SHA256SUMS", names)
        security.verify_manifest(manifest, self.root / "capture", expected)
        metadata_digest = hashlib.sha256(
            (self.root / "capture" / "RunnerMetadata.json").read_bytes()
        ).hexdigest()
        manifest_digests = {
            line.split(maxsplit=1)[1]: line.split(maxsplit=1)[0] for line in lines
        }
        self.assertEqual(manifest_digests["RunnerMetadata.json"], metadata_digest)

    def test_manifest_verifier_rejects_malformed_extra_missing_stale_wrong_and_noncanonical(self) -> None:
        names = ["RunnerMetadata.json", "gamescope.log"]

        def make_case(label: str, lines: list[str], manifest_name: str = "SHA256SUMS") -> None:
            root = self.private / label
            root.mkdir(mode=0o700)
            for name in names:
                self.write(root / name, name.encode("ascii"))
            manifest = root / manifest_name
            manifest.write_text("\n".join(lines) + "\n", encoding="ascii")
            os.chmod(manifest, 0o600)
            with self.assertRaises(ValueError, msg=label):
                security.verify_manifest(manifest, root, names)

        digest = {
            name: hashlib.sha256(name.encode("ascii")).hexdigest() for name in names
        }
        valid_lines = [f"{digest[name]}  {name}" for name in names]
        make_case("manifest-malformed", ["not a manifest line"])
        make_case("manifest-extra", valid_lines + [f"{'0' * 64}  extra.bin"])
        make_case("manifest-missing", valid_lines[:1])
        stale_root = self.private / "manifest-stale"
        stale_root.mkdir(mode=0o700)
        for name in names:
            self.write(stale_root / name, name.encode("ascii"))
        stale_manifest = stale_root / "SHA256SUMS"
        stale_manifest.write_text("\n".join(valid_lines) + "\n", encoding="ascii")
        os.chmod(stale_manifest, 0o600)
        (stale_root / names[0]).write_bytes(b"changed")
        os.chmod(stale_root / names[0], 0o600)
        with self.assertRaisesRegex(ValueError, "digest changed"):
            security.verify_manifest(stale_manifest, stale_root, names)
        make_case("manifest-wrong-digest", [f"{'f' * 64}  {name}" for name in names])
        make_case("manifest-wrong-name", valid_lines, "not-SHA256SUMS")

    def test_finalizer_missing_artifact_and_signal_paths_write_failure_metadata(self) -> None:
        for mode, expected_returncode in (("normal", 1), ("signal", 143), ("abnormal", 1)):
            with self.subTest(mode=mode):
                result = self._run_finalizer_fixture(mode=mode)
                self.assertEqual(result.returncode, expected_returncode)
                metadata = self._metadata()
                self.assertFalse(metadata["capture_complete"])
                self.assertFalse(metadata["required_artifacts_valid"])
                self.assertTrue((self.root / "capture" / "SHA256SUMS").is_file())

    def test_finalizer_hanging_cleanup_has_a_finite_bound(self) -> None:
        result = self._run_finalizer_fixture(mode="hanging-cleanup")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("cleanup=", result.stdout)
        self.assertIn("pid=", result.stdout)
        self.assertIn("runtime=1", result.stdout)

    def test_runner_finalization_contract_records_missing_artifacts(self) -> None:
        runner = Path(__file__).resolve().parents[1] / "scripts" / "run-oracle-refr-transform-isolated.sh"
        source = runner.read_text(encoding="utf-8")
        finalizer = SCRIPTS / "refr-transform-runner-finalization.sh"
        finalizer_source = finalizer.read_text(encoding="utf-8")
        contract_source = source + finalizer_source
        for field in (
            '"failure_stage"',
            '"launch_observed"',
            '"oracle_log_found"',
            '"completion_marker_found"',
            '"gamescope_log_found"',
            '"required_artifacts_valid"',
            '"cleanup_complete"',
        ):
            self.assertIn(field, contract_source)
        self.assertIn("timeout --foreground --kill-after=1s 5s", finalizer_source)
        self.assertIn("refr_write_manifest", finalizer_source)
        self.assertIn("refr_write_early_failure_metadata", finalizer_source)
        self.assertIn('"failure_stage"', contract_source)
        self.assertIn("security secure-copy-private", contract_source)
        self.assertIn("oracle-log-${oracle_discovery_status}", contract_source)
        self.assertNotIn('"${wineserver_bin}" -k >/dev/null 2>&1 || true', source)


if __name__ == "__main__":
    unittest.main()
