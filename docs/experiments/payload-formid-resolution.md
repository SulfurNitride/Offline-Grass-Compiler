# Experiment: payload FormID resolution

- Status: Full/light official-content validation passed; modded-load-order sweep pending
- Priority: P0

## Objective

Prove that FormIDs inside grass-relevant payloads resolve through the containing
plugin's own separated master lists, not through global runtime load indices.
Deleted winning records must suppress earlier records, and a raw zero payload
reference must remain null.

## Pinned rule

Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` implements reference
resolution in
`Mutagen.Bethesda.Core/Plugins/Masters/SeparatedMasterPackage.cs:296-370`.
It selects the full or small list from the raw FormID marker, treats raw zero as
a null reference, and falls back to the current plugin when the encoded index is
beyond that style's master list.

## Synthetic matrix

The standalone tests cover:

- full-master, small-master, full-self, and small-self references;
- case-insensitive plugin-name matching with normalized FormKeys;
- raw-zero null references and invalid source-plugin indices;
- later override selection and a later deleted winner suppressing its earlier
  record.

## Official-content validation

The diagnostic resolves the payload fields immediately needed for grass:

- LTEX `GNAM` to GRAS;
- LAND `BTXT`, `ATXT`, and `VTEX` to LTEX;
- LAND group context to WRLD and CELL.

For `Skyrim.esm` plus `Update.esm`, it resolved 158,987 non-null payload links,
reported 10,930 null LAND texture links, found 97 deleted winners, and observed
zero target-type mismatches. The only dangling targets were 101 LAND texture
links to nonexistent `Skyrim.esm:000844`.

The six-plugin pass added Dawnguard, HearthFires, Dragonborn, and official small
plugin `ccbgssse002-exoticarrows.esl`. It resolved 257,630 non-null links,
reported 13,089 null LAND texture links, found 279 deleted winners, and again
observed zero type mismatches. The same 101 malformed base-master links were the
only dangling targets. Runtime was about 0.90 seconds with about 619 MiB peak
resident memory in the current whole-file diagnostic.

## Interpretation

**Confirmed:** the resolver correctly composes full and small master contexts
for the tested record headers and grass-relevant payloads. Deleted winners are
now explicit downstream state rather than records that can be decoded
accidentally.

**Confirmed:** the stock official data itself contains unresolved LAND texture
links. The compiler must report these and apply a separately verified missing-
texture policy; silently inventing an LTEX record would be inaccurate.

**Unknown:** behavior for duplicate plugin names, cyclic/invalid master lists,
missing enabled masters, and mod-specific malformed links needs a broader
fixture corpus before arbitrary-modlist support is claimed.
