# Experiment: runtime prerequisites after the CachyOS move

Date: 2026-09-07; read-only and opt-in synthetic follow-ups 2026-09-12

## Question and boundary

Which previously reviewed host identities prevent the retained F-284B/F-284C
observer experiments from running on this machine, and what evidence must be
renewed before treating the old results as applicable here?

The September 7 baseline read public executable metadata and the installed
package database without contacting the user manager. The September 12
follow-up also read cached package archives, pinned packaging source, and the
existing user manager's reported version. A later read-only, noninteractive
root inspection authenticated that manager's `/proc/PID/exe` file. Those audit
phases created no service or namespace. The separately labeled opt-in inert
tests below did create namespaces and synthetic transient units. No phase
changed a retained pin or opened the native launch gate.

## 2026-09-12 running user-manager executable follow-up

**Confirmed (read-only live process/file identity):** the existing
`/usr/lib/systemd/systemd --user` process, PID 1109 and UID 1000, began at
2026-09-12 12:58:29 America/Chicago. The local package database records
systemd `261.3-1` installation at 04:06:51 the same day. The manager reports
`Version=261.3-1-arch` and `Architecture=x86-64`. A same-UID ordinary read of
`/proc/1109/exe` and `/proc/1109/maps` was permission denied. A
noninteractive `sudo -n` **read-only** hash and stat of `/proc/1109/exe`
succeeded: its SHA-256 is
`f1e4548165ccc5dba9b26c83a89b9cb4863a0a383b260bd8cf47f3fbbb780401`,
size 172,056, device 36, inode 1,281,707, root-owned mode `0755`.
`/proc/1109/exe` resolves to `/usr/lib/systemd/systemd`; the installed path
has the same digest and device/inode/size/ownership/mode. Extracting
`usr/lib/systemd/systemd` from the cached signed
`systemd-261.3-1-x86_64.pkg.tar.zst` reproduces the same SHA-256.
The process-start/installation timing and exact `/proc/PID/exe` file identity
are independently consistent with the current package. This authenticates
the running manager's executable **file** bytes, not every memory page or
its behavior under the F-284B/F-284C transport protocol.

Reproduce the public read-only subset while the same PID remains live:

```bash
ps -p 1109 -o pid=,uid=,lstart=,cmd=
systemctl --user show -p Version -p Architecture
sudo -n readlink /proc/1109/exe
sudo -n stat -Lc '%d %i %u %g %a %s %n' /proc/1109/exe
sudo -n sha256sum /proc/1109/exe
stat -Lc '%d %i %u %g %a %s %n' /usr/lib/systemd/systemd
sha256sum /usr/lib/systemd/systemd
bsdtar -xOf /var/cache/pacman/pkg/systemd-261.3-1-x86_64.pkg.tar.zst \
  usr/lib/systemd/systemd | sha256sum
```

Do not reuse PID 1109 blindly after it exits; identify the current
`systemd --user` process and compare its PID/start time before repeating.
No transient unit, observer, namespace, game process, or pin change was used
at this read-only checkpoint. The later opt-in inert tests below address
namespace and descriptor-transport behavior separately.

## 2026-09-12 explicit current-host inert observer profile

**Confirmed (fixed opt-in build):** the Linux CMake option
`OGC_F284B_HOST_PROFILE=cachyos-2026-09-12` embeds the exact cached-package-
consistent sizes and SHA-256 values above for `/usr/bin/bwrap`,
`/usr/bin/systemd-run`, and `/usr/bin/systemctl`. The default
`fedora-reviewed` build retains all former pins and refuses this host before
creating fixtures. Unknown profile strings fail configuration. The profile
choice is compile-time only and is recorded in
[ADR-0109](../decisions/0109-compile-time-f284b-host-helper-profiles.md).
The current-profile production bootstrap ELF SHA-256 is
`65efd1c736487247d7fedf21e4dad692cb87c7c0548dda308e47d6b056f9cdd1`;
the default-profile ELF SHA-256 is
`e87b401103d43d51afa5d5b355cc671909da4d82223f34f8d592974bc607d951`.
The source snapshot SHA-256 values are `offline/CMakeLists.txt` =
`04dabe2c1b914a5ee70593128eacb8e0ebd06c501c7ec2219f1067169ed31f7c`,
`offline/include/ogc/F284bBootstrap.h` =
`e5e1bed61b1b36532e0b9169ee34b2491012338773d49f7ccf3dd6b8a262fbc5`,
and `offline/src/F284bBootstrap.cpp` =
`c4d706c17ba80253a53c233ce2646d67b98e1e8abf2514ffe3035aa2beade1c7`.

