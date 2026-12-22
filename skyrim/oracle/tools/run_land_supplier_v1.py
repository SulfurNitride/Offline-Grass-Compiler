#!/usr/bin/env python3
"""Stage and run one original-image LAND supplier observation in a fresh sandbox.

This is a separate current-host experiment, not an update to the retained
F-284/v7 launch contracts. The default display is a private virtual KWin and
XWayland session. No host display/session environment is inherited.
"""
from __future__ import annotations

import argparse
import configparser
import errno
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time


ORACLE = Path(__file__).resolve().parents[1]
PROJECT = ORACLE.parents[1]
PRIVATE = PROJECT / "captures/private"
PROTON = Path("/home/luke/.local/share/Steam/compatibilitytools.d/GE-Proton10-34")
STEAM = Path("/home/luke/.local/share/Steam")
ADDRESS_DEFAULT = Path("/home/luke/Documents/Skyrim Mods/SmoothTerrain/extern/CommonLibSSE-NG/tests/REL/versionlib-1-6-1170-0.bin")
ADDRESS_SHA = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
CONTRACT = "ogc-land-supplier-v1"
CASES = {"18df": {"cell_form_id": "0x000018DF", "x": -44, "y": 37},
         "18fd": {"cell_form_id": "0x000018FD", "x": -43, "y": 36}}
MASTERS = {
    "Skyrim.esm": "2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107",
    "Update.esm": "c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9",
    "Dawnguard.esm": "1bda804009a21228acf6b30aa6aa7a692b247ff8a0313fe9aa69b3617ed4a6c4",
    "HearthFires.esm": "ad4ca9f32c81e7ddd3e39ec95e03b07841f20712989e598778442ea69b6e6a97",
    "Dragonborn.esm": "5f44f343552688c04f73bf83de58b90f70c7376b133fbbcb56b6fe33acf8778b",
}
RUNTIME_FILES = {
    "SkyrimSE.exe": "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9",
    "skse64_loader.exe": "730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc",
    "skse64_1_6_1170.dll": "c9a2c8a80df6bf2372c5f49468bb2e5ab67786157265b6f29ece9f4eac075d54",
    "steam_api64.dll": "1db3fd414039d3e5815a5721925dd2e0a3a9f2549603c6cab7c49b84966a1af3",
    "bink2w64.dll": "653247e35db8d6453e83a008c805a877fd2d56a1d844282f9065ce2f34388fec",
}
ARCHIVES = ["Skyrim - " + name + ".bsa" for name in
            ["Animations", "Interface", "Meshes0", "Meshes1", "Misc", "Shaders", "Sounds",
             *["Textures" + str(i) for i in range(9)], "Voices_en0"]]
PROTON_PINS = {
    "proton": "560ff791703000aaa5b593190ce0ca111d9b98ad6ff4426cbe49c225786b9535",
    "version": "9ed26e451078f0c3cc52fb5b00530a07cdf81ba68283e23ff0f81d4b8f3fb3be",
    "files/bin/wine64": "a4b75c697bf2a89541524266adc32c00a571f34e5dfc90faae99f2cd9ef1da74",
    "files/bin/wineserver": "a3554205a8aef935c4fb3e5f312ce6ddb32235a84112c5a70ac3b4ca8da66906",
    "files/lib/wine/x86_64-unix/ntdll.so": "159e15b7e7032e3a6871a33a82022b8dc7712a1979486a03aac23d5604256d94",
    "files/lib/wine/x86_64-windows/ntdll.dll": "3ca6bc9020c06b2b257afa35099af46835c65134e3ee7d4f7140f196c4262629",
    "files/lib/wine/x86_64-unix/lsteamclient.so": "4bfc41b0f24ba64f53720cf3afe9567548c77b9d0fe27972709f1f1b35db277f",
    "files/lib/wine/i386-unix/lsteamclient.so": "1784ede6665ef0011509687a5a0b417cf32403f4a12acd1b93c4948b308c2527",
}
HOST_PINS = {
    "/usr/bin/bwrap": "0b4005e5e12887a22fa9e8d64a41962d8a0015ed4836f2791c560eb9246c890a",
    "/usr/bin/kwin_wayland": "d011213ecd1391d37825dad094a22fa2dfd4ad147320c7167e35295d2f9aa814",
    "/usr/bin/kwin_wayland_wrapper": "75615c8f7961a4e7987cbeada339cbb65168fa15956c9e2f9012210ea1c47182",
    "/usr/bin/Xwayland": "b0f9404c0603efa2379949192cc70adc7d74bbcdd54f019e9044c064633b9774",
    "/usr/bin/dbus-run-session": "d39acfca9e3c61aad0af4d758127a7047bb3027d9eb32fff40372bfafc98208c",
    "/usr/bin/systemd-run": "d236db96f9cdb07fc376a9dd2e10d4188e1256a13b9b0da10715652d791aa99b",
    "/usr/bin/systemctl": "9d32d998c8833c9f0342124bc16c3732af89de9a647254240311f7b11d43351d",
}
STEAM_PINS = {
    "linux32/steamclient.so": "6954d6b714a9ac2a913c1a75c6008622bd993930809cffbae2dc9362cd08438b",
    "linux64/steamclient.so": "b943ce10b936e7887699616b7d2472456caaed77240fcc1ee38cce924a5c7fe2",
}


class Refusal(RuntimeError):
    pass


def dump(path: Path, value) -> None:
    # The compositor lifetime helper observes this file while the session is
    # still running, so publish each complete JSON document atomically.
    with tempfile.NamedTemporaryFile(mode="w", dir=path.parent, prefix="." + path.name + ".",
                                     delete=False) as output:
        temporary = Path(output.name)
        try:
            output.write(json.dumps(value, indent=2, sort_keys=True, allow_nan=False) + "\n")
            output.flush()
            os.fsync(output.fileno())
        except BaseException:
            temporary.unlink(missing_ok=True)
            raise
    os.replace(temporary, path)


def archive_names(ini: str) -> set[str]:
    parsed = configparser.ConfigParser(interpolation=None, strict=True)
    parsed.read_string(ini)
    result = set()
    for name in ("sArchiveToLoadInMemoryList", "sResourceArchiveList", "sResourceArchiveList2"):
        result.update(value.strip() for value in parsed.get("Archive", name).split(",") if value.strip())
    return result


