# ADR-0101: Bound v7 LAND content provenance to synthetic TX00 paths

Date: 2026-08-31  
Status: Accepted for offline implementation; native run not authorized

## Decision

Implement v7 as a schema-7, version-isolated content-provenance diagnostic.
Derive the fixture from the frozen v5 bytes and permit only three `TX00`
insertions plus enclosing size effects. Generate three minimal project-owned
BC1/DXT1 assets deterministically and authenticate their bytes, paths, sizes,
and hashes at generation, staging, and every future launch-surface check.

The native gate first enforces the v6 anonymous zero-ID/no-source/pointer-other
relation. Only then may a bounded TXST slot-0 view be classified by the shared
pure C++ helper. A match is labeled anonymous nested content, not direct form
identity and not an engine sampler result. Null, unterminated, oversized,
embedded-NUL, prefix, suffix, case, same-length mismatch, or nonunique values
fail closed.

## Evidence

The field/schema decision is pinned to xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`
(`Core/wbDefinitionsTES5.pas:5258-5277`), Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8`
(`TextureSet.xml:3-16`), and CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a`
(`include/RE/T/TESTexture.h:9-29`, `include/RE/B/BSFixedString.h:107-152`).
The fixture differential and DDS parser are reproducible offline tests.

## Consequences and limits

This does not claim that Skyrim preserves a missing-path synthetic TXST, nor
that a generated DDS is accepted by the game runtime. It provides a bounded
provenance question for one future reviewed run. The standalone compiler and
production sampler do not consume v7 labels. The v7 runner uses the global
`.land-v2-native.lock`, creates fresh private `land-v7-*` roots with exclusive
owner-only directory identity checks, and revalidates the staged surface at
each lifecycle checkpoint. Its terminal-first finalizer publishes only
normalized complete/refused evidence, while a strict privacy-bounded
lifecycle record captures observed cleanup/retention and survivor status. The
normalizer's pathname-only publication is disabled unless explicitly selected
with `--path-only-test` for an offline unit test; real finalization is
descriptor-bound. The
real branch reuses the v6 private overlay, dedicated prefix activation,
authenticated private-prefix registry add/readback, Gamescope/headless launch,
bounded wait, and exact-prefix cleanup boundary; fake children are the only
process-free execution used here. Registry setup is explicitly setup-only, so
the v7 runner does not reuse v6's shared overlay rewrite. The real child
remains behind `--review-approved`, and no runtime is launched by this
decision. This narrow version-specific boundary leaves v2-v6 lifecycles
unchanged.

## F-276 review repair

**Confirmed (process-free):** v7 adopts the exact frozen v2/v6
`runtime/private/.land-v2-native.lock` identity/flock boundary, rather than a
project-root alternate lock. It also sources the shared collision-runner
lifecycle before setup-only registry telemetry and supplies the held capture
descriptor plus device/inode facts required by its authenticated writer.
These changes are lifecycle wiring only; no native artifact rebuild was
required. A focused test proves bidirectional contention and descriptor
publication/refusal cases. Runtime behavior and registry acceptance remain
Unknown, and the independent-review launch gate remains in force.

## F-277 aftermath and failure-publication repair

**Confirmed (retained private evidence):** one authorized v7 run exited `1`
after `8.87` seconds with no retry. Setup telemetry and bounded Proton/
Gamescope files were retained, but no native raw log, terminal, lifecycle, or
game/loader command was captured. Runtime TX00/DDS behavior is therefore
Unknown.

**Decision:** retain the v2-v6 XDG boundary exactly in v7 and add a narrow
version-specific runner outcome for early failures. The shell admits a
canonical owner-only `XDG_RUNTIME_DIR` and projects it into both authenticated
env arrays. After cleanup, missing or invalid native output writes a strict
schema-7 runner terminal first, then a privacy-bounded lifecycle record. The
record carries only allowlisted child/stage/cleanup/retention/survivor facts,
exit status, and explicit no-retry; it never fabricates a plugin terminal or
K observation. v2-v6 behavior remains unchanged.

**Inference/Unknown:** the static XDG omission may have contributed to the
retained early exit, but causality is not proven. A new independent review is
required before exactly one future controlled run; this ADR does not grant
launch authorization.

## F-277 real-child status follow-up

**Decision:** before a future real child is started, clear inherited wait
status. When polling observes the authenticated launcher exit, call the
reviewed `observer_reap_child_if_safe` helper with the captured starttime and
populate the child status only from its successful direct-child wait. Clear the
launcher PID/starttime only after that reap; leave descendants to the shared
prefix cleanup. If identity/reap cannot be proven, publish `null` rather than
reuse setup-helper status.

**Confirmed (process-free):** the equivalent harness pre-seeded
`OBSERVER_WAIT_STATUS=0`, observed a direct child exit `42`, and produced typed
`42`; an unavailable identity produced typed `null`. This repairs attribution
only and does not constitute runtime evidence or launch approval.

## F-278 role-bound roots and descriptor-relative publication

**Decision:** retain the existing v2-v6 lifecycle boundary but make v7's
version-specific fresh roots role-bound and descriptor-authenticated. The
selected role must appear in both root leaves, capture/runtime must use one
identical basename, and pair validation occurs before either root is created.
`mkdir` is directed through an authenticated private-parent descriptor. The
child's immediate device/inode/uid/mode identity is retained; a later hold is
accepted only when both the parent-relative leaf and path are still that
identity and non-symlink. A deterministic test hook exercises replacement
between creation and hold. This is a bounded detect-and-refuse protocol, not
an atomicity claim: the Bash process cannot transfer a directory FD from a
short-lived helper, and the remaining same-UID scheduler window is documented.

**Decision:** all real v7 runner outcome/lifecycle/finalizer publication must
receive the held capture directory FD plus expected device/inode. The shell
checks path/FD identity before and after each publication. The Python writers
use descriptor-relative owner-only `O_NOFOLLOW|O_EXCL` output creation and
post-write checks. Pathname-only operation is explicit test-only API. Outcome
publication is mandatory and terminal-first; any writer, collision, malformed
payload, identity, or post-write path failure prevents lifecycle publication.

**Confirmed (process-free):** role/refusal, replacement-window, descriptor
mismatch, leaf-swap, terminal-collision, outcome-failure, lifecycle-failure,
and ordering regressions pass. v2-v6 scripts remain unchanged. No runtime
launch or retained-root mutation occurred; all Proton/Skyrim/TX00/DDS and
sampler behavior remains Unknown and independent review is still required.

## F-279 descriptor-rooted child boundary and finalizer status repair

**Decision:** once v7 has held its fresh runtime and capture descriptors, all
critical child-facing operations must use bounded `/proc/<supervisor>/fd/<fd>`
descendants. The public leaves remain mandatory identity checkpoints, but are
not used for overlay/prefix staging, activation, HOME/WINEPREFIX/CompatData,
logs, child working directory/loader, cleanup scope, or publication. The
descriptor mapping is authenticated by supervisor PID, FD, device, inode,
owner, mode, and canonical non-symlink public identity; its lifetime ends with
the supervisor. This is process-free evidence of path binding, not runtime
compatibility evidence and not a kernel-level claim beyond the retained FD.

**Decision:** reserve finalizer rc `0` for a validated complete pair and rc `1`
for a validated native refusal pair. Use rc `2` for terminal validation or
publication failure, rc `3` for envelope failure, and rc `4` for fallback
runner-outcome publication failure. Terminal and envelope publication each
revalidate the capture descriptor; no lifecycle may be published for any
integrity error. A terminal left by an envelope failure is retained as
incomplete diagnostic evidence, never treated as refusal success.

**Confirmed (process-free):** focused v7 tests pass `23/23`, covering
descriptor-root swaps, exact descriptor-root activation containment, writer
collisions/failures, finalizer malformed and collision outcomes, fallback rc
`4`, and terminal-first ordering. No runtime or retained private root was
touched. Proton/Skyrim path compatibility, TX00/DDS loading, native output,
and sampler behavior remain Unknown; this ADR does not grant launch
authorization.

The activation validator's descriptor branch intentionally uses strict
lexical containment: both arguments must carry the same exact supervisor
descriptor anchor, contain no traversal/NUL, and end at the closed Plugins.txt
relative suffix. Ordinary public test paths retain resolved containment. This
avoids resolving a descriptor path back through a mutable public leaf while
not claiming that the validator alone authenticates a descriptor that its
caller did not already hold.

## F-280 run-02 refusal and production framing

**Decision:** treat the reviewed run-02 native log as a bounded schema-7
refusal only. The normalizer accepts the exact spdlog startup, active-contract,
and admitted-gate lines, checks their bounded timestamp/level prefix, exact
runtime/contract/artifact/size fields, role, uniqueness, and order before the
JSON terminal, and discards only unrelated non-namespace logger text. A
JSON-only stream is accepted only by an explicit terminal/validate-only
`--json-only-test` parser check; ordinary `--finalize` never enables it and
cannot publish native evidence from synthetic JSON. Production framing
requires a final LF (with complete LF/CRLF records); truncation and lone-CR
forms refuse.

**Confirmed (retained/private and offline):** one run-02 command reached the
active/admitted gate and emitted `other-content` refusal at case 2/point 2
with zero observations. The retained raw validates read-only and normalizes
to the same refusal. No run-03 repetition is recommended absent a new
hypothesis.

**Conclusion/Unknown:** the bounded classifier rejects the final inexpensive
TX00 identity/content provenance route for this fixture. This does not decide
DDS loading, anonymous content bytes/source, `GetLandTexture` weighting,
interpolation, ties, or general modlist behavior. The next milestone is
function-level reconstruction with newly reviewed static/controlled evidence;
this ADR does not authorize a runtime.

**Confirmed (validation):** focused v7 tests pass `24/24`; the combined v6/v7
parser regression passes `35/35`; native offline CTest remains `48/48`. The
safe Python suite passed `771/771` with seven skips; only the prohibited
user-systemd harness tests were excluded. No native inputs changed and no
runtime was launched or retried.
