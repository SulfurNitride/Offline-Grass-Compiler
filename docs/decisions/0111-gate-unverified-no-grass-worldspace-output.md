# ADR-0111: Gate nonempty CGIDs in NoGrass worldspaces

- Status: Accepted pending native writer evidence
- Date: 2026-09-12

## Context

The five-master and two-master stock assemblies each contain eight nonempty
primary-LAND jobs in winning worldspaces whose serialized WRLD DATA carries
bit 7. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:124-134`, calls the bit `kNoGrass`;
Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:27-28`,
describes DATA as one byte. Neither establishes what engine ID `40744`
actually saves for those CELLs. The [bounded experiment](../experiments/cgid-no-grass-worldspace-publication.md)
pins the data and exact eight jobs.

## Decision

Decode and report the raw one-byte WRLD DATA flag for each LAND job. During
all-or-nothing generation preflight, refuse nonempty output when the winning
worldspace carries `NoGrass`, unless the caller explicitly supplies
`--allow-unverified-no-grass-worldspace`. The opt-in keeps the prior project
bytes available for controlled comparison and resume, but does not assert
native accuracy. Zero-type cells retain the separate unverified-empty-CGID
policy. A missing winning WRLD DATA field refuses publication regardless of
any policy opt-in, because its flag value is unknown. The decoder can still
report this diagnostic state. This gate is independent of the
duplicate-destination refusal.

## Consequences

Default generation of the two-master corpus now refuses eight jobs before
creating an output directory. Existing project files can be revalidated with
all three explicit policy opt-ins after
[ADR-0112](0112-gate-unresolved-land-texture-output.md). Five-master generation remains blocked by two
duplicate LAND destinations even with the new opt-in. A native per-target
writer observation, as required by
[ADR-0110](0110-ngio-grid-progress-is-not-per-cell-output-evidence.md),
is required before replacing the gate with a native policy.