def experiment_ini(original: bytes, staged_archives: set[str], patch_exists: bool) -> tuple[bytes, dict]:
    # This one experiment deliberately removes one absent archive reference.
    # It does not assert anything about the game's missing-archive behavior.
    text = original.decode("utf-8")
    before = archive_names(text)
    patch = "Skyrim - Patch.bsa"
    if patch_exists:
        raise Refusal("Patch.bsa appeared in the source; explicitly review and extend the archive allowlist")
    if patch in before:
        if text.count(", " + patch) != 1:
            raise Refusal("Unexpected Patch.bsa configuration; the bounded transform no longer applies")
        text = text.replace(", " + patch, "", 1)
    after = archive_names(text)
    if missing := after - staged_archives:
        raise Refusal("Configured archive is not staged: " + ", ".join(sorted(missing)))
    if after != staged_archives:
        raise Refusal("Staged archive allowlist differs from the configured archive set")
    derived = text.encode("utf-8")
    return derived, {"path": "config/Skyrim.ini", "original_sha256": hashlib.sha256(original).hexdigest(),
                     "derived_sha256": hashlib.sha256(derived).hexdigest(),
                     "removed_archives": sorted(before - after), "configured_archives": sorted(after),
                     "reason": "Remove only the absent Skyrim - Patch.bsa entry for this new controlled experiment; shared configuration and older contracts remain unchanged."}


def identity(path: Path, full_hash=True) -> dict:
    before = path.lstat()
    if not stat.S_ISREG(before.st_mode) or path.resolve() != path.absolute():
        raise Refusal(f"Expected a canonical regular file: {path}")
    result = {"source": str(path), "size": before.st_size, "device": before.st_dev,
              "inode": before.st_ino, "mtime_ns": before.st_mtime_ns, "ctime_ns": before.st_ctime_ns}
    if full_hash:
        digest = hashlib.sha256()
        with path.open("rb") as source:
            while block := source.read(1024 * 1024):
                digest.update(block)
        result["sha256"] = digest.hexdigest()
    after = path.stat()
    if any(getattr(before, field) != getattr(after, field) for field in
           ("st_dev", "st_ino", "st_size", "st_mtime_ns", "st_ctime_ns")):
        raise Refusal(f"Input changed while reading: {path}")
    return result


def pinned(path: Path, expected: str) -> dict:
    result = identity(path)
    if result["sha256"] != expected:
        raise Refusal(f"Pinned identity mismatch: {path}")
    return result


def host_inputs() -> list[dict]:
    result = [pinned(Path(path), value) for path, value in HOST_PINS.items()]
    result += [pinned(PROTON / path, value) for path, value in PROTON_PINS.items()]
    result += [pinned(STEAM / path, value) for path, value in STEAM_PINS.items()]
    for name in ("user_settings.py", "dist", "steampipe_fixups.json"):
        if (PROTON / name).exists():
            raise Refusal("Selected Proton requires a new review: unexpected " + name)
    if not (PROTON / "files/share/default_pfx").is_dir():
        raise Refusal("Selected Proton's supplied default prefix is missing")
    if not Path("/dev/dri/renderD128").exists():
        raise Refusal("No audited renderD128 device")
    return result


def shared_ipc_transport() -> dict:
    path = Path("/dev/shm")
    info = path.lstat()
    if not stat.S_ISDIR(info.st_mode) or path.resolve() != path:
        raise Refusal("Expected a canonical host /dev/shm directory for Steam IPC")
    return {"source": str(path), "destination": str(path), "access": "read-write",
            "device": info.st_dev, "inode": info.st_ino,
            "ipc_namespace_inode": os.stat("/proc/self/ns/ipc").st_ino,
            "scope": "Shared writable host memory transport for normal Steam client IPC; other host applications also use this directory. Its dynamic contents are not sealed evidence inputs."}


def manager_environment() -> dict[str, str]:
    runtime = "/run/user/" + str(os.getuid())
    return {"PATH": "/usr/bin:/bin", "LANG": "C.UTF-8", "XDG_RUNTIME_DIR": runtime,
            "DBUS_SESSION_BUS_ADDRESS": "unix:path=" + runtime + "/bus"}


def supervision_profile(root: Path, manifest: dict) -> dict:
    return {"unit": "ogc-land-supplier-" + root.name + ".service",
            "description": "OGC LAND supplier private case " + str(root),
            "runtime_max_seconds": 35 if manifest.get("smoke_only") else manifest["prefix_timeout_seconds"] + manifest["game_timeout_seconds"] + 75,
            "timeout_stop_seconds": 10, "kill_mode": "control-group"}


def supervisor_command(root: Path, manifest: dict) -> list[str]:
    profile = supervision_profile(root, manifest)
    return ["/usr/bin/systemd-run", "--user", "--no-ask-password", "--wait", "--collect", "--pipe",
            "--service-type=exec", "--unit=" + profile["unit"], "--description=" + profile["description"],
            "--property=Slice=app.slice", "--property=KillMode=control-group", "--property=Restart=no",
            "--property=RuntimeMaxSec=" + str(profile["runtime_max_seconds"]) + "s",
            "--property=TimeoutStopSec=10s", "--property=SendSIGKILL=yes", "--expand-environment=no",
            "--working-directory=" + str(root / "game"), "--", *sandbox_command(root, manifest)]


def inspect_unit(unit: str) -> dict[str, str]:
    fields = ("Id", "LoadState", "ActiveState", "SubState", "Description", "InvocationID", "ControlGroup",
              "MainPID", "KillMode", "RuntimeMaxUSec", "TimeoutStopUSec", "SendSIGKILL", "Transient")
    result = subprocess.run(["/usr/bin/systemctl", "--user", "--no-pager", "show", unit,
                             "--property=" + ",".join(fields)], env=manager_environment(),
                            stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=5)
    values = dict(line.split("=", 1) for line in result.stdout.splitlines() if "=" in line)
    if values.get("LoadState") == "not-found":
        return values
    if result.returncode or values.get("Id") != unit:
        raise Refusal("Could not inspect the exact user service: " + unit)
    return values


def duration_seconds(value: str) -> int:
    # Our declared deadlines are whole seconds. Reject all other unit formats
    # instead of accepting an unbounded or approximate supervision interval.
    if not re.fullmatch(r"(?:[0-9]+(?:h|min|s) ?)+", value):
        raise Refusal("Unexpected systemd duration: " + value)
    factors = {"h": 3600, "min": 60, "s": 1}
    return sum(int(number) * factors[unit] for number, unit in re.findall(r"([0-9]+)(h|min|s)", value))


def process_starttime(pid: int) -> int:
    return int(Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[19])


def process_cgroup(pid: int | str = "self") -> str:
    matches = [line[3:] for line in Path(f"/proc/{pid}/cgroup").read_text().splitlines() if line.startswith("0::")]
    if len(matches) != 1:
        raise Refusal("A single unified cgroup is required")
    return matches[0]