The current-profile build passed the existing exact-helper inert namespace
CTest (1/1), then the complete CTest set (61/61, including that test).
After the later duplicate-LAND diagnostic change in the separate compiler
CLI, a rebuild again passed 61/61. The bootstrap ELF retained SHA-256
`65efd1c736487247d7fedf21e4dad692cb87c7c0548dda308e47d6b056f9cdd1`,
and the ignored latest CTest log SHA-256 is
`e62ea21b1cedd27f47f502fa561408af54b14cc3c96a3c62a469cda473ae121e`.
The default-profile `offline_f284b_bootstrap_tests` still exited 1 with its
explicit pinned-host prerequisite message. The inert suite covers sealed
snapshots, same-inode/path mutation barriers, restricted namespace mounts,
hostile environment, bounded failure, and descendant cleanup. A separate
minimal current-bwrap `--unshare-all --unshare-user --disable-userns` command
also exited zero. Neither result executes Skyrim or alters a game profile.

**Confirmed (opt-in synthetic user-manager transport):** the live test's
`--transport-only` mode passed against the already authenticated manager:
two 22-descriptor transports, two joined sealed lifecycles, descendant
completion/timeout controls, and joined-prefix refusal cases. It created
12 distinct uniquely named transient test units and collected all 12; no
`ogc-f284b-*` user units or `/run/user/1000/ogc-f284b-user-manager-*` fixture
roots remained afterward. Every printed result reported
`runtime_launched=false`; the 5,070-byte local log SHA-256 is
`ed4972e6bac6e7a255d1e9bf165df2a7d53bfb108ae7c22a4d6bd7f87ca5d70c`.
The test-only source SHA-256 is
`895fe275183b8e8f49b46dd4c265853a41585c3991322f2230187ef074586b69`;
the test executable SHA-256 is
`49a10d13f48b52eb2052a18e10b0deb6c3c09dece6b4cefc9a4372d82528b197`.

The original full-test invocation reached those F-284B checks but failed
later because `runtime/private/f284c-source-map.json` is absent; its
subsequent F-284C assertion failures were fixture-prerequisite effects, not
transport observations. The test now checks that input before any unit and
returns code 77 with the missing path. `--transport-only` excludes F-284C
staging; it is not a substitute for that proof. The full F-284C staging and
real-parent experiments, Proton/Wine lifecycle, loaded-code attestation,
native scene evidence, and `--launch` remain **Unknown/closed**.

**Confirmed (portable Python retest):** the F-284B and runner Python test
modules accept `OGC_F284B_TEST_NATIVE` for an explicit executable while
retaining their historical `build/offline` default. With the current-profile
bootstrap, `python3 -m unittest discover -s tests -p
'test_loaded_code_attestation_*.py'` passed all 58 tests in 7.316 seconds.
The local log SHA-256 is
`8f417ef4447adb262e9cb29c29389f7036fc1ecc9686d94a99def48db2441607`;
the two modified test-source SHA-256 values are
`tests/test_loaded_code_attestation_f284b.py` =
`11c57dc7391f36430a1debe6b2db8d22f63f48510dee22b9b564664d662a5708`
and `tests/test_loaded_code_attestation_runner.py` =
`08e3d1565d27a838b293443aff7bebd25a77afa3a27d4f5eafa15d308576de89`.
This resolves the earlier six host-pin failures in this portable suite; it
does not constitute a native loaded-code attestation.

