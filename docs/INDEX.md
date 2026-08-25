# Documentation index

The current bounded live checkpoint is [F-178](FINDINGS.md#f-178---confirmed-current-schema-fixture-a-fail-closed-checkpoint),
which follows the schema-3 selected-Proton mapped-image contract in
[F-175](FINDINGS.md#f-175---confirmed-static-selected-proton-schema-3-mapped-image-contract),
[the experiment](experiments/large-reference-selected-proton-mapped-image-schema3.md),
and [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).
The exact bounded sequence was two actual launches and two prelaunch failures:
`live01` was an actual stale-schema launch rejected by current validation;
`live02` and `live03` failed before live runtime evidence with causes not
retained in durable artifacts; `live04` reached validator-accepted mapped-image
admission and root rendezvous, then the bounded census refused
`refused-empty-argument` / `suffix-empty`. No release ACK, graph/process-memory
access, or Fixture B run followed; WRLD/RNAM merge behavior remains
**Unknown**. The older synthetic artifact predates hardening and remains
bounded evidence only.

The current offline collision checkpoint is the production
`--collision-scene-preflight` bridge in [F-177](FINDINGS.md#f-177---confirmed-collision-preflight-snapshot-and-outcome-binding),
[the experiment](experiments/compile-plan-collision-scene-preflight.md), and
[ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md). It binds
opaque scanner-owned plugin snapshots, emits ordered asset provenance,
distinguishes semantic non-readiness from operational failure, and never
publishes collision-modified CGIDs. Ready slices remain
`project-normalized-direct-slice-provider` with `native_scene_complete=false`.

The current in-memory logical-CGID extension is recorded in
[F-181](FINDINGS.md#f-181---confirmed-in-memory-collision-logical-cgid-assembly-preflight)
and the compile-plan collision-scene experiment. Its explicit assembly mode
reuses the production logical assembler and strict codec validation for one
collision-aware cell at a time, reports deterministic project-only
bytes/digests, and creates no output. It remains
project-normalized-collision-logical-cgid diagnostic evidence with
publication_authorized=false; native cache compatibility and collision
equivalence remain **Unknown**.
Assembly geometry is requested only for collision-ray-ready cells, so semantic
blocked/not-run cells cannot be converted into geometry failures.

The opt-in placement extension is recorded in
[F-180](FINDINGS.md#f-180---confirmed-project-normalized-legacy-ray-placement-preflight),
the [compile-plan experiment](experiments/compile-plan-collision-scene-preflight.md),
and [ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md). It
requires explicit normalized ray inputs and routes ready cells through the
real base-LAND candidate compiler. Results are labeled only
`project-normalized-legacy-ray-placement`; native/equivalence claims remain
false and collision-modified CGID publication remains prohibited.

**Historical/superseded schema-2 record:** the 2026-08-24 native
reported-path/current-file attestation prerequisite is
recorded in [F-173](FINDINGS.md#f-173---confirmed-historical-schema-2-native-main-module-path-attestation),
[its research log](RESEARCH_LOG.md#2026-08-24---static-native-main-module-attestation-prerequisite),
[the attestation experiment](experiments/large-reference-native-module-attestation.md),
and [ADR-0063](decisions/0063-native-module-attestation-contract.md). It
attests only the current file at the reported Windows main-module path against
runner-derived path/size/hash expectations; loaded-image backing identity,
Linux image provenance, and Windows/Linux PID equivalence remain **Unknown**.
Static evidence authorizes no live A/B, release, ACK, graph read, or memory
inspection.

The selected-Proton mapped-image diagnostic and its post-run static hardening
are recorded in [F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic),
[the experiment](experiments/mapped-image-identity-selected-proton.md), and
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md). Its
synthetic artifact predates hardening; exact mapping observations and hashes
remain bounded evidence without a retroactive final-run containment claim.
The current live result and its precise pre-ACK blocker are recorded in F-178.

The initial SetRotation helper promotion audit is preserved as historical
[F-182](FINDINGS.md#f-182---confirmed-setrotation-helper-static-abi-audit-remains-blocked).
The corrected private-window audit is [F-183](FINDINGS.md#f-183---confirmed-private-setrotation-windows-still-do-not-close-static-promotion),
[the audit experiment](experiments/set-rotation-helper-static-abi-audit.md),
and [ADR-0048](decisions/0048-finite-set-rotation-discriminator-boundary.md).
It confirms complete bounded code-window identity, instruction coverage, and
path-local ownership, while the three external constants, MXCSR state, and
generalized ABI/domain remain **Unknown**; no arithmetic or production path is
promoted.

The 2026-08-24 synthetic root-trigger identity prerequisite is recorded in
[F-172](FINDINGS.md#f-172---confirmed-synthetic-root-trigger-identity-binding),
[the research log](RESEARCH_LOG.md#2026-08-24---synthetic-root-trigger-identity-binding),
[its experiment](experiments/large-reference-root-trigger-identity.md), and
[ADR-0062](decisions/0062-root-trigger-identity-diagnostic.md). It identifies
the exact stable root-mapping trigger member in a held synthetic cgroup while
keeping empty argv fields refused and Linux image/module provenance explicitly
bounded. The root-trigger validator independently holds and validates
both primary artifacts and both sidecars, cross-binds their canonical member
and cmdline fields, and final-rechecks their namespaces before the existing
status-3 refusal; no release/ACK or live A/B run is authorized.

The one authorized live Fixture A run for the cmdline-shape diagnostic is
recorded in [F-171](FINDINGS.md#f-171---confirmed-one-live-structural-fixture-a-refusal-artifact)
and [the research log](RESEARCH_LOG.md#2026-08-24---one-controlled-fixture-a-structural-refusal-artifact).
It produced a strictly validated private artifact, no release/ACK, and no
Fixture B run; native ownership and merge behavior remain **Unknown**.

The 2026-08-24 bounded cmdline-shape refusal diagnostic is recorded in
[F-170](FINDINGS.md#f-170---confirmed-diagnostic-only-cmdline-shape-refusal-boundary),
[the cmdline-shape experiment](experiments/large-reference-cmdline-shape-refusal.md),
and [ADR-0061](decisions/0061-cmdline-shape-refusal-diagnostic.md). It keeps
the existing empty-argument refusal, emits only bounded structural metadata in
a private ignored artifact, and never promotes root ownership or creates
release/ACK files. Incomplete failure residue is retained only as private,
validator-rejected diagnostics. The one direct-child Fixture A diagnostic is
complete and recorded above; no further blind live retry or Fixture B run is
authorized. The next safe prerequisite is a static trusted structural
launch-identity/provenance design.

The 2026-08-24 bounded prefix-bootstrap diagnostic is recorded in
[F-169](FINDINGS.md#f-169---confirmed-bounded-dedicated-prefix-bootstrap-fixture-a-remains-gated),
[the prefix-initialization experiment](experiments/prefix-initialization-diagnostic.md),
and [ADR-0060](decisions/0060-bounded-prefix-initialization-diagnostic.md).
It is developer-only infrastructure; one harmless final-repair bootstrap is
**Confirmed**, while Fixture A root ownership remains **Unknown**; the offline
compiler has no Wine/Proton/Skyrim dependency. “No registry
setup” means no runner-installed Skyrim installed-path / `reg.exe` stage;
Proton prefix initialization itself creates normal Wine registry hives.

Current development checkpoint: 0.3.67/schema 20. The bounded WRLD RNAM
runtime-map capture mode is synthetic/build-proven and remains separate from
offline collision generation. The fixture-first
owner-thread observer is build-proven with a documented normal-Proton
debug-register compatibility boundary; native/general execution and
CollisionProbe integration remain unproven. Runtime ABI capture and
exact-three promotion remain prohibited. The prior controlled 0.3.66 stock
run confirmed the structured plugin-count refusal path; the 0.3.67 contract
now has a controlled admission confirming the canonical five-master order and
one later stock run that exited 0 after exact cleanup/retention finalization.
The blocked admission does not establish map stability or merge behavior. Its
runtime root remains intentionally retained under the non-destructive
finalization boundary; no runtime root is deleted until a parent-owned GC
primitive is separately designed and proven. The first Fixture A attempt then
failed closed on a five-versus-eight full-plugin load-order refusal. The later
approved base-master-aware Fixture A and B admissions each confirmed the
eight-full/zero-light contract, WRLD `05000800`, and order-specific CELL IDs.
The blocked admissions remain separate from synchronized RNAM/map traversal;
no grass generation or downstream accuracy claim follows.

The next identity-only boundary is recorded in [F-168](FINDINGS.md#f-168---confirmed-bounded-large-reference-root-identity-boundary),
[the root-rendezvous experiment](experiments/large-reference-root-rendezvous.md),
and [ADR-0059](decisions/0059-large-reference-root-rendezvous.md). It adds a
nonce-bound root event and private held-cgroup census for Fixture A/B only;
acceptance requires a unique readable root owner plus nonce-correlated
self-reported launch metadata under the trusted cgroup. It labels
`staged_image_mapping=not-observed` and `executable_provenance=not-established`
when Wine maps do not expose the file. A native nonce/root/case/hash-bound
release acknowledgement is required before success. Address-to-process
ownership remains unproven: the earlier one-shot root-rendezvous Fixture A
reached the held event but census refused on an empty `cmdline` argument, so no
root/ACK was accepted, and the later cmdline-shape diagnostic did not promote
ownership. No full identity A/B run is authorized. No live graph read, map traversal, freeze, or
`process_vm_readv` is authorized, and offline core/CLI paths remain
independent of Wine/Proton/Skyrim.

The historical/superseded schema-2 path-only prerequisite is recorded in
[F-173](FINDINGS.md#f-173---confirmed-historical-schema-2-native-main-module-path-attestation),
[the native-module attestation experiment](experiments/large-reference-native-module-attestation.md),
and [ADR-0063](decisions/0063-native-module-attestation-contract.md). It
attested only the current file at the reported Windows main-module path by
bounded size and CNG SHA-256 content. Current schema-3 records use the
separate selected-Proton mapped-image relation at the top of this index;
Linux image provenance and Windows/Linux PID equivalence remain explicitly
unestablished. Historical schema-1/2 private records are rejected by current
validators.

The 2026-08-24 harmless cgroup-freeze/process_vm_readv transport milestone is
recorded in [F-165](FINDINGS.md#f-165---confirmed-kernel-freeze-immutable-snapshot-transport-fixture)
and [its experiment](experiments/rnam-freeze-snapshot-transport.md), with the
architecture in [ADR-0057](decisions/0057-kernel-freeze-immutable-snapshot-transport.md)
and immutable primary source pins in [Sources](SOURCES.md). The repaired
descriptor-relative lease/recovery transport is confirmed only for the four
fresh `final4-*` fixture roots listed in the research log; all `final3-*`,
`final2-*`, `final-*`, and `rnam-freeze-repaired-*` roots are superseded
historical/debug evidence. It is a project-owned
fixture-only synchronization prerequisite. No Skyrim/Wine memory,
`BGSLargeRefData`, or `BSTHashMap` traversal was performed.

The follow-on synthetic multi-range graph snapshot is recorded in
[F-166](FINDINGS.md#f-166---confirmed-synthetic-bgslargerefdata-multi-range-graph-snapshot),
[its experiment](experiments/rnam-graph-snapshot.md), and
[ADR-0058](decisions/0058-synthetic-rnam-graph-snapshot.md). It proves only
the dynamic/raw-replay update in [F-167](FINDINGS.md#f-167---confirmed-dynamic-graph-discovery-and-raw-replay-boundary),
and [ADR-0058](decisions/0058-synthetic-rnam-graph-snapshot.md). It proves
only the pinned CommonLib shape, root-first pointer chasing, raw replay, and
bounded same-UID fixture decoder; it does not clear the live
`map-stability-unproven` gate. The current final17 roots in the research log
also prove mandatory graph-harness publication/attestation and direct
graph-recovery entry-point coverage; final12/final13/final14/final15/final16 roots are superseded.

## Living documents

- [Findings](FINDINGS.md): current evidence-backed conclusions.
- [Unknowns](UNKNOWNS.md): prioritized research questions.
- [Research log](RESEARCH_LOG.md): chronological investigation record.
- [Change log](CHANGELOG.md): every material documentation or code change.
- [Sources](SOURCES.md): pinned upstream and external references.

## Focused research

- [NGIO-to-Skyrim grass call path](research/ngio-call-path.md)
- [NGIO collision and cliff-relocation boundary](research/ngio-collision-cliff-boundary.md)
- [Offline normalized collision geometry and BVH](research/offline-collision-bvh.md)
- [NGIO offline scene-query adapter](research/ngio-offline-scene-query.md)
- [Normalized collision scene provider](research/normalized-collision-scene-provider.md)
- [Winning placed-reference inventory](research/placed-reference-inventory.md)
- [Winning base-object definition inventory](research/base-object-definition-inventory.md)
- [Compact winning-record index](research/winning-record-index.md)
- [Immutable physical-reference authoring index](research/physical-reference-index.md)
- [Stock persistent/ordinary exterior CELL pairs](research/ambiguous-exterior-cell-pairs.md)
- [Stock generic-base collision NIF inventory](research/stock-collision-nif-inventory.md)
- [Canonical SSE NIF block directory](research/sse-nif-block-directory.md)
- [Bounded SSE NIF scene-graph metadata](research/sse-nif-scene-graph.md)
- [Canonical SSE stock-reached node suffixes](research/sse-nif-node-suffixes.md)
- [Canonical SSE compressed-MOPP collision chain](research/sse-nif-compressed-mopp-collision.md)
- [CMSD-local compressed-mesh geometry](research/nif-compressed-mesh-local-geometry.md)
- [Serialized SSE compressed-MOPP chain core](research/sse-nif-collision-chain-core.md)
- [Bounded SSE NIF collision-asset catalog](research/sse-nif-collision-asset-catalog.md)
- [Exact SSE direct primitive collision-shape catalog](research/sse-nif-primitive-shape-catalog.md)
- [Collision authoring/local-geometry inventory](research/collision-authoring-inventory.md)
- [Large-reference authoring audit](research/large-reference-audit.md)
- [Normalized NIF owner-space attachment diagnostic](research/nif-collision-owner-space-attachment.md)
- [Normalized REFR collision placement diagnostic](research/nif-collision-reference-placement.md)
- [Normalized direct-CELL collision slices](research/nif-collision-direct-cell-scene.md)
- [Compile-plan collision-scene preflight](experiments/compile-plan-collision-scene-preflight.md)
- [Native REFR transform capture boundary](research/refr-transform-native.md)
- [Enable-parent scene boundary](research/enable-parent-scene-boundary.md)
- [WRLD RNAM large-reference definitions](research/wrld-rnam-large-references.md)
- [Bounded large-reference root rendezvous](experiments/large-reference-root-rendezvous.md)
- [Bounded Proton-prefix initialization diagnostic](experiments/prefix-initialization-diagnostic.md)
- [Skyrim 1.6.1170 runtime targets](research/runtime-1.6.1170-targets.md)
- [Local stock-content test installation](research/test-installation.md)
- [GrassOracle implementation](research/grass-oracle-implementation.md)
- [Skyrim 1.6.1170 grass candidate function](research/grass-function-1.6.1170.md)
- [Skyrim 1.6.1170 grass RNG](research/grass-rng-1.6.1170.md)
- [Skyrim 1.6.1170 grass candidate grid](research/grass-grid-layout-1.6.1170.md)
- [Explicit grass-settings input](research/grass-settings-input.md)
- [Standalone offline core](research/offline-core.md)
- [Primary-LAND generator CLI](research/generator-cli.md)
- [Skyrim SE v105 BSA asset provider](research/sse-bsa-provider.md)
- [Explicit ordered asset-source input](research/explicit-asset-sources.md)
- [Skyrim SE grass NIF geometry metadata](research/sse-nif-geometry.md)
- [Compile-plan NDJSON schema 1](research/cli-event-schema.md)
- [Skyrim SE CGID format](research/cgid-format.md)
- [Future LOD platform feasibility](research/future-lod-platform.md)
- [Reproducible build report](build-report.md)

## Experiments

- [Synthetic mapped-image identity under selected Proton](experiments/mapped-image-identity-selected-proton.md)

- [Grass placement oracle plan](experiments/grass-placement-oracle.md)
- [Payload FormID resolution](experiments/payload-formid-resolution.md)
- [CGID framing and round trip](experiments/cgid-framing.md)
- [CGID triangle-total writer policy](experiments/cgid-triangle-total-policy.md)
- [Grass texture-threshold INI precedence](experiments/grass-texture-threshold-ini-precedence.md)
- [Soul Cairn missing-VHGT initialization](experiments/soul-cairn-missing-vhgt-initialization.md)
- [NGIO collision and cliff oracle](experiments/ngio-collision-cliff-oracle.md)
- [WRLD RNAM runtime merge](experiments/wrld-rnam-runtime-merge.md)
- [WRLD RNAM runtime-map capture](experiments/wrld-rnam-runtime-map-capture.md)
- [WRLD RNAM runtime admission](experiments/wrld-rnam-runtime-admission.md)
- [Structured WRLD RNAM refusal diagnostic](experiments/wrld-rnam-runtime-admission.md#0366-refusal-fast-fail-procedure)
- [Enable-parent collision state](experiments/enable-parent-collision-state.md)
- [Persistent/ordinary CELL runtime selection](experiments/exterior-cell-role-lookup.md)
- [SSE NIF collision loader conversion](experiments/sse-nif-collision-loader-conversion.md)
- [SSE NIF node runtime semantics](experiments/sse-nif-node-runtime-semantics.md)
- [Native existing-CGID resume behavior](experiments/offline-resume-native-behavior.md)
- [Collision authoring/local boundary](experiments/collision-authoring-local-boundary.md)
- [Large-reference authoring comparison](experiments/large-reference-audit-authoring-comparison.md)
- [Normalized NIF owner-space convention](experiments/nif-collision-owner-space-normalization.md)
- [Native REFR transform](experiments/refr-transform-native.md)
- [SSE direct primitive leaf framing](experiments/sse-nif-primitive-shape-catalog.md)
- [Normalized direct-CELL collision slice](experiments/nif-collision-direct-cell-scene.md)
- [Schema-19 SetRotation finite discriminator experiment](experiments/native-set-rotation-helper-abi-probe.md)
- [Schema-20 helper entry/exit observer](experiments/set-rotation-helper-abi-observer.md)
- [Exact-prefix observer process cleanup](experiments/observer-process-cleanup.md)
- [Replacement owner-thread hardware-breakpoint/VEH observer](experiments/replacement-hardware-breakpoint-veh-observer.md)
- [Exact-prefix cleanup/runtime-retain proof](experiments/observer-cleanup-root-removal.md)
- [Harmless cgroup-freeze RNAM snapshot transport](experiments/rnam-freeze-snapshot-transport.md)
- [Synthetic RNAM graph snapshot](experiments/rnam-graph-snapshot.md)
- [Static native main-module attestation](experiments/large-reference-native-module-attestation.md)

## Decisions

- [ADR-0064: Selected-Proton synthetic mapped-image identity diagnostic](decisions/0064-selected-proton-mapped-image-identity.md)

- [ADR-0001: Oracle-first reverse engineering](decisions/0001-oracle-first-research.md)
- [ADR-0002: Read-only, exact-runtime first probe](decisions/0002-read-only-exact-runtime-probe.md)
- [ADR-0003: Direct engine oracle, offline product](decisions/0003-direct-engine-oracle.md)
- [ADR-0004: Small standalone C++ core](decisions/0004-standalone-core.md)
- [ADR-0005: Origin FormKeys for record identity](decisions/0005-origin-formkeys.md)
- [ADR-0006: CLI-first product boundary](decisions/0006-cli-first-product.md)
- [ADR-0007: Strict, lossless CGID codec](decisions/0007-strict-lossless-cgid-codec.md)
- [ADR-0008: Validated atomic CGID delivery](decisions/0008-validated-atomic-cgid-delivery.md)
- [ADR-0009: Primary LAND surface boundary](decisions/0009-primary-land-surface-boundary.md)
- [ADR-0010: Canonical virtual paths and ordered asset providers](decisions/0010-ordered-asset-provider-boundary.md)
- [ADR-0011: Lossless logical placement before shape assembly](decisions/0011-lossless-logical-placement-boundary.md)
- [ADR-0012: Minimal SSE grass NIF geometry parser](decisions/0012-minimal-sse-nif-geometry.md)
- [ADR-0013: Safe CGID output run](decisions/0013-safe-output-run.md)
- [ADR-0014: Preflight before CGID publication](decisions/0014-preflight-before-cgid-publication.md)
- [ADR-0015: Fail-closed post-slope collision scene query](decisions/0015-fail-closed-collision-scene-query.md)
- [ADR-0016: Exact resume policy](decisions/0016-exact-resume-policy.md)
- [ADR-0017: Opt-in direct `BSModelDB::Demand` collision probe](decisions/0017-direct-demand-collision-probe-boundary.md)
- [ADR-0018: Normalized NGIO scene-provider state machine](decisions/0018-normalized-ngio-scene-provider.md)
- [ADR-0019: CMSD-local geometry/native collision boundary](decisions/0019-cmsd-local-geometry-native-boundary.md)
- [ADR-0020: Normalized collision scene-provider lifetime and ray policy](decisions/0020-normalized-collision-scene-provider.md)
- [ADR-0021: Conservative collision authoring inventory boundary](decisions/0021-collision-authoring-inventory-boundary.md)
- [ADR-0022: Large-reference authoring audit without native merge selection](decisions/0022-large-reference-audit-no-merge.md)
- [ADR-0054: Admission-only WRLD runtime proof](decisions/0054-large-reference-admission-only-runtime-proof.md)
- [ADR-0055: Structured large-reference validation refusal](decisions/0055-large-reference-refusal-diagnostic.md)
- [ADR-0056: Closed cleanup failure stages and evidence](decisions/0056-cleanup-failure-stage-evidence.md)
- [ADR-0023: Project-normalized NIF owner-space diagnostic](decisions/0023-normalized-nif-owner-space-diagnostic.md)
- [ADR-0024: Project-normalized REFR collision placement diagnostic](decisions/0024-normalized-reference-placement-diagnostic.md)
- [ADR-0025: Bounded native REFR transform probe](decisions/0025-native-refr-transform-probe.md)
- [ADR-0026: Exact direct primitive collision catalog boundary](decisions/0026-exact-direct-primitive-catalog-boundary.md)
- [ADR-0027: Bounded native REFR rotation convention](decisions/0027-bounded-native-refr-rotation.md)
- [ADR-0028: Project-normalized CMSD chunk transforms](decisions/0028-normalized-cmsd-chunk-transform.md)
- [ADR-0029: Compact reference-placement summaries](decisions/0029-compact-reference-placement-summary.md)
- [ADR-0030: Bounded normalized direct-CELL collision slices](decisions/0030-bounded-direct-cell-collision-slices.md)
- [ADR-0066: Compile-plan collision-scene preflight](decisions/0066-compile-plan-collision-scene-preflight.md)
- [ADR-0031: Exact direct-capsule capture boundary](decisions/0031-exact-direct-capsule-capture.md)
- [ADR-0032: Exact capsule transform-capture boundary](decisions/0032-exact-capsule-transform-capture.md)
- [ADR-0033: Exact native capsule-AABB capture boundary](decisions/0033-exact-native-capsule-aabb.md)
- [ADR-0034: Distinguishing capsule-transform arithmetic boundary](decisions/0034-distinguishing-capsule-transform-arithmetic.md)
- [ADR-0035: Exact local capsule-ray capture boundary](decisions/0035-exact-local-capsule-ray-capture.md)
- [ADR-0036: Isolated native capsule-ray arithmetic candidate](decisions/0036-native-capsule-ray-candidate.md)
- [ADR-0037: Distinguishing local capsule-ray corpus](decisions/0037-distinguishing-local-capsule-ray-corpus.md)
- [ADR-0038: Bounded translated-capsule placement candidate](decisions/0038-translated-capsule-placement-candidate.md)
- [ADR-0039: Serialized rigid capsule placement source](decisions/0039-serialized-rigid-capsule-placement.md)
- [ADR-0040: Preserve rigid/owner transform equivalence as unresolved](decisions/0040-preserve-rigid-owner-transform-equivalence.md)
- [ADR-0041: Bounded serialized rigid translation source](decisions/0041-bounded-serialized-rigid-translation.md)
- [ADR-0042: Bounded mixed capsule transform sources](decisions/0042-bounded-mixed-capsule-transform-sources.md)
- [ADR-0043: Exact positive-Z quarter-turn capsule placement](decisions/0043-exact-positive-z-quarter-turn-placement.md)
- [ADR-0044: Bounded native motion-rotation reset](decisions/0044-bounded-native-motion-rotation-reset.md)
- [ADR-0045: Bounded native motion SetRotation target](decisions/0045-bounded-motion-set-rotation-target.md)
- [ADR-0046: Bounded native SetRotation quaternion-helper identity](decisions/0046-bounded-motion-set-rotation-quaternion-helper.md)
- [ADR-0047: Observe the quaternion helper through the verified SetRotation path](decisions/0047-set-rotation-through-path-observation.md)
- [ADR-0048: Keep finite SetRotation discrimination aggregate and fail-closed](decisions/0048-finite-set-rotation-discriminator-boundary.md)
- [ADR-0049: Keep the helper observer isolated until transactional proof](decisions/0049-restorable-helper-observer-boundary.md)
- [ADR-0050: Bound RIP-relative helper-entry relocation](decisions/0050-bounded-rip-relative-helper-entry-relocation.md)
- [ADR-0051: Exact-prefix bounded observer process cleanup](decisions/0051-exact-prefix-observer-process-cleanup.md)
- [ADR-0052: Replacement owner-thread hardware-breakpoint observer](decisions/0052-replacement-hardware-breakpoint-veh-observer.md)
- [ADR-0053: Bounded WRLD RNAM runtime-map capture](decisions/0053-bounded-wrld-rnam-runtime-map-capture.md)
- [ADR-0057: Kernel-freeze immutable snapshot transport](decisions/0057-kernel-freeze-immutable-snapshot-transport.md)
- [ADR-0058: Synthetic RNAM graph snapshot](decisions/0058-synthetic-rnam-graph-snapshot.md)
- [ADR-0063: Versioned native main-module attestation contract](decisions/0063-native-module-attestation-contract.md)
- [ADR-0065: Selected-Proton schema-3 mapped-image contract](decisions/0065-selected-proton-mapped-image-schema3-contract.md)

## Evidence policy

Every technical conclusion should be labeled Confirmed, Inference, Hypothesis,
or Unknown as defined in the repository `AGENTS.md`. A finding is promoted only
when its supporting evidence is cited and reproducible.