def capture_unit_ownership(root: Path, manifest: dict) -> tuple[dict, dict[str, int]] | None:
    profile = manifest["supervision"]
    values = inspect_unit(profile["unit"])
    if values.get("LoadState") == "not-found" or values.get("MainPID", "0") == "0":
        return None
    expected_cgroup = f"/user.slice/user-{os.getuid()}.slice/user@{os.getuid()}.service/app.slice/{profile['unit']}"
    if (values.get("Description") != profile["description"] or values.get("ControlGroup") != expected_cgroup
            or values.get("KillMode") != "control-group" or values.get("SendSIGKILL") != "yes"
            or values.get("Transient") != "yes" or not re.fullmatch(r"[0-9a-f]{32}", values.get("InvocationID", ""))
            or duration_seconds(values.get("RuntimeMaxUSec", "")) != profile["runtime_max_seconds"]
            or duration_seconds(values.get("TimeoutStopUSec", "")) != profile["timeout_stop_seconds"]):
        raise Refusal("Transient unit ownership/protection properties do not match this case")
    pid = int(values["MainPID"])
    starttime = process_starttime(pid)
    argv = Path(f"/proc/{pid}/cmdline").read_bytes().rstrip(b"\0").decode().split("\0")
    if argv != manifest["argv"] or process_cgroup(pid) != expected_cgroup:
        raise Refusal("Transient main process is not the declared private sandbox")
    handles = {}
    try:
        cgroup = Path("/sys/fs/cgroup" + expected_cgroup)
        handles["directory"] = os.open(cgroup, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        info = os.fstat(handles["directory"])
        handles["events"] = os.open("cgroup.events", os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
                                    dir_fd=handles["directory"])
        handles["kill"] = os.open("cgroup.kill", os.O_WRONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
                                  dir_fd=handles["directory"])
        # Recheck the invocation and process after pinning the cgroup object.
        # Cleanup will use these descriptors, never resolve the unit name or
        # cgroup path again, so later name reuse cannot redirect a signal.
        current = inspect_unit(profile["unit"])
        path_info = cgroup.stat()
        if (any(current.get(key) != values.get(key) for key in
                ("InvocationID", "ControlGroup", "MainPID", "Description", "KillMode", "RuntimeMaxUSec", "TimeoutStopUSec", "SendSIGKILL", "Transient"))
                or process_starttime(pid) != starttime or process_cgroup(pid) != expected_cgroup
                or (path_info.st_dev, path_info.st_ino) != (info.st_dev, info.st_ino)):
            raise Refusal("Transient service identity changed while pinning its cgroup")
        ownership = {"schema": 1, "unit": profile["unit"], "invocation_id": values["InvocationID"],
                     "control_group": expected_cgroup, "cgroup_device": info.st_dev, "cgroup_inode": info.st_ino,
                     "main_pid": pid, "main_starttime": starttime, "properties": current,
                     "cleanup_target": "pinned cgroup directory/events/kill descriptors"}
        dump(root / "unit-ownership.json", ownership)
        return ownership, handles
    except BaseException:
        for fd in handles.values():
            os.close(fd)
        raise


def cgroup_state(handles: dict[str, int]) -> str:
    try:
        os.lseek(handles["events"], 0, os.SEEK_SET)
        lines = os.read(handles["events"], 4096).decode("ascii").splitlines()
    except OSError as error:
        if error.errno in (errno.ENOENT, errno.ENODEV):
            return "removed"
        raise
    populated = [line for line in lines if line.startswith("populated ")]
    if populated == ["populated 0"]:
        return "empty"
    if populated == ["populated 1"]:
        return "populated"
    raise Refusal("Pinned cgroup.events did not report a unique population state")


def cleanup_owned_unit(manifest: dict, ownership: dict | None, handles: dict[str, int] | None) -> dict:
    if ownership is None or handles is None:
        current = inspect_unit(manifest["supervision"]["unit"])
        return {"status": "not-created" if current.get("LoadState") == "not-found" else "ownership-unavailable",
                "signals_sent": False, "verified_empty": False}
    info = os.fstat(handles["directory"])
    if (info.st_dev, info.st_ino) != (ownership["cgroup_device"], ownership["cgroup_inode"]):
        raise Refusal("Pinned cleanup descriptor has the wrong cgroup identity")
    state = cgroup_state(handles)
    sent = False
    if state == "populated":
        try:
            if os.write(handles["kill"], b"1") != 1:
                raise Refusal("Pinned cgroup.kill write was incomplete")
            sent = True
        except OSError as error:
            if error.errno not in (errno.ENOENT, errno.ENODEV):
                raise
        deadline = time.monotonic() + manifest["supervision"]["timeout_stop_seconds"]
        while time.monotonic() < deadline:
            state = cgroup_state(handles)
            if state != "populated":
                break
            time.sleep(0.05)
    if state == "populated":
        raise Refusal("Pinned owned cgroup still contains processes")
    return {"status": state, "control_group": ownership["control_group"], "verified_empty": True,
            "signals_sent": sent, "cleanup_target": "pinned cgroup.kill descriptor"}


def steam_sdk_link_specs() -> list[dict]:
    # GE-Proton10-34 721dd76896b434fe3c1328ea533e0b25b4af04d5,
    # lsteamclient/unixlib.cpp:738-750 reads HOME/.steam/sdk{32,64}/steamclient.so
    # on Linux, resolves its realpath, then dlopens it. A separate private HOME
    # therefore needs these links even with STEAM_COMPAT_CLIENT_INSTALL_PATH.
    return [{"path": f"home/.steam/sdk{bits}/steamclient.so", "source": str(STEAM / f"linux{bits}/steamclient.so"),
             "sha256": STEAM_PINS[f"linux{bits}/steamclient.so"], "kind": "readonly-source-link"}
            for bits in (32, 64)]


def stage_steam_sdk_links(root: Path) -> list[dict]:
    records = steam_sdk_link_specs()
    for record in records:
        pinned(Path(record["source"]), record["sha256"])
    home = root / "home"
    if home.is_symlink() or not home.is_dir() or home.resolve() != home.absolute():
        raise Refusal("Private HOME must already be a canonical directory")
    (home / ".steam").mkdir(mode=0o700)
    for record in records:
        destination = root / record["path"]
        destination.parent.mkdir(mode=0o700)
        destination.symlink_to(record["source"])
    return records


def verify_steam_sdk_links(root: Path, records: list[dict]) -> None:
    if records != steam_sdk_link_specs():
        raise Refusal("Steam SDK link manifest differs from the pinned sources")
    directories = ("home", "home/.steam", "home/.steam/sdk32", "home/.steam/sdk64")
    for name in directories:
        directory = root / name
        info = directory.lstat()
        if (not stat.S_ISDIR(info.st_mode) or directory.resolve() != directory.absolute() or
                info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700):
            raise Refusal("Steam SDK parent is not an owned private directory: " + name)
    for record in records:
        link = root / record["path"]
        if not link.is_symlink() or os.readlink(link) != record["source"]:
            raise Refusal("Private Steam SDK link changed: " + record["path"])
        pinned(Path(record["source"]), record["sha256"])
    expected = {record["path"] for record in records} | set(directories[2:])
    actual = {str(path.relative_to(root)) for path in (root / "home/.steam").rglob("*")}
    if actual != expected:
        raise Refusal("Unexpected private Steam SDK entry")


def run_root(path: Path, must_exist=False) -> Path:
    path = path.absolute()
    if path.parent != PRIVATE or path.resolve() != path:
        raise Refusal("Run root must be a direct canonical child of captures/private")
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,95}", path.name):
        raise Refusal("Run directory name must be a bounded ASCII identifier")
    if PRIVATE.is_symlink() or not PRIVATE.is_dir():
        raise Refusal("Private parent must already exist as a real directory")
    if must_exist:
        info = path.lstat()
        if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            raise Refusal("Run root must be an owned mode-0700 directory")
    elif path.exists() or path.is_symlink():
        raise Refusal("A fresh, absent run root is required")
    return path


