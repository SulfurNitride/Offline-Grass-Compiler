# ADR-0014: Preflight the complete run before CGID publication

- Status: Accepted
- Date: 2026-08-17

## Context

Per-file staging makes each CGID atomic, but it does not by itself prevent a
known bad cell, colliding worldspace filename, missing model, or existing output
from being discovered after earlier cells have already been published. Retaining
every assembled file until the whole run is validated would add roughly the
entire cache payload to peak memory.

## Decision

Generation uses bounded repeated computation instead of retaining the output
corpus. Initial logical placement discovers the exact encountered GRAS set.
After model resolution, a second pass assembles every cell, validates filenames
and collisions, and sums exact `MeasureCgid` byte counts without publishing.
Only a completely ready preflight prepares the explicit output `Grass`
directory. A final pass recomputes each cell, checks the SHA-256 of the complete
canonical encoding plus its type/duplicate/patch/instance/byte totals against
preflight, then delegates one file to the validated atomic publisher.

Both create-new and replacement inventory the complete existing `.cgid`
namespace before the first write. Both reject unsafe leaves, duplicate or
mismatched case-folded names, and stale unplanned CGIDs. Create-new additionally
rejects an exact planned leaf, while replacement permits that exact spelling.
Resume-identical also inventories the complete namespace and permits an exact
planned leaf only after bounded byte-for-byte comparison with its canonical
encoding; missing planned leaves use create-new publication and every reused
leaf is revalidated after the final repeated assembly. Asset priority, output
replacement, and an explicit opt-in to the unverified four-byte empty-CGID
policy are reported inputs; none are inferred from an installed game or
profile.

## Consequences

The normal generator performs placement more than once, trading CPU time for a
low bounded memory increase and a no-write guarantee for every semantic or
known destination failure. On the controlled stock two-master run this still
finishes in under 20 seconds. Unexpected I/O failure can leave earlier complete
files published—or a hybrid old/new corpus during replacement—but never a
partial individual file; progress and cell results make that interrupted state
explicit. A future resumable directory transaction may remove the repeated
work and replacement-mode hybrid risk without weakening validation.