**Confirmed (read-only F-284C fixed-input inventory):** the retained twelve
labels are fixed at `offline/src/F284bBootstrap.cpp:1818-1831` (source SHA-256
`c4d706c17ba80253a53c233ce2646d67b98e1e8abf2514ffe3035aa2beade1c7`),
and the real-parent staging paths are specified at
`scripts/observer-loaded-code-attestation-f284b-lifecycle.sh:1977-2011`
(source SHA-256
`aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be`).
The read-only September 12 candidate search found:

| Retained label(s) | Exact local candidate | Current installed candidates |
| --- | --- | --- |
| Address Library | Three user-owned files, including one in another CommonLib test tree, each 795,129 bytes and exact retained SHA-256 | — |
| SKSE loader, Skyrim image, GrassOracle | Existing project-adjacent files have exact retained sizes and SHA-256 | — |
| Gamescope | None in inspected `/usr`, `/opt`, and user-local trees; `pacman -Q gamescope` reports uninstalled | No candidate |
| Proton script | None | Four Steam-tree candidates: 95,103–134,046 bytes versus retained 88,099 |
| Steamclient 32/64 | None | 49,104,528 / 46,728,928 bytes versus retained 48,880,896 / 46,520,512 |
| Wine64 and wineserver | None | The Steam-tree `wine64` is 16,952 versus retained 16,904; four wineservers are 847,552–967,568 versus retained 729,712 |
| Ntdll Unix and Windows | None | Four pairs range 755,776–881,432 / 1,153,820–1,296,754 bytes versus retained 725,048 / 1,121,318 |

The four exact labels are address-library, skse-loader, skyrim-image, and
grassoracle. Seven inspected current Steam/Proton labels fail by size alone;
gamescope has no available candidate in the searched roots. The required
private map is still missing as noted above. Thus supplying only that map
would not pass the fixed-input snapshot. This candidate audit neither proves
that no historical copy exists elsewhere nor authorizes a new identity set.
It read metadata and hashes only; no source file was copied or executed.

Reproduce the bounded opt-in checks without a game process:

```bash
cmake -S offline -B build/offline-sep12-host -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DOGC_F284B_HOST_PROFILE=cachyos-2026-09-12 \
  -DCMAKE_PREFIX_PATH="$PWD/build/native-zydis/x64-linux;$PWD/build/offline-vcpkg/vcpkg_installed/x64-linux"
cmake --build build/offline-sep12-host --parallel 4
ctest --test-dir build/offline-sep12-host -L pinned-host \
  --output-on-failure --no-tests=error
ctest --test-dir build/offline-sep12-host --output-on-failure \
  --parallel 4 --no-tests=error
OGC_F284B_TEST_NATIVE="$PWD/build/offline-sep12-host/ogc_f284b_bootstrap" \
  python3 -m unittest discover -s tests \
  -p 'test_loaded_code_attestation_*.py'
OGC_F284B_ENABLE_LIVE_USER_MANAGER=1 \
  build/offline-sep12-host/offline_f284b_user_manager_transport_tests \
  --transport-only
```

The final command intentionally creates transient synthetic user services;
its opt-in environment variable remains mandatory. Recheck the current
manager's `/proc/PID/exe` identity and installed helper digests first. The
full mode should report `F-284C staging prerequisite unavailable` and exit
77 until a separately reviewed private source map is present. This profile
does not make production native launch available.

## 2026-09-12 public helper and package follow-up

**Confirmed (local public bytes):** bubblewrap remains `0.12.0-1.1` and its
root-owned `0755` `/usr/bin/bwrap` is still 88,560 bytes with SHA-256
`c80a86dbf86f4e855e99139b77024725636037d690ef0ac30e398f2272bfcd51`.
The installed systemd package is now `261.3-1` (installed September 12),
superseding the September 7 `261.2-1` baseline. Its root-owned `0755`
`/usr/bin/systemd-run` is 101,264 bytes with SHA-256
`11d6ca2189f5b3e62dc34cc3096ce0607c335ad1c82f8bad5869dede97d2a036`;
`/usr/bin/systemctl` is 311,960 bytes with SHA-256
`453867b877a2ea336e77204748cf967ae6e3a95f46e8a4b7c6f7f3d444e88d2e`.
All three still differ from the retained project pins below.