def source_inputs(args, full_hash=False) -> list[dict]:
    game = args.game_root.absolute()
    if game.resolve() != game or not game.is_dir():
        raise Refusal("Game root must be a canonical directory")
    records = []
    for name, expected in RUNTIME_FILES.items():
        records.append({**pinned(game / name, expected), "destination": "game/" + name, "kind": "copy"})
    for name, expected in MASTERS.items():
        records.append({**pinned(game / "Data" / name, expected), "destination": "game/Data/" + name, "kind": "copy"})
    for name in ARCHIVES:
        records.append({**identity(game / "Data" / name, full_hash), "destination": "game/Data/" + name, "kind": "readonly-source-link"})
    if not re.fullmatch(r"[0-9a-f]{64}", args.dll_sha256):
        raise Refusal("An explicit lowercase SHA256 of the newly built probe is required")
    records.append({**pinned(args.dll.absolute(), args.dll_sha256), "destination": "game/Data/SKSE/Plugins/GrassOracle.dll", "kind": "copy"})
    records.append({**pinned(args.address_library.absolute(), ADDRESS_SHA), "destination": "game/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin", "kind": "copy"})
    for name in ("Skyrim.ini", "SkyrimPrefs.ini"):
        source = ORACLE / "config/test" / name
        record = {**identity(source), "destination": "config/" + name, "kind": "copy"}
        if name == "Skyrim.ini":
            _, derivation = experiment_ini(source.read_bytes(), set(ARCHIVES), (game / "Data/Skyrim - Patch.bsa").exists())
            if derivation["original_sha256"] != record["sha256"]:
                raise Refusal("Experiment INI changed while reading")
            record.update(derivation=derivation, staged_sha256=derivation["derived_sha256"])
        records.append(record)
    return records


def environment(manifest: dict) -> dict[str, str]:
    case = manifest["target"]
    return {
        "PATH": "/usr/bin:/bin", "HOME": "/tmp/ogc/home", "USER": "steamuser", "LOGNAME": "steamuser",
        "LANG": "C.UTF-8", "LC_ALL": "C.UTF-8", "TMPDIR": "/tmp",
        "XDG_RUNTIME_DIR": "/tmp/ogc/xdg-runtime", "XDG_CACHE_HOME": "/tmp/ogc/home/.cache",
        "XDG_CONFIG_HOME": "/tmp/ogc/home/.config", "XDG_DATA_HOME": "/tmp/ogc/home/.local/share",
        "STEAM_COMPAT_DATA_PATH": "/tmp/ogc/compatdata", "WINEPREFIX": "/tmp/ogc/compatdata/pfx",
        "STEAM_COMPAT_CLIENT_INSTALL_PATH": str(STEAM), "STEAM_COMPAT_INSTALL_PATH": "/tmp/ogc/game",
        "STEAM_COMPAT_APP_ID": "489830", "SteamAppId": "489830", "SteamGameId": "489830",
        "PROTON_LOG": "1", "PROTON_LOG_DIR": "/tmp/ogc/logs", "PROTONFIXES_DISABLE": "1",
        "DXVK_FRAME_RATE": "30",
        "PYTHONDONTWRITEBYTECODE": "1", "GRASS_ORACLE_MODE": "land-supplier-v1",
        "GRASS_ORACLE_LAND_SUPPLIER_CONTRACT": CONTRACT,
        "GRASS_ORACLE_LAND_SUPPLIER_CASE": f"{case['x']},{case['y']}",
        "GRASS_ORACLE_LAND_SUPPLIER_RUN_ID": manifest["run_id"],
        "OGC_LAND_SUPPLIER_SANDBOX": "1",
    }


def sandbox_command(root: Path, manifest: dict) -> list[str]:
    # Persistent host files remain read-only. The fresh run tree and private
    # tmp/dev/proc mounts are writable; /dev/shm is the explicit shared writable
    # Steam IPC exception. Host display socket paths and environment stay hidden.
    # Keep host PIDs visible for Steam. Valve wrap.c:647-660 at the commit
    # below explicitly warns that unsharing PIDs is not expected to work.
    # A per-case systemd service contains and cleans up the owned descendants.
    command = ["/usr/bin/bwrap", "--die-with-parent", "--unshare-user", "--disable-userns",
               "--unshare-uts", "--new-session", "--clearenv",
               "--ro-bind", "/", "/", "--proc", "/proc", "--dev", "/dev",
               # Valve steam-runtime-tools be8ef5fae5ce14e13c18b255a793a2be8ab03ee5,
               # docs/pressure-vessel.md:139-143 and flatpak-run.c:586-593 require
               # shared /dev/shm plus a shared IPC namespace for normal Steam IPC.
               "--bind", "/dev/shm", "/dev/shm",
               "--dev-bind", "/dev/dri", "/dev/dri", "--tmpfs", "/tmp",
               # KWin ab7df7ccb7c6af20f4b279cd6220f7cd3d2267d7:
               # src/xwayland/lib/xwaylandsocket.cpp:135-170 requires an
               # existing socket directory, owned by root/us, with sticky bit.
               "--perms", "1777", "--dir", "/tmp/.X11-unix",
               "--tmpfs", "/run/user/" + str(os.getuid()),
               "--bind", str(root), "/tmp/ogc", "--chdir", "/tmp/ogc/game"]
    for name, value in sorted(environment(manifest).items()):
        command += ["--setenv", name, value]
    command += ["--", "/usr/bin/dbus-run-session", "--", "/usr/bin/kwin_wayland_wrapper",
                "--virtual", "--width", "854", "--height", "480", "--output-count", "1",
                "--xwayland", "--no-lockscreen", "--no-global-shortcuts", "--no-kactivities",
                "--exit-with-session", "/tmp/ogc/compositor-lifetime.py", "/tmp/ogc/session.py"]
    return command


