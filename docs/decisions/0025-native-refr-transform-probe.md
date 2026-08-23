# ADR-0025: Bounded native REFR transform probe

Date: 2026-08-20

Revision: 2026-08-23 — instruction-boundary-aware control-flow completeness,
exact unwind-entry enforcement and review corrections, canonical candidate
aliases, explicit schema-1 partial import, descriptor-backed
private runner hardening, bounded diagnostic finalization, and the bounded
direct tail-transfer closure, and the clean-room binary32 comparator. The
controlled transform fixture now uses the exact six-reference Tamriel CELL
contract plus fully-loaded/attach-event lifetime gates.

## Status

Accepted for an opt-in development-only capture boundary. No offline or CGID
behavior is promoted by this ADR.

## Decision

Keep native REFR transform observation separate from the default grass oracle
and collision-loader modes. The `refr-transform` mode must resolve only
Address Library ID 19753 for Skyrim 1.6.1170, verify RVA `0x2E8890`, derive the
exact loaded function interval with `RtlLookupFunctionEntry`, and fail closed
on absent, inconsistent, unreadable, or non-executable bounds. It may load the
controlled Tamriel fixture but may not mutate reference DATA or invoke a user
modlist.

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
The only unwind-less fallback is the exact controlled two-entry allowlist:
`24374→24375` (`0x3A8DF0..0x3A8E10`) and `109629→109630`
(`0x153B7A0..0x153B7F8`). Both endpoints are resolved with `REL::ID`; each
next ID is only a bounded read envelope. The fallback requires exact target,
RVA, ordering, module, readable/executable, and no-unwind-overlap checks, then
reuses the same Zydis CFG from the leaf start. It is scoped by the existing
isolated executable/plugin/address-library identity gates and is not a generic
nearest-ID rule.

Reachable direct unconditional near/short JMPs that leave their current exact
range are structured tail-transfer edges. They have no local fallthrough and
are resolved through the same bounded closure as direct CALLs, with primary
`RtlLookupFunctionEntry`, exact unwind-begin enforcement, overlap/cap/overflow
checks, and explicit unresolved diagnostics. External conditional branches
remain partial. The legacy schema-2 `direct_callee_complete` field covers
both bounded direct CALL and unconditional tail-transfer closure.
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

The promotion comparator is explicitly clean-room and bounded. It rounds every
documented intermediate to IEEE binary32, implements the tiny and split-pi
normal paths with nearest-even reduction and the audited four-term Horner
polynomial, and evaluates the right-associated
`Rx(-x) * (Ry(-y) * Rz(-z))` product with left-associated binary32 sums
inside each matrix element. It supports only finite logical lanes with
`abs(v) < 10000.0f`, including the cosine lane after the `pi/2_f32` addition;
unsupported lanes are explicit inconclusive evidence. The prior host-float64
epsilon comparison is retained only as a diagnostic and is never promotion
eligible. Promotion requires supported lanes, exact 9/9 matrix bits for every
sample, one canonical equivalence class with aliases reported, complete
fixture/code gates, and exact three-run semantic agreement. This implementation
and its synthetic tests are Confirmed. Three exact six-reference live runs
agree at 54/54 bits and pass the strict promotion gate; unrestricted
finite-domain coverage remains Unknown.

The transform fixture is exact and deterministic: Tamriel worldspace
`0x0000003C`, exterior coordinates `(5,35)`, resolved CELL `0x0000392C`, and
the six sorted static REFR IDs `0x000FF3E0`, `0x000FF3E1`, `0x000FF3F7`,
`0x000FF3F8`, `0x000FF402`, and `0x00100591`. Selection requires each ID once,
Reference form type, the exact parent CELL, finite values, and the audited
input angle bits. The engine load seam is asynchronous: capture waits for the
exact CELL fully-loaded event and observes each allowlisted REFR on its
attachment event, reducing it immediately to a normalized sample. Repeated
notifications for the same unique FormID are idempotent. Unrelated runtime
occupants are not authored stock children and cannot enter the allowlist;
missing, duplicate, changed, or unsafe expected samples remain incomplete.
Schema-2 identity is
`tamriel-cell-0000392c-transform-set-v1`. The archived Riverwood identity is
accepted only by the explicit schema-1 partial migration and is never
relabelled as the new fixture. No base-object/vtable traversal is inferred.
Three final-source runs are ready and satisfy the promotion requirement. The
separate bounded offline convention is recorded in ADR-0027.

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
incomplete. This boundary is evidence for the capture contract only. That
earlier milestone supplied the instruction-boundary-aware decoder and
recursively analyzed the bounded direct-call closure; it did not itself imply
a new capture or promotion, and repeated runs were not to weaken the existing
false-complete gate.

**Confirmed normalized follow-up boundary:** One later 2026-08-21 isolated
schema-2 capture completed operationally with owner-only artifacts and an
exact manifest. It had 295 samples, six ranges, complete sample selection,
and incomplete direct-callee/control-flow completeness. Both existing leaf
fallbacks were accepted; `0x3A8DF0..0x3A8E10` was CFG-complete, while
`0x153B7A0..0x153B7F8` failed `branch_out_of_range` at reachable E9 sites
`0x153B7C8` and `0x153B7F1`, both targeting `0x153C450`. The capture lacked
X-only input and had zero exact matrix classes, so it was not promotable and
no repeat was justified. Bounded PE metadata confirms the target interval is
unwind-backed, not a third leaf. Matching loaded unwind lookup and successful
post-change tail-closure runtime behavior remain inferences until a future
capture.

**Confirmed fixture follow-up boundary:** The prior post-tail controlled
schema-2 capture was operationally `ready` with 295 samples, seven complete
ranges, and all three completeness flags true, but its sample shape lacked
X-only input and it had zero exact matrix classes. It remains historical
evidence only and is not relabelled as the six-reference Tamriel fixture;
native cell loading and bit-exact sin/cos behavior remain Inference pending a
later authorized capture.

## Consequences

The current normalized placement adapter remains diagnostic. REFR-to-NiAV/root,
world/CELL attachment, enable/parent behavior, body identity, and collision
transform composition need later independent fixtures and cannot be inferred
from this probe.
