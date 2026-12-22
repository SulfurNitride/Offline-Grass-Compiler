# ADR-0109: Compile-time exact F-284B host-helper profiles

- Status: Accepted for inert observer research
- Date: 2026-09-12

## Context

The retained F-284B/F-284C observer pins from the former Fedora host refuse
the current CachyOS `/usr/bin/bwrap`, `/usr/bin/systemd-run`, and
`/usr/bin/systemctl` bytes. All three current helpers match their locally
cached signed package members. A read-only `/proc/PID/exe` check also matches
the running `systemd --user` executable file to the installed/cached systemd
package. Package-source provenance and its limits are in the
[host audit](../experiments/cachyos-runtime-prerequisite-audit.md). Host
versions or package labels alone are not authority to execute an observer.

## Decision

The Linux CMake build accepts exactly two compile-time
`OGC_F284B_HOST_PROFILE` values: `fedora-reviewed` (default) and
`cachyos-2026-09-12` (explicit opt-in). An unknown value is a configure error.
Each profile embeds fixed size and SHA-256 identities for the three absolute,
root-owned host helper paths; no runtime flag, environment variable, mutable
path, package metadata, or caller-provided hash can select or learn a pin.
The profile definition propagates through both production and test-linked
bootstrap libraries to their consumers, so descriptor authentication and
test expectations compile against the same fixed identity.

The former default profile retains its exact historical bytes and continues
to refuse the new host. The CachyOS profile is a distinct build artifact for
inert namespace and synthetic user-manager research. `--launch` remains
hard-closed in the production ELF for either profile. The user manager's
`/proc/PID/exe` identity is an external per-run audit, not an unchecked
runtime inference from `Version` and not an authorization to launch Skyrim.

The opt-in live user-manager test has a separate `--transport-only` mode that
executes only synthetic F-284B descriptor and joined lifecycle proofs. Its
full mode preflights the private F-284C source-map fixture before starting
any unit and returns code 77 when that fixture is absent. This prevents
missing private staging inputs from being reported as transport failures.

## Consequences and evidence boundary

The exact CachyOS profile passed the existing pinned-host inert namespace
CTest and the full 61/61 CTest suite. An opt-in transport-only run on the
authenticated current user manager passed twice per main transport and
joined lifecycle, plus bounded descendant/timeout/refusal cases; all its
transient units were collected. The full F-284C staging proof remains unrun
because `runtime/private/f284c-source-map.json` is absent. A later read-only
audit also found seven current Steam/Proton candidate sizes outside the fixed
F-284C identity set and no installed gamescope; restoring only the map would
not make that proof runnable. These are
synthetic observer results, not native Proton/Wine or collision-scene
evidence. The [host audit](../experiments/cachyos-runtime-prerequisite-audit.md)
records exact binary/source hashes and reproduction. Future host updates
require a new reviewed profile and fresh behavior, not replacement of a
retained pin or silent reuse of this profile.