def stage_entrypoints(root: Path) -> None:
    shutil.copyfile(__file__, root / "runner.py")
    for name, entry in (("session.py", "_session"), ("compositor-lifetime.py", "_lifetime")):
        (root / name).write_text(
            "#!/usr/bin/python3\nimport runpy, sys\n"
            f'sys.argv = ["/tmp/ogc/runner.py", "{entry}"]\n'
            'runpy.run_path("/tmp/ogc/runner.py", run_name="__main__")\n')
        (root / name).chmod(0o700)


def stage(args) -> dict:
    root = run_root(args.run_root)
    host = host_inputs()
    sources = source_inputs(args, full_hash=True)
    root.mkdir(mode=0o700)
    for name in ("game/Data/SKSE/Plugins", "compatdata", "home", "config", "logs", "xdg-runtime"):
        (root / name).mkdir(mode=0o700, parents=True, exist_ok=True)
    sdk_links = stage_steam_sdk_links(root)
    for record in sources:
        destination = root / record["destination"]
        if record["kind"] == "readonly-source-link":
            destination.symlink_to(record["source"])
        else:
            if record["destination"] == "config/Skyrim.ini":
                derived, derivation = experiment_ini(Path(record["source"]).read_bytes(), set(ARCHIVES),
                                                    (args.game_root / "Data/Skyrim - Patch.bsa").exists())
                if "derivation" in record and derivation != record["derivation"]:
                    raise Refusal("Experiment INI changed while staging")
                record.update(derivation=derivation, staged_sha256=derivation["derived_sha256"])
                destination.write_bytes(derived)
            else:
                shutil.copyfile(record["source"], destination)
            destination.chmod(0o600)
            if identity(destination)["sha256"] != record.get("staged_sha256", record["sha256"]):
                raise Refusal("Staged copy hash mismatch: " + record["destination"])
    (root / "game/Skyrim.ccc").write_text("")
    (root / "game/steam_appid.txt").write_text("489830\n")
    stage_entrypoints(root)
    manifest = {"schema": 1, "contract": CONTRACT, "run_id": root.name,
                "host_run_root": str(root),
                "case": args.case, "target": {"worldspace_form_id": "0x0000003C", **CASES[args.case]},
                "master_order": list(MASTERS), "source_inputs": sources, "host_inputs": host,
                "steam_sdk_links": sdk_links,
                "shared_ipc_transport": shared_ipc_transport(),
                "runner_sha256": identity(root / "runner.py")["sha256"],
                "host_mount_namespace": os.stat("/proc/self/ns/mnt").st_ino,
                "host_pid_namespace": os.stat("/proc/self/ns/pid").st_ino,
                "game_timeout_seconds": args.timeout, "prefix_timeout_seconds": args.prefix_timeout,
                "display": "fresh virtual KWin/XWayland and private D-Bus/XDG session; no host display",
                "runtime_profile_scope": "Pinned entry script, Wine64, wineserver, ntdll pair, lsteamclient bridges, Steamclient pair and host launch/display helpers; not exhaustive loaded-image attestation",
                "source_archive_scope": "Exact supplied Skyrim-prefixed BSA bytes recorded; read-only source links, not sealed snapshots"}
    manifest["environment"] = environment(manifest)
    manifest["argv"] = sandbox_command(root, manifest)
    manifest["supervision"] = supervision_profile(root, manifest)
    manifest["supervisor_argv"] = supervisor_command(root, manifest)
    manifest["manager_environment"] = manager_environment()
    manifest["staged_control_files"] = [
        {"path": name, "sha256": identity(root / name)["sha256"]}
        for name in ("runner.py", "session.py", "compositor-lifetime.py", "game/Skyrim.ccc", "game/steam_appid.txt")]
    dump(root / "run-manifest.json", manifest)
    return {"status": "staged", "run_root": str(root), "manifest_sha256": identity(root / "run-manifest.json")["sha256"], "runtime_launched": False}


def verify_stage(root: Path) -> dict:
    manifest = json.loads((root / "run-manifest.json").read_text())
    if (manifest.get("schema") != 1 or manifest.get("contract") != CONTRACT or
            manifest.get("run_id") != root.name or manifest.get("case") not in CASES or
            manifest.get("host_run_root") != str(root)):
        raise Refusal("Unexpected staged contract/run identity")
    if any(type(manifest.get(key)) is not int or not 30 <= manifest[key] <= 300
           for key in ("game_timeout_seconds", "prefix_timeout_seconds")):
        raise Refusal("Invalid staged timeout bound")
    if manifest["target"] != {"worldspace_form_id": "0x0000003C", **CASES[manifest["case"]]} or manifest["master_order"] != list(MASTERS):
        raise Refusal("Staged target/master order mismatch")
    if manifest["runner_sha256"] != identity(Path(__file__).resolve())["sha256"]:
        raise Refusal("Runner changed after staging; use a fresh stage")
    if manifest["environment"] != environment(manifest) or manifest["argv"] != sandbox_command(root, manifest):
        raise Refusal("Staged argv/environment differs from this runner")
    if (manifest["supervision"] != supervision_profile(root, manifest) or
            manifest["supervisor_argv"] != supervisor_command(root, manifest) or
            manifest["manager_environment"] != manager_environment()):
        raise Refusal("Staged process supervision differs from this runner")
    if manifest["shared_ipc_transport"] != shared_ipc_transport():
        raise Refusal("Host Steam IPC mount/namespace identity changed after staging")
    if (root / "launch-started.json").exists() or (root / "compatdata/pfx").exists():
        raise Refusal("A staged run may launch only once; create a fresh case directory")
    verify_steam_sdk_links(root, manifest["steam_sdk_links"])
    for record in manifest["source_inputs"] + manifest["host_inputs"]:
        current = identity(Path(record["source"]), full_hash=False)
        if any(current[key] != record[key] for key in current):
            raise Refusal("Source metadata changed after stage: " + record["source"])
    for record in manifest["source_inputs"]:
        if record["destination"] == "game/SkyrimSE.exe" and (Path(record["source"]).parent / "Data/Skyrim - Patch.bsa").exists():
            raise Refusal("Patch.bsa appeared after stage; archive allowlist needs explicit review")
    for record in manifest["source_inputs"]:
        destination = root / record["destination"]
        if record["kind"] == "readonly-source-link":
            if not destination.is_symlink() or os.readlink(destination) != record["source"]:
                raise Refusal("Staged archive link changed")
        elif identity(destination)["sha256"] != record.get("staged_sha256", record["sha256"]):
            raise Refusal("Staged copy changed: " + record["destination"])
    if archive_names((root / "config/Skyrim.ini").read_text()) != set(ARCHIVES):
        raise Refusal("Every configured archive must be in the staged allowlist")
    for record in manifest["staged_control_files"]:
        if identity(root / record["path"])["sha256"] != record["sha256"]:
            raise Refusal("Staged control file changed")
    expected = {record["destination"] for record in manifest["source_inputs"] if record["destination"].startswith("game/")}
    expected |= {"game/Skyrim.ccc", "game/steam_appid.txt"}
    actual = {str(p.relative_to(root)) for p in (root / "game").rglob("*") if p.is_file() or p.is_symlink()}
    if expected != actual:
        raise Refusal("Unexpected private game file; only the declared allowlist is permitted")
    host_inputs()  # Recheck the fixed current-host/runtime pins, not learned values.
    return manifest


