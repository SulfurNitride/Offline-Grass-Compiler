# Experiment: CGID triangle-total writer policy

- Status: **Designed, not run**
- Priority: P2 compatibility
- Runtime target: Skyrim `1.6.1170.0`

## Objective

Choose a deterministic value for the serialized CGID group triangle-total word:

1. canonical zero; or
2. the apparent intended value `NIF triangleCount * instanceCount`, reduced to
   the native wrapping `u32` result.

This is a policy experiment, not another format-discovery run. It must determine
whether the field changes native-reader acceptance, instance construction, or
rendered grass. It must not attempt to reproduce Skyrim's uninitialized heap
bytes.

## Evidence entering the experiment

- **Confirmed:** the third patch-header `u32` is populated from shape `+0x178`
  times group instance count with wrapping 32-bit arithmetic.
- **Confirmed:** the grass conversion constructor leaves `+0x178` unwritten;
  the captured stock nonzero value is allocator-provided state, not a value
  recovered from GRAS or NIF data.
- **Confirmed:** the native visible-triangle virtual sums the resulting group
  field, while AddGroup allocates its instance buffer from instance count and
  stride rather than the triangle total.
- **Inference:** `NIF triangleCount * instanceCount` is the intended semantic
  value, based on newer CommonLib field names and the native multiplication.
- **Unknown:** whether the native reader, draw path, or downstream cache
  consumer requires a nonzero or semantically correct total.

## Safety and isolation

Use only the existing isolated test installation, isolated Proton prefix, and
headless Gamescope session. Do not use the Steam or Fluorine prefix. Keep the
source fixture, edited variants, traces, images, and manifests under a new
timestamped `captures/private/` directory. Do not commit or redistribute game
assets or generated cache files.

Before changing the active test-cache path:

1. resolve it to an explicit path inside the isolated test tree;
2. reject symlinks or any path outside that tree;
3. copy the existing file, if present, into the private run directory;
4. record SHA-256 and byte size for the existing file, source fixture, game
   executable, loaded DLLs, INIs, plugin list, and relevant NIF; and
5. record the exact commands and runtime configuration in a text manifest.

Restoration is mandatory even after a failed run. No experiment step may edit a
game archive, plugin, NIF, executable, or shared configuration.

## Controlled inputs

Select one already-valid cache whose target cell has a stable, visible grass
group and whose referenced NIF has exactly one unambiguous `BSTriShape`. Decode
it strictly to exact EOF and preserve every decoded field and byte.

Create two variants from that same decoded document:

- `zero`: write zero to the selected group's triangle-total word;
- `intended`: write `BSTriShape triangleCount * instanceCount` modulo `2^32`.

Do not alter type order, path bytes, flags, runtime FormID, patch bounds,
instance count, stride, or packed instance words. Before launch, require all of
the following:

- both variants pass the strict reader and re-encode consistently;
- their byte sizes are identical;
- a byte-offset diff contains exactly the selected four-byte little-endian
  field and no other offset; and
- SHA-256 hashes for the source, `zero`, and `intended` files are written to the
  run manifest before either variant is installed.

If the source already has either candidate value, retain it as that variant;
the other variant must still be derived from the same source bytes. Do not use
the captured allocator value as a third policy candidate.

## Native run matrix

Run each variant in a fresh process at least three times, alternating order
(`zero`, `intended`, `intended`, `zero`, then one fresh run of each) to expose
startup- or allocator-order effects. Use the same save, cell, camera transform,
weather, time, INIs, resolution, plugin order, and warm-up/frame-capture points.
Disable autosaves and unrelated random or time-varying overlays.

For every run, collect these bounded observations:

1. **Reader acceptance:** native reader return/status, error path, loaded type
   and group counts, and loaded instance count.
2. **Instance construction:** group instance count, stride, instance-buffer
   byte size, and a hash of the completed instance buffer or its exact captured
   bytes when the existing bounded probe permits it.
3. **Visible accounting:** group `+0x48` and the visible-triangle total after
   the selected group becomes visible. The expected counter difference is
   recorded, not mistaken for a rendering difference.
4. **Draw behavior:** draw presence, draw/instance counts, and stable geometry,
   material, and instance-buffer identities at the same frame point.
5. **Rendered instances:** a deterministic capture from the fixed camera plus
   an instance-level comparison. Exact instance transforms/counts are primary;
   image equality is supporting evidence because temporal rendering can change
   pixels without changing placement.

A run is invalid if any non-field input hash differs, the camera/cell is not at
the recorded point, the group never becomes visible, or the capture probe
changes cache construction. Preserve invalid-run logs but exclude them from the
decision.

## Pre/post integrity and cleanup

After the last run:

1. remove the installed test variant from the isolated cache path;
2. restore the pre-run file byte-for-byte, or restore absence if none existed;
3. recompute the active path's SHA-256 and size and require an exact match with
   the pre-run manifest;
4. recompute hashes for the executable, DLLs, INIs, plugin list, and relevant
   NIF and require exact pre/post equality; and
5. run the ordinary isolated oracle configuration once only if the existing
   restoration protocol requires it, recording its established digest.

Any restoration mismatch is an experiment failure and must be resolved before
another run. Private variants and captures remain ignored; only summarized
measurements and hashes may enter the public project record.

## Decision rule

- **Ship canonical zero** if both variants are accepted and have identical
  loaded instances, instance buffers, draw/instance behavior, and rendered
  instance transforms across every valid repetition, with differences limited
  to the expected visible-triangle accounting. Also ship zero if intended fails
  while zero alone passes all other checks.
- **Ship intended `triangleCount * instanceCount`** if intended passes every
  check and zero is rejected, suppresses a group/draw, changes instance
  construction, or produces a repeatable rendered-instance defect.
- **No decision** if results vary between repetitions, both variants fail, the
  only difference cannot be localized, multi-shape triangle derivation becomes
  relevant, or the probe cannot distinguish accounting from rendering. Keep
  the writer policy explicitly unresolved and design a narrower follow-up.

The result can be promoted from **Unknown** only after the manifest proves the
four-byte controlled diff, all valid repetitions agree, and cleanup hashes
prove exact restoration.