The cached bubblewrap archive SHA-256 is
`7c090919ee26d94b16ccf172e82542b093007dc1e99e01e2d5393adb5846fcf6`;
the cached systemd archive SHA-256 is
`8bb07794de615af02d07c672ac38bbb4833793a3c5a9c9af5b4e7667da4b2a4d`.
Extracting `usr/bin/bwrap`, `usr/bin/systemd-run`, and `usr/bin/systemctl`
from those archives reproduces each installed executable's digest exactly.
The local package database reports signature validation for both packages.
This is a local byte-consistency check, not a claim that either binary's
behavior is established by a version or source label.

**Confirmed (pinned package-source context):** the cached systemd archive's
`.BUILDINFO` records PKGBUILD SHA-256
`fd919cdfe147d814bb0ed24d6adac377884e261c2e93f1c013ca40ef9d8af2ce`.
It exactly matches [Arch systemd packaging commit
`11924369f62a091abdb6adc1283c930ceb0173b1`,
`PKGBUILD:21-22,41-42,145-147`](https://gitlab.archlinux.org/archlinux/packaging/packages/systemd/-/blob/11924369f62a091abdb6adc1283c930ceb0173b1/PKGBUILD#L21-42),
which declares version `261.3-1`, selects signed upstream `v261.3`, and sets
the Arch version tag. The cached CachyOS bubblewrap archive instead records
PKGBUILD SHA-256
`d77e18da8f56934e9ae9127ddea5c776acdc13744383262ac8db18fc4a2864be`,
which differs from the [Arch bubblewrap `0.12.0-1` recipe at commit
`de3ede1da96bc18e87fe7f6f54ff08b38f814bcf`,
`PKGBUILD:5-7,24-25,35-44`](https://gitlab.archlinux.org/archlinux/packaging/packages/bubblewrap/-/blob/de3ede1da96bc18e87fe7f6f54ff08b38f814bcf/PKGBUILD#L5-44)
(`7df6166e1a207355d8d9a7b230929ace15cea6edc52b3987658ae2b734648a6c`).
**Confirmed (hash-equivalent recipe candidate):** replacing only `pkgrel=1`
with `pkgrel=1.1` at that pinned recipe's line 7 yields SHA-256
`d77e18da8f56934e9ae9127ddea5c776acdc13744383262ac8db18fc4a2864be`,
exactly the `.BUILDINFO` PKGBUILD digest. The archive also records its
`buildenv` and `options` fields; the match identifies the recorded recipe
bytes to the strength of SHA-256, but it does not independently reproduce the
CachyOS build or establish namespace behavior. **Inference:** CachyOS used
the Arch recipe with that one-line release modification. Exact compiler
invocations and runtime behavior remain unverified.

At the earlier unprivileged-only checkpoint,
`systemctl --user show -p Version -p Features -p Architecture` reported
`Version=261.3-1-arch`; attempts to read `/proc/*/exe` were permission denied.
That checkpoint did not authenticate the executable. The read-only root
follow-up above now authenticates its executable file. No transient unit or
service was created; behavioral compatibility remains **Unknown**.

Reproduce the local public-byte subset without starting an observer:

```bash
sha256sum /usr/bin/bwrap /usr/bin/systemd-run /usr/bin/systemctl
pacman -Qi bubblewrap systemd
sha256sum /var/cache/pacman/pkg/bubblewrap-0.12.0-1.1-x86_64_v4.pkg.tar.zst \
  /var/cache/pacman/pkg/systemd-261.3-1-x86_64.pkg.tar.zst
systemctl --user show -p Version -p Features -p Architecture
```

The recipe-hash comparison can be repeated after checking out the pinned Arch
bubblewrap packaging commit:

```bash
python3 - <<'PY'
from pathlib import Path
import hashlib
source = Path('.cache/session-2026-09-12/arch-bubblewrap-0.12.0-1/PKGBUILD').read_bytes()
assert source.count(b'pkgrel=1\n') == 1
candidate = source.replace(b'pkgrel=1\n', b'pkgrel=1.1\n')
print(hashlib.sha256(candidate).hexdigest())
PY
```

## 2026-09-07 observed identities (historical)

**Confirmed (local file reads):** all three paths below are regular files,
not symlinks, owned by UID/GID zero with mode `0755`. Each differs from the
retained exact byte identity.

| Public executable | Retained pin size | Current size | Current SHA-256 |
| --- | ---: | ---: | --- |
| `/usr/bin/bwrap` | 86,552 | 88,560 | `c80a86dbf86f4e855e99139b77024725636037d690ef0ac30e398f2272bfcd51` |
| `/usr/bin/systemd-run` | 103,128 | 101,264 | `e14f7e69b1c30ae2135de4abc8df315fe2f23a92ab5ee39d41d4fa5f0b0c6339` |
| `/usr/bin/systemctl` | 326,512 | 311,960 | `afe98ef3d55f504b37c6e7eb7da21a639ae7fb558f4c9024c89abb580a703255` |

The local package database reports `bubblewrap 0.12.0-1.1` and
`systemd 261.2-1`. Package metadata does not prove which manager code is
currently loaded, package provenance, or the behavior of these tools.

The retained project source bindings are:

- `offline/include/ogc/F284bBootstrap.h:13-16`, source SHA-256
  `828e05daae256bca0cd2c704fa84151af4f344e4438c64d6c54193b4491067dd`:
  bwrap pin `139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc`.
- `offline/src/F284bBootstrap.cpp:1782-1789`, source SHA-256
  `59529661981fd28e711ae45e6289f6f441c8297291fb6c09548485042245379d`:
  systemd-run pin `19ec11bf309a5df0a38328f03947f024937f2b22d09bcff0bfe7512eded37b02`
  and systemctl pin `1829004af3ea13fff8146b8accef95156f9c81902b60c42a51f5a9c8d143a8b6`.

These source files were already present as uncommitted project work. Their
content hashes identify the inspected local snapshot; they are not upstream
commit claims. No host executable bytes are stored in repository evidence.

`F284bBootstrap.cpp:182-209` checks held/public identity, regular-file type,
root ownership, exact mode, size, digest, and unchanged metadata. The current
bwrap fails its retained size prerequisite before namespace execution. The
session's portable build/test work preserves this refusal and the existing
runtime gate.

## Original follow-up design and current boundary

**Hypothesis:** the existing inert namespace and descriptor-transport contracts
can be re-established on the current host after a separately recorded host
migration. Version numbers and replacement digests alone cannot establish it.

1. Review current public-tool package/source provenance and identify the exact
   installed and running manager surfaces. Pin any upstream source evidence to
   commits and file/line locations before drawing behavioral conclusions.
2. Record the intended host-profile change as an architectural decision,
   preserving exact identity refusal rather than learning replacement hashes
   from mutable paths during execution.
3. Re-run the existing inert namespace fixtures on that reviewed profile,
   including mutation, descriptor, mount, hostile-environment, and cleanup
   cases. Keep the portable snapshot test distinct from namespace evidence.
4. Re-establish the opt-in synthetic user-manager and joined lifecycle proofs
   before attributing their historical descriptor/staging/cleanup results to
   this host. Native Proton/Wine behavior and loaded-code attestation require
   their own later experiment; successful inert transport does not open the
   production launch gate.

Steps 1-3 and the F-284B transport/ joined-lifecycle portion of step 4 now
have current-host evidence above. **Unknown:** the full F-284C staging and
real-parent proofs without the private source map, Proton/Wine lifecycle,
native game compatibility, and loaded-code attestation. The existing F-284C
staging proof is historical evidence from the former host. See the
[retained observer experiment](loaded-code-attestation-v8-f284b.md) and
[current checkpoint](../STATUS-2026-10.md).
