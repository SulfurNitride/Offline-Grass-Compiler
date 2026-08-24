# Bounded large-reference root rendezvous

Date: 2026-08-24

## Question

Can the already-admitted Fixture A/B diagnostic publish the exact
`&worldspace->largeRefData` address and let a Linux runner identify exactly one
member of the held Wine cgroup whose readable mapping contains that address,
without reading process memory or traversing a live map?

## Design

The native plugin emits `large-ref-root-rendezvous` only after the unchanged
schema-1 admission checks and complete `0x90` readability check. A runner nonce
and nonce-bound release file bound the event lifetime. The Linux census reads
only a held cgroup descriptor and bounded no-follow proc files. It rechecks
membership, UID, PID starttime, and mappings and requires a unique readable
root mapping plus nonce-correlated launch metadata: staged path in documented
`argv[0]`, `SkyrimSE.exe` `comm`, overlay `cwd`, and nonce/mode/case/worldspace/
hash/release environment fields. These proc fields are self-reported
correlation under the trusted cgroup, not executable authentication. The
staged image is independently held, hashed, and device/inode-attested.

Synthetic fixtures cover unique acceptance, no target, duplicate target,
nonce/root/equivalence rejection, malformed maps/cgroup data, image identity,
exclusive release creation, and private permissions. The tool has no
`process_vm_readv`, freeze, map iteration, graph decode, grass, CGID, or
modlist path.

## Evidence status

**Confirmed:** synthetic tests pass and the existing admission/refusal suite
continues to pass. The result proves only address-to-Linux-process ownership
within a held cgroup. It does not prove map coherence, allocator lifetime,
Windows/Linux PID equivalence, or later freezer applicability.

**Confirmed:** controlled A diagnostics reached the held event but observed
Wine helper maps and no staged image mapping. The artifact contract therefore
says `staged_image_mapping=not-observed`,
`launch_correlation=nonce-bound-metadata`, and
`executable_provenance=not-established`; it never infers a file map from
self-reported launch metadata. The runner requires one strict native
`large-ref-root-release-ack` repeating nonce/root/case/hashes and the bounded
hold marker before success, under one monotonic deadline.

**Unknown:** live Fixture A/B rendezvous identity until a bounded run proves the
correlated launch metadata and unique root owner. Initial through final12 A
diagnostics, followed by `evidence-a-root-rendezvous-20260824` and the
lead-controlled `captures/private/evidence-a-root-rendezvous-20260824-lead1`,
are recorded in the research log. The lead1 run exited before registry/Skyrim/
capture artifacts; runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` required bounded
SIGABRT/SIGKILL collection of one `winedevice.exe`, then ended absent/empty
with no survivor. Together with final12 and the earlier post-repair A attempt,
this is the third consecutive post-repair setup/lifecycle failure. B was not
started; further retries are stopped. The smallest next experiment diagnoses
prefix initialization/cleanup, then runs one A. No proprietary capture or
live graph evidence is recorded by this experiment.