def stop_owned(process: subprocess.Popen) -> None:
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            process.wait(timeout=5)


def owned_logs(root: Path) -> list[Path]:
    found = {}
    for base in (root / "home", root / "compatdata/pfx/drive_c/users/steamuser", root / "game"):
        if not base.is_dir():
            continue
        for current, directories, files in os.walk(base, followlinks=False):
            directories[:] = [name for name in directories if not (Path(current) / name).is_symlink()]
            for name in files:
                path = Path(current) / name
                if name.lower().endswith(".log") and not path.is_symlink():
                    info = path.stat()
                    if stat.S_ISREG(info.st_mode) and info.st_size <= 32 * 1024 * 1024:
                        found[(info.st_dev, info.st_ino)] = path
    return sorted(found.values())


def terminal_event(root: Path, manifest: dict):
    for path in owned_logs(root):
        if path.name != "GrassOracle.log":
            continue
        for line in path.read_text(errors="replace").splitlines():
            begin = line.find("{")
            if begin < 0:
                continue
            try:
                event = json.loads(line[begin:])
            except (ValueError, TypeError):
                continue
            if (isinstance(event, dict) and event.get("event") == "land-supplier-terminal-v1"
                    and event.get("run_id") == manifest["run_id"] and event.get("target") == manifest["target"]):
                return event
    return None


def private_write(path: Path, data: str | bytes) -> None:
    # Proton may create shell-folder links; write only if their resolved target
    # stays in this run's private mount, never a host Documents/AppData path.
    resolved = path.resolve()
    if not resolved.is_relative_to(Path("/tmp/ogc")):
        raise Refusal("Prefix path escapes private run: " + str(path))
    resolved.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if isinstance(data, bytes):
        resolved.write_bytes(data)
    else:
        resolved.write_text(data)


def require_private_session(manifest: dict) -> None:
    if (os.environ.get("OGC_LAND_SUPPLIER_SANDBOX") != "1" or
            os.stat("/proc/self/ns/mnt").st_ino == manifest["host_mount_namespace"]):
        raise Refusal("The session entry point requires its new mount namespace")
    if manifest["shared_ipc_transport"] != shared_ipc_transport():
        raise Refusal("Private session must retain the declared Steam shared-memory transport")
    if os.stat("/proc/self/ns/pid").st_ino != manifest["host_pid_namespace"]:
        raise Refusal("Normal Steam IPC requires the declared shared PID namespace")
    record = Path("/tmp/ogc/unit-ownership.json")
    deadline = time.monotonic() + 15
    while not record.is_file() and time.monotonic() < deadline:
        time.sleep(0.05)
    ownership = json.loads(record.read_text())
    expected = manifest["supervision"]["unit"]
    group = process_cgroup()
    if ownership["unit"] != expected or not (group == ownership["control_group"] or group.startswith(ownership["control_group"] + "/")):
        raise Refusal("Session is outside the owned transient service")
    info = Path("/sys/fs/cgroup" + ownership["control_group"]).stat()
    if (info.st_dev, info.st_ino) != (ownership["cgroup_device"], ownership["cgroup_inode"]):
        raise Refusal("Session cgroup identity differs from its ownership record")


def compositor_lifetime() -> int:
    root = Path("/tmp/ogc")
    manifest = json.loads((root / "run-manifest.json").read_text())
    require_private_session(manifest)
    # KWin starts this lifetime process early. The positional session.py
    # application starts only when its Wayland and XWayland servers are ready.
    limit = 30 if manifest.get("smoke_only") else manifest["prefix_timeout_seconds"] + manifest["game_timeout_seconds"] + 60
    deadline = time.monotonic() + limit
    while time.monotonic() < deadline:
        if (root / "session-result.json").is_file():
            if not manifest.get("smoke_only"):
                return 0
            # Keep the inert compositor alive so the outer smoke exercises
            # forced cleanup through the verified, pinned cgroup.kill FD.
        time.sleep(0.1)
    return 1


