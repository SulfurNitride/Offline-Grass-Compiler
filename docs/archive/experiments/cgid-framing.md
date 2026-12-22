# Experiment: CGID framing and round trip

- Status: **Confirmed** for Skyrim `1.6.1170.0`; broader modded corpus ongoing
- Priority: P0

## Objective

Recover the complete stock-compatible CGID container without redistributing
game content, then prove that a bounds-checked standalone codec can consume and
reproduce real files exactly.

## Method

1. Load the stock executable in the isolated 854-by-480 headless prefix.
2. Capture bounded loaded bodies for Address Library reader/writer IDs.
3. Run a one-cell NGIO save with collision/cliff additions disabled solely to
   obtain a genuine native-writer artifact.
4. Derive a packed grammar from writer/reader instruction symmetry.
5. Parse to exact EOF and re-encode byte-for-byte.
6. Cross-check the grammar against an independently published primary-source
   cache corpus.

Private artifacts live under
`captures/private/20260817T071103Z-cgid-fixture/` and are ignored. The cache
SHA-256 is
`f0e1d1cefd6357074e1c9f95404e0c685ecfa941d8e4992eaf384437b8fbfa1c`.

## Acceptance results

- **Confirmed:** private fixture consumes to exact EOF: 7 types, 29 patches,
  7,781 instances, 250,410 bytes.
- **Confirmed:** semantic decode/encode is byte-exact for the private fixture.
- **Confirmed:** 128 external files consume to exact EOF.
- **Confirmed:** the 14 strict failures are concatenations of two individually
  valid documents; all 156 constituent documents parse.
- **Confirmed:** malformed/truncated synthetic inputs and trailing bytes are
  rejected by tests.
- **Confirmed:** delivery publishes only after a same-directory staged file
  passes reread equality, strict decode, exact size measurement, byte-exact
  semantic round trip, and expected-document equality.
- **Confirmed:** temporary-directory tests cover create, default overwrite
  refusal, explicit replace, non-regular rejection, and cleanup without a
  partial final or staged file after validation failure.

## Follow-up

Add compile-cell golden tests when effective surface resolution and patch
ordering are complete. Keep external and private game-derived files out of the
repository.

The temporary fixture configuration was removed after capture. A subsequent
normal `GrassOracle 0.3.37` run without NGIO retained the established canonical
placement digest, confirming that the diagnostic did not remain in the oracle.
