# Compact winning-record index

- Status: immutable core index implemented and shared by diagnostic reference/
  base lookup; not wired into scene construction
- Version: `OfflineGrassCore 0.2.1`
- Runtime launch: none

## Purpose and boundary

`ResolveWinningRecords` intentionally returns self-contained `FormKey` values,
which makes a useful general-purpose snapshot but repeats one plugin-name string
for every winner. Physical scene construction will repeatedly ask whether a
resolved FormKey is missing, deleted, or live and whether its live record has an
expected type. It does not need to duplicate those strings in another index.

`WinningRecordIndex::Create` consumes the existing resolved-winner snapshot and
plugin indexes. It sorts by exact plugin name and local ID, interns every
distinct plugin name once, and stores each winner as five 32-bit words:

1. interned plugin-name index;
2. local FormID;
3. record type;
4. source plugin index with the deletion bit in its high bit; and
5. source record index.

The fixed row is exactly 20 bytes on every supported build, guarded by a compile-
time assertion. There is no plugin-name string or pointer in an entry. The
source-plugin index is limited to 31 bits and source record/plugin-name indices
to 32 bits; construction rejects an input that cannot be represented.

## Validation and lookup policy

Construction fails the whole index for an empty plugin key, an invalid source
plugin or record index, a duplicate FormKey, or disagreement between the
resolved winner's deletion state and its source record flags. No partial index
is returned.

The resolver-bound constructor additionally resolves every source record header
and requires its FormKey to equal the supplied winner. It retains the resolver's
exact length-framed normalized context descriptor. Shared placed-reference
lookup requires the resolver and compact index descriptors to match, so two
unrelated load orders with the same plugin count cannot be mixed silently.

After construction the class exposes no mutator. Binary-search lookup returns
one of `missing`, `live`, or `deleted`, with type and source provenance for both
live and deleted records. `IsLiveType` is the direct physical-scene predicate.
`EntryAt` supports deterministic plugin-name/local-ID ordered iteration. A
successful lookup also returns an opaque 32-bit `WinningRecordId` equal to its
canonical sorted row identity; construction rejects a winner count above that
range. `EntryAt(WinningRecordId)` resolves it without a plugin-string lookup,
while a missing lookup has no identity. Returned plugin names are non-owning
views into the index and are valid only while that index remains alive and
unmoved; the ID is likewise meaningful only with its owning snapshot.

Plugin-name comparison is deliberately exact and case-sensitive. The existing
FormID resolver supplies canonical lowercase plugin keys; silently normalizing
arbitrary caller input here would create a second identity policy.

## Evidence and validation

This is an internal data-structure result, **Confirmed** by project-authored
tests rather than an engine-semantics claim. The public API and compact layout
are in `offline/include/ogc/WinningRecordIndex.h:16-86`; construction and lookup
are in `offline/src/WinningRecordIndex.cpp:40-228`.

`offline/tests/WinningRecordIndexTests.cpp:46-164` covers live/deleted/missing
lookup, exact type checks, provenance, deterministic order, plugin interning,
duplicate keys, invalid indices, deletion disagreement, and empty input. Its
synthetic memory benchmark at lines 166-237 creates 100,000 winners across ten
plugins and performs 100,000 successful lookups.

On the documented Release build the benchmark reported:

- 20 bytes per fixed winner row;
- 2,000,672 estimated owned bytes total, including vector capacity and ten
  interned strings;
- 7 ms construction; and
- 3 ms for 100,000 lookups.

Timings are observations, not acceptance thresholds. The structural assertions
require the 20-byte row, exactly ten owned plugin names, complete lookup
coverage, and total owned storage below the in-memory size of 100,000
`ResolvedRecord` objects. The exact four-job build passed all eight CTest
targets. No plugin, game asset, profile, runtime capture, or Skyrim process was
used.

## Integration seam

The load-order diagnostic now constructs one index and shares it across
placed-reference and base-object validation. Those APIs also accept caller-
supplied immutable winner/resolver snapshots, and the diagnostic releases the
wide `ResolvedRecord` vector before materializing its 713,023-entry reference
view. Two-master status/base counts remain identical; peak RSS fell from the
earlier approximately 819 MiB to 725,080 KiB (0.93 seconds in the final run).

CompilePlan and physical scene construction remain unwired. Compact lookup
removes duplicate key ownership; it does not resolve large-reference merging,
enabled state, CELL attachment, model selection, collision bodies, or Havok hit
order.