def session_main() -> int:
    root = Path("/tmp/ogc")
    manifest = json.loads((root / "run-manifest.json").read_text())
    require_private_session(manifest)
    if not os.environ.get("DISPLAY") or not os.environ.get("WAYLAND_DISPLAY"):
        processes = []
        own_group = process_cgroup()
        for directory in Path("/proc").iterdir():
            if not directory.name.isdigit():
                continue
            try:
                group = process_cgroup(directory.name)
                if not (group == own_group or group.startswith(own_group + "/")):
                    continue
                processes.append({"pid": int(directory.name), "argv": (directory / "cmdline").read_bytes().decode(errors="replace").rstrip("\0").split("\0")})
            except OSError:
                pass
        dump(root / "display-startup-processes.json", processes)
        raise Refusal("Private KWin/XWayland did not supply both displays")
    if manifest.get("smoke_only"):
        # This path executes no Proton, Wine, Skyrim, or supplied probe. Its
        # only attempted outside-alias write targets a new synthetic fixture.
        source = Path(manifest["host_run_root"]) / "readonly-probe.txt"
        refused_errno = None
        try:
            fd = os.open(source, os.O_WRONLY | os.O_TRUNC)
        except OSError as error:
            refused_errno = error.errno
        else:
            os.close(fd)
        query = subprocess.run(["/usr/bin/xprop", "-root", "_NET_SUPPORTING_WM_CHECK"],
                               stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=5)
        # Deliberately escape the session's process group. It must still be
        # removed by the owned service cgroup when the compositor exits.
        child = subprocess.Popen(["/usr/bin/python3", "-c", "import time; time.sleep(600)"],
                                 stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL, start_new_session=True)
        escaped = {"pid": child.pid, "starttime": process_starttime(child.pid),
                   "process_group": os.getpgid(child.pid), "parent_process_group": os.getpgrp(),
                   "control_group": process_cgroup(child.pid)}
        result = {"schema": 1, "status": "smoke-passed" if refused_errno == errno.EROFS and query.returncode == 0 else "smoke-failed",
                  "runtime_launched": False, "outside_alias_write_errno": refused_errno,
                  "escaped_synthetic_child": escaped,
                  "private_xwayland_query_exit_code": query.returncode,
                  "private_xwayland_query": query.stdout[:1000],
                  "display": {key: os.environ.get(key) for key in ("DISPLAY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR")}}
        dump(root / "session-result.json", result)
        return 0 if result["status"] == "smoke-passed" else 1
    inherited = dict(os.environ)
    inherited.update(environment(manifest))
    result = {"schema": 1, "run_id": manifest["run_id"], "target": manifest["target"],
              "status": "not-started", "runtime_launched": False, "phases": [],
              "display": {key: os.environ.get(key) for key in ("DISPLAY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR")}}
    process = None

    def phase(label: str, argv: list[str], limit: int):
        nonlocal process
        entry = {"label": label, "argv": argv, "timeout_seconds": limit}
        result["phases"].append(entry)
        with (root / "logs" / (label + ".log")).open("wb") as output:
            process = subprocess.Popen(argv, cwd=root / "game", env=inherited, stdin=subprocess.DEVNULL,
                                       stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
            try:
                entry["exit_code"] = process.wait(timeout=limit)
            except subprocess.TimeoutExpired:
                entry["timed_out"] = True
                stop_owned(process)
                raise Refusal(label + " timed out")
            if entry["exit_code"] != 0:
                raise Refusal(label + " exited " + str(entry["exit_code"]))

    try:
        # Prefix initialization and registry transport execute Windows utilities,
        # not Skyrim; all resulting files stay on the private writable mount.
        phase("prefix-initialization", [str(PROTON / "proton"), "run", "cmd.exe", "/c", "exit"], manifest["prefix_timeout_seconds"])
        phase("prefix-quiet", [str(PROTON / "files/bin/wineserver"), "-k"], 10)
        user = root / "compatdata/pfx/drive_c/users/steamuser"
        if not user.is_dir():
            raise Refusal("Expected fresh Proton steamuser profile is absent")
        for name in ("Skyrim.ini", "SkyrimPrefs.ini"):
            private_write(user / "Documents/My Games/Skyrim Special Edition" / name, (root / "config" / name).read_bytes())
        local = user / "AppData/Local/Skyrim Special Edition"
        private_write(local / "plugins.txt", "".join("*" + name + "\n" for name in MASTERS))
        private_write(local / "loadorder.txt", "".join(name + "\n" for name in MASTERS))
        phase("registry-installed-path", [str(PROTON / "proton"), "run", "reg.exe", "add",
              "HKLM\\Software\\Wow6432Node\\Bethesda Softworks\\Skyrim Special Edition",
              "/v", "installed path", "/t", "REG_SZ", "/d", "Z:\\tmp\\ogc\\game\\", "/f"], 30)
        result["runtime_launched"] = True
        argv = [str(PROTON / "proton"), "run", "./skse64_loader.exe"]
        result["phases"].append({"label": "skse-game", "argv": argv, "timeout_seconds": manifest["game_timeout_seconds"]})
        with (root / "logs/game-process.log").open("wb") as output:
            process = subprocess.Popen(argv, cwd=root / "game", env=inherited, stdin=subprocess.DEVNULL,
                                       stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
            deadline = time.monotonic() + manifest["game_timeout_seconds"]
            while time.monotonic() < deadline:
                terminal = terminal_event(root, manifest)
                if terminal is not None:
                    result.update(status="terminal-observed", terminal=terminal)
                    break
                if process.poll() is not None:
                    # The SKSE/Proton launcher may exit while an owned Wine
                    # descendant still loads the game. Observe until terminal
                    # or the bounded deadline, then kill only this prefix.
                    result["launcher_exit_code"] = process.returncode
                time.sleep(0.25)
            else:
                result["status"] = "game-timeout"
    except (Refusal, OSError, ValueError) as error:
        result.update(status="runner-error", reason=str(error))
    finally:
        try:
            cleanup = subprocess.run([str(PROTON / "files/bin/wineserver"), "-k"], env=inherited,
                                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
            result["prefix_cleanup_exit_code"] = cleanup.returncode
        except (OSError, subprocess.TimeoutExpired) as error:
            result["prefix_cleanup_error"] = type(error).__name__
        if process is not None:
            stop_owned(process)
        dump(root / "session-result.json", result)
    return 0 if result["status"] == "terminal-observed" else 1


def run_sandbox(root: Path, manifest: dict) -> dict:
    if inspect_unit(manifest["supervision"]["unit"]).get("LoadState") != "not-found":
        raise Refusal("Fresh case requires an absent transient-unit name")
    dump(root / "launch-started.json", {"schema": 1, "utc_epoch": time.time(), "run_id": root.name})
    print(json.dumps({"status": "launching-private-virtual-session", "run_root": str(root)}), flush=True)
    process = None
    ownership = None
    handles = None
    result = {"schema": 1, "contract": CONTRACT, "run_id": root.name, "target": manifest["target"],
              "argv": manifest["argv"], "supervisor_argv": manifest["supervisor_argv"],
              "status": "not-started", "session_result": None}
    try:
        with (root / "logs/virtual-session.log").open("wb") as output:
            process = subprocess.Popen(manifest["supervisor_argv"], env=manager_environment(),
                                       stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
            result["supervisor_host_pid"] = process.pid
            deadline = time.monotonic() + 10
            while ownership is None and time.monotonic() < deadline:
                captured = capture_unit_ownership(root, manifest)
                if captured is not None:
                    ownership, handles = captured
                else:
                    if process.poll() is not None:
                        raise Refusal("Transient service exited before ownership could be established")
                    time.sleep(0.05)
            if ownership is None:
                raise Refusal("Transient-unit ownership could not be established within ten seconds")
            result["unit_ownership"] = ownership
            result["sandbox_host_pid"] = ownership["main_pid"]
            if manifest.get("smoke_only"):
                deadline = time.monotonic() + 25
                while not (root / "session-result.json").is_file() and time.monotonic() < deadline:
                    if process.poll() is not None:
                        break
                    time.sleep(0.05)
                result["status"] = "smoke-forced-cgroup-cleanup"
            else:
                try:
                    limit = manifest["supervision"]["runtime_max_seconds"] + manifest["supervision"]["timeout_stop_seconds"] + 10
                    result["sandbox_exit_code"] = process.wait(timeout=limit)
                    result["status"] = "sandbox-exited"
                except subprocess.TimeoutExpired:
                    result["status"] = "sandbox-timeout"
    except (Refusal, OSError, ValueError, subprocess.TimeoutExpired) as error:
        result.update(status="supervisor-error", reason=str(error))
    finally:
        try:
            result["unit_cleanup"] = cleanup_owned_unit(manifest, ownership, handles)
        except (Refusal, OSError, ValueError, subprocess.TimeoutExpired) as error:
            result["unit_cleanup"] = {"status": "cleanup-error", "reason": str(error), "verified_empty": False}
        finally:
            if handles is not None:
                for fd in handles.values():
                    os.close(fd)
        if process is not None:
            try:
                result["sandbox_exit_code"] = process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
            stop_owned(process)
            result["supervisor_process_reaped"] = process.poll() is not None
        result["sandbox_process_reaped"] = result["unit_cleanup"].get("verified_empty", False)
        session = root / "session-result.json"
        if session.is_file() and not session.is_symlink():
            result["session_result"] = json.loads(session.read_text())
        escaped = (result["session_result"] or {}).get("escaped_synthetic_child")
        if escaped:
            try:
                same_process = process_starttime(escaped["pid"]) == escaped["starttime"]
            except FileNotFoundError:
                same_process = False
            result["escaped_synthetic_child_gone"] = not same_process
        collected = []
        oracle = []
        for source in owned_logs(root):
            destination = root / "collected-logs" / source.relative_to(root)
            destination.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            shutil.copyfile(source, destination)
            collected.append({"path": str(destination.relative_to(root)), "sha256": identity(destination)["sha256"], "size": destination.stat().st_size})
            if source.name == "GrassOracle.log":
                oracle.append(source)
        if len(oracle) == 1:
            shutil.copyfile(oracle[0], root / "GrassOracle.log")
        result["collected_logs"] = collected
        result["oracle_log_count"] = len(oracle)
        unchanged = True
        for record in manifest["source_inputs"]:
            current = identity(Path(record["source"]), full_hash=False)
            unchanged &= all(current[key] == record[key] for key in ("size", "device", "inode", "mtime_ns", "ctime_ns"))
        result["source_metadata_unchanged"] = unchanged
        result["conclusion_scope"] = "Runner transport only; validate probe events separately before drawing native LAND conclusions. Persistent original files are read-only; host /dev/shm, IPC and PID namespaces are shared for Steam. Cleanup targets retained descriptors for the verified per-case cgroup; the service runtime/stop deadlines also bound owned descendants."
        dump(root / "runner-result.json", result)
    return result


def launch(args) -> dict:
    root = run_root(args.run_root, must_exist=True)
    return run_sandbox(root, verify_stage(root))


def smoke(args) -> dict:
    root = run_root(args.run_root)
    pins = [pinned(Path(path), value) for path, value in HOST_PINS.items()]
    root.mkdir(mode=0o700)
    for name in ("game", "home", "logs", "xdg-runtime"):
        (root / name).mkdir(mode=0o700)
    stage_entrypoints(root)
    (root / "readonly-probe.txt").write_text("synthetic fixture must remain unchanged\n")
    manifest = {"schema": 1, "contract": CONTRACT, "run_id": root.name, "host_run_root": str(root),
                "target": {"worldspace_form_id": "0x0000003C", **CASES["18df"]}, "smoke_only": True,
                "source_inputs": [], "host_inputs": pins,
                "shared_ipc_transport": shared_ipc_transport(),
                "runner_sha256": identity(root / "runner.py")["sha256"],
                "host_mount_namespace": os.stat("/proc/self/ns/mnt").st_ino,
                "host_pid_namespace": os.stat("/proc/self/ns/pid").st_ino}
    manifest["environment"] = environment(manifest)
    manifest["argv"] = sandbox_command(root, manifest)
    manifest["supervision"] = supervision_profile(root, manifest)
    manifest["supervisor_argv"] = supervisor_command(root, manifest)
    manifest["manager_environment"] = manager_environment()
    dump(root / "run-manifest.json", manifest)
    result = run_sandbox(root, manifest)
    result["synthetic_source_unchanged"] = (root / "readonly-probe.txt").read_text() == "synthetic fixture must remain unchanged\n"
    dump(root / "runner-result.json", result)
    return result


def main() -> int:
    if sys.argv[1:] == ["_session"]:
        try:
            return session_main()
        except (Refusal, OSError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
            # Publish startup refusals too, so the private compositor exits
            # promptly instead of waiting for its outer safety deadline.
            root = Path("/tmp/ogc")
            manifest = json.loads((root / "run-manifest.json").read_text())
            require_private_session(manifest)
            dump(root / "session-result.json", {"schema": 1, "status": "session-startup-error",
                 "reason": str(error), "runtime_launched": False,
                 "display": {key: os.environ.get(key) for key in ("DISPLAY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR")}})
            return 1
    if sys.argv[1:] == ["_lifetime"]:
        return compositor_lifetime()
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("preflight", "stage"):
        child = sub.add_parser(name)
        child.add_argument("--run-root", type=Path, required=True)
        child.add_argument("--case", choices=CASES, required=True)
        child.add_argument("--game-root", type=Path, default=PROJECT / "Skyrim Special Edition")
        child.add_argument("--dll", type=Path, required=True)
        child.add_argument("--dll-sha256", required=True)
        child.add_argument("--address-library", type=Path, default=ADDRESS_DEFAULT)
        child.add_argument("--timeout", type=int, default=150, choices=range(30, 301), metavar="30..300")
        child.add_argument("--prefix-timeout", type=int, default=90, choices=range(30, 301), metavar="30..300")
    child = sub.add_parser("launch")
    child.add_argument("--run-root", type=Path, required=True)
    child = sub.add_parser("smoke", help="Virtual display and read-only mount test; never executes Proton/Wine/game")
    child.add_argument("--run-root", type=Path, required=True)
    args = parser.parse_args()
    try:
        if args.command == "preflight":
            root = run_root(args.run_root)
            result = {"status": "preflight-passed", "runtime_launched": False, "run_root": str(root),
                      "target": CASES[args.case], "host_inputs": host_inputs(),
                      "steam_sdk_links": steam_sdk_link_specs(),
                      "shared_ipc_transport": shared_ipc_transport(),
                      "source_inputs": source_inputs(args),
                      "limitation": "Does not execute bwrap/compositor/Proton or establish runtime compatibility; BSA SHA256 values are recorded during stage."}
        elif args.command == "stage":
            result = stage(args)
        elif args.command == "launch":
            result = launch(args)
        else:
            result = smoke(args)
        print(json.dumps(result, indent=2, sort_keys=True), flush=True)
        if args.command == "launch":
            session = result.get("session_result") or {}
            return 0 if (session.get("status") == "terminal-observed" and result.get("source_metadata_unchanged")
                         and result.get("unit_cleanup", {}).get("verified_empty")) else 1
        if args.command == "smoke":
            return 0 if ((result.get("session_result") or {}).get("status") == "smoke-passed"
                         and result.get("synthetic_source_unchanged") and result.get("escaped_synthetic_child_gone")
                         and result.get("unit_cleanup", {}).get("verified_empty")) else 1
        return 0
    except (Refusal, OSError, ValueError, KeyError, configparser.Error) as error:
        print(json.dumps({"status": "refused", "reason": str(error),
                          "runtime_launched": None if args.command == "launch" else False}), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
