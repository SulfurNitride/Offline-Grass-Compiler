# ADR-0025: Bounded native REFR transform probe

Date: 2026-08-20

Revision: 2026-08-21 — instruction-boundary-aware control-flow completeness,
exact unwind-entry enforcement and review corrections, canonical candidate
aliases, explicit schema-1 partial import, descriptor-backed
private runner hardening, and bounded diagnostic finalization.

## Status

Accepted for an opt-in development-only capture boundary. No offline or CGID
behavior is promoted by this ADR.

## Decision

Keep native REFR transform observation separate from the default grass oracle
and collision-loader modes. The `refr-transform` mode must resolve only
Address Library ID 19753 for Skyrim 1.6.1170, verify RVA `0x2E8890`, derive the
exact loaded function interval with `RtlLookupFunctionEntry`, and fail closed
on absent, inconsistent, unreadable, or non-executable bounds. It may load the
controlled Riverwood fixture but may not mutate reference DATA or invoke a
user modlist.

Capture records contain only stable fixture/form identities, raw input/output
binary32 bits, normalized code-range RVAs, per-range control-flow completeness
flags, aggregate completeness flags, and hashes. The code-range classifier is
the pinned Zydis 4.1.1 x86-64 long-mode decoder. It proves only instructions
reachable from range entry zero, claims exact non-overlapping boundaries,
requires in-range relative branch destinations to land on boundaries, follows
conditional target/fallthrough and unconditional target edges, models
in-range near-call entries plus fallthrough, and treats near `RET` as terminal.
It returns direct near relative calls for the bounded closure. Unsafe,
truncated, unresolved, indirect/far/system/privileged, branch-out-of-range,
middle-target, overlap, and deterministic cap conditions fail closed; the
observed legitimate `EB 0A` is not partial when its target is a proven
boundary. Unreachable bytes are outside this entry-reachability proof.
The Address Library target must equal the exact unwind-range begin, and every
out-of-range direct call must resolve to its callee unwind begin; interior or
funclet entries fail partial and are never queued. Undefined `UD0`/`UD1` are
rejected alongside `UD2`; transaction instructions remain unresolved. Zydis
4.1.1 classifies `JRCXZ`, `LOOP`, `LOOPE`, and `LOOPNE` as short
`ZYDIS_CATEGORY_COND_BR` forms, and their conditional target/fallthrough paths
are both explored.
Pending closure items are copied before vector growth. No arbitrary-entry
coverage is claimed.
The only unwind-less fallback is the exact controlled pair allowlist
`24374→24375` (`0x3A8DF0..0x3A8E10`) and `109629→109630`
(`0x153B7A0..0x153B7F8`). Both endpoints are resolved with `REL::ID`; the
next ID is only a bounded read envelope. The fallback requires exact target,
RVA, ordering, module, readable/executable, and no-unwind-overlap checks, then
reuses the same Zydis CFG from the leaf start. It is scoped by the existing
isolated executable/plugin/address-library identity gates and is not a generic
nearest-ID rule. Its acceptance remains unconfirmed until a future authorized
capture.
Private raw bytes/logs remain under ignored `captures/private/`. A public
summary requires exactly three distinct fresh process tokens, identical
normalized semantics, complete direct-callee/control-flow evidence, and
explicit axis plus noncommuting observations. Candidate uniqueness is by the
canonical equivalence class `(order,signs,transpose) ~
(reverse(order),-signs,!transpose)`; aliases are reported rather than guessed.
The default schema-2 parser rejects schema 1. An explicit
`--legacy-schema-1-partial` path imports only the known archived schema-1 shape
in memory, forces `partial-code` and missing control-flow completeness, and
cannot satisfy the promotion gate.

The private runner quarantines its fresh runtime child under a randomized
name, revalidates identity before deletion, and leaves residue on detected
replacement. Adversarial same-UID concurrent namespace mutation is outside
the guarantee of the portable Python API. Its finalization redirects Gamescope
output into the dedicated child, waits for graceful output completion after
prefix shutdown before escalation, discovers exactly one owner-only Oracle log
under the isolated Documents root without following symlinks, and always
attempts owner-only metadata/hash preservation for incomplete outcomes when
the initialized state permits it. The
metadata and exact existing-artifact manifest are readback-verified; write or
cleanup failure cannot claim success. `proton-logs` is optional diagnostic
output outside the success manifest, and a still-owned child is retained. A
successful record additionally requires the completion marker, schema-2 record,
all expected artifacts, and complete runtime cleanup; a single valid record is
not sufficient for native promotion.

The first valid corrected-schema retry is retained as `partial-code`: it has
295 samples and three ranges, complete direct-callee and sample-selection
flags, but incomplete control-flow data because the target range is
incomplete. This boundary is evidence for the capture contract only. This
milestone supplies the instruction-boundary-aware decoder and recursively
analyzes the bounded direct-call closure; no new capture or promotion is
implied, and repeated runs must not weaken the existing false-complete gate.

## Consequences

The current normalized placement adapter remains diagnostic. REFR-to-NiAV/root,
world/CELL attachment, enable/parent behavior, body identity, and collision
transform composition need later independent fixtures and cannot be inferred
from this probe.
