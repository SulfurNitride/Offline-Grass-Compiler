# ADR-0104: bounded PE section/relocation correspondence audit

Date: 2026-08-31

## Status

Accepted for F-283's offline static correspondence boundary. Production
integration remains explicitly false.

## Decision

Use a project-owned Python analyzer and canonical validator to audit only the
ordinary PE32+ mapping of the authenticated `TES::GetLandTexture` interval
and its x64 base-relocation records. Inputs are read through the existing
F-281 bounded owner/read-only no-follow descriptor boundary. The analyzer
strictly validates PE32+, x64 machine identity, header and section alignment,
nonoverlapping virtual/raw ranges, target raw backing, selected directory
ranges, and relocation block/patch bounds. It emits normalized metadata and
digests only. The evaluator remains structural and returns
`selection=not-admitted` and `production_integration=false`.

The audit is deliberately scoped to section mapping and base relocations. It
does not claim a live loaded-image byte identity, infer DRM/packing, or treat
the result as a selector rule. The canonical result and validator bind the
image, Address Library, `.pdata`, target interval, PE metadata, relocation
counts, source pins, and conclusion; unknown fields, duplicate JSON keys,
mutations, malformed ranges, zero-fill targets, unknown relocation types, and
inconsistent conclusions fail closed.

## Evidence and rationale

**Confirmed:** the target maps through one raw-backed executable section at
the preferred base, and the mapped 349-byte digest equals the authenticated
raw digest. **Confirmed:** no counted `DIR64` patch intersects the interval;
the selected import, base-relocation, load-config, IAT, and delay-import
directories also do not overlap it. Therefore ordinary section mapping and
base relocations cannot explain the invalid on-disk sequence within this
bounded audit.

The PE format evidence is pinned to MicrosoftDocs/win32 commit
`47e64c189dcb1c1a42c221380ccf0ec81cc82d4b`,
`desktop-src/Debug/pe-format.md:9-11,38-48,91-101`. The CommonLibSSE-NG ABI
and F-281 Address Library/.pdata pins remain unchanged. No image,
Address Library database, private capture, or generated binary is tracked.

## Consequences and next step

**Unknown:** actual live loaded bytes and whether a representation,
transformation, Address Library, or other loader mechanism accounts for the
discrepancy. Existing retained evidence does not include a qualifying loaded
module/RVA byte attestation. A newly reviewed minimal loaded-code byte
attestation is the next decisive question; it must not be launched from this
ADR alone. Runtime selection, helper semantics, and general LAND behavior
remain Unknown.

