# Experiment: LAND source-file selection and actual data reads

Date: 2026-10-09. Status: static branch rules and offline provenance confirmed;
native discriminators designed, not executed.

The [new supplier probe v1](land-supplier-probe-v1.md) implements the bounded
first runtime discriminator for the two Tamriel conflicts. Its typed calls
and copied-byte/source-record validation do not replace the wider acceptance
controls below. Native outcomes are tracked in that experiment.

## Question and current evidence

Which serialized record supplies the terrain actually consumed by a loaded
CELL, after different-ID LAND records, repeat loads and parent-worldspace
policy have affected the attached LAND object?

**Confirmed (derived static):** the [REA report](../research/rea-land-source-selection.md)
binds the image, upstream source, code addresses and Evidence IDs. Ordinary
deferred loading searches one source file for the object's current FormID.
Inherited loading recurses through `UseLandData` parents, then searches the
terminal world's source list backward by CELL coordinates. Source insertion
deduplicates without moving an existing entry; incoming masters also filter
the old list to masters. Boolean success can occur without a terrain read.

**Confirmed (offline):** the new `land-supplier-conflict` event matches all
record metadata in an independent five-master raw scan. It describes current
FormKey winners and physical source order, not native dispatch or selection.
The existing publication refusal is unchanged.

The subsequent [admission/index report](../research/rea-record-admission-and-world-index.md)
confirms ordinary Ignored filtering, initialized header tags, ONAM ownership
admission, WRLD source association and master-file OFST indexing. Both later
DLCs have indexed misses at the two stock conflicts; Dawnguard owns its two
new IDs in ONAM and no stock file restricts the two original IDs. These are
serialized inputs to traced rules, not observed runtime maps or dispatches.

**Hypothesis:** admitted later different-ID LAND records update the attached
object so that a subsequent ordinary read uses the later ID/file. This requires
actual admission, object state and successful lookup; it cannot be inferred
from a CELL override followed by a LAND header in the input file alone.

**Hypothesis:** the stock RiftenWorld target reaches the inherited branch and
reads its same-coordinate Tamriel supplier, despite having authored child LAND.
The static parent branch supports this conditional prediction; the target's
actual path and grass/save results remain unobserved.

## Targets and controls

| Target | Discriminator |
| --- | --- |
| Tamriel CELL `skyrim.esm:0018DF`, `(-44,37)` | Different-ID suppliers `0028DF` / `222222`; project encodings differ (0 / 46 instances). |
| Tamriel CELL `skyrim.esm:0018FD`, `(-43,36)` | Different-ID suppliers `0028FD` / `0179DB`; both project encodings empty, so final bytes alone cannot identify the supplier. |
| RiftenWorld CELL `skyrim.esm:042244`, `(41,-24)` | Child LAND `05DB5B` has 5,934 project instances; parent Tamriel LAND `00CCD1` has zero. WRLD NoGrass is clear. |
| RiftenWorld CELL `skyrim.esm:042247`, `(42,-24)` | No authored child LAND; tests allocated LAND plus parent routing. |
| CWTestHold CELL `skyrim.esm:01B44B`, `(-8,0)` | Parentless no-LAND control; separate missing-LTEX behavior must be recorded. |
| Synthetic same-FormID override / distinct-ID pair | Separates normal override resolution from shared-CELL association. |
| Synthetic parent miss with authored child data | Tests absence of child fallback on the observed inherited recursion path. |
| Synthetic repeat-file and mixed master/nonmaster cases | Tests deduplication, master filtering and source-list order. |
| Synthetic indexed zero versus absent OFST array | Separates an immediate indexed miss from the serialized fallback route. |
| Synthetic competing ONAM owners for one translated ID | Tests ownership replacement and normalized reader-file admission. |

Use isolated synthetic fixtures for changes in authored order or flags; never
modify stock masters. Existing
[child-world](cgid-child-world-land-selection.md),
[no-LAND](cgid-no-land-cell-publication.md), and
[duplicate-destination](five-master-land-destination-collisions.md) experiments
pin the stock inputs and project comparisons.

## Required observations

1. Bind executable, loaded relevant code ranges, complete ordered plugin
   hashes, patches, runtime/probe build and actual scheduling configuration.
   Preserve each clean/repeated load sequence and prior cache/progress state.
2. At admitted dispatch, record current CELL/world identity, source reader and
   normalized parent file, current stream FormID, raw record provenance when
   translation is known, existing-form lookup/admission result, and attached
   LAND pointer before/after. Do not equate stream ID with raw header ID.
   Record the ONAM owner/map presence and save-map membership, and distinguish
   ignored-header skipping from ownership and already-existing-form rejection.
3. Before/after metadata load, record LAND FormID, source-file array in order,
   data masks `0x8`/`0x400`/low three bits, loaded-data pointer, CELL parent,
   world PNAM and complete parent chain. Distinguish repeat loads from newly
   attached objects.
4. At `0x2A7A70`, record the chosen ordinary/inherited/no-read branch. Capture
   the actual selected file and normalized parent, seek result, selected
   stream type/ID/offset, and entry into data parsing. For inherited lookup,
   record each candidate world/file, coordinate lookup and `0x2BF080` result,
   including the initialized header-tag globals and any stopping record type.
   Capture per-file WRLD base/bounds/OFST entry, indexed-versus-scan route and
   CELL HasTempData before the forward source traversal.
5. Bind the selected source offset to a private payload hash and capture
   loaded heights, alpha bytes, default/alpha texture identities and relevant
   data flags after parsing. Record initializer and reader return separately;
   neither return true nor mask `0x8` alone proves a read.
6. Only then compare grass inputs/packed instances and save-call/final-leaf
   evidence under the actual NGIO path. Empty byte equality does not prove
   equal LAND suppliers; differing texture/terrain data may still yield equal
   grass output.

Private payloads, instruction windows and runtime captures remain ignored
under `captures/private/`. Publish identities, bounded results and hashes,
not game content.

## Acceptance and remaining static work

**Confirmed (derived static):** source association and coordinate-index rules
are now traced for the documented branches. **Unknown:** actual stock admission
sequence, source arrays, registry/owner/save-map contents, loaded branch state
and effective supplier. The conditional Dawnguard prediction requires these
state assumptions; measured state must not be replaced with serialized order.

A proposed native supplier policy needs reproducible agreement on the actual
selected file/record and decoded data across both stock conflicts, ordinary
same-ID overrides, parent-present/parent-missing cases and repeat loads.
Unobserved cases remain explicitly unsupported. A policy change must state
its admitted runtime/version/load-order scope and have separate deterministic
compiler fixtures. Until then, keep
[ADR-0113](../decisions/0113-keep-child-land-selection-observational.md) and
[ADR-0116](../decisions/0116-observational-land-supplier-diagnostics.md):
report provenance without selecting an unsupported supplier.
