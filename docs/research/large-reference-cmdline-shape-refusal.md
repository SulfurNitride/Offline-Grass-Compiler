# Large-reference cmdline-shape refusal

The large-reference root census intentionally rejects empty `/proc/<pid>/cmdline`
elements. This diagnostic records only bounded structure to explain the refusal:
canonical member ordinal, private transient PID/starttime/UID, total cmdline
byte length, argument count, empty indices, and an enum relating argv0 to the
staged image path without serializing that path.

`RootCmdlineShapeRefusal.json` is bound to the current event identities and
held cgroup identity/membership. It is a private, ignored, diagnostic-only
artifact. It cannot establish launch provenance, root ownership, native merge
behavior, or acceptance. All malformed or unstable inputs fail closed, and the
runner never creates nonce release or ACK files on this path. A failed write,
deadline, or namespace race can leave incomplete private residue; the
descriptor-relative validator rejects it, and no non-atomic rollback unlink is
attempted.

Evidence is repository-authored and reproducible in
`tests/test_large_ref_cmdline_shape_refusal.py`; no upstream source is claimed
for this schema.

The one authorized live Fixture A result is retained privately at
`captures/private/evidence-cmdline-shape-a-20260824T230000Z`; its structural
artifact was mode `0600`, SHA-256
`9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`, and
contained 18 members with 11 empty-index offenders. This confirms only the
diagnostic boundary; ownership and merge behavior remain Unknown.
