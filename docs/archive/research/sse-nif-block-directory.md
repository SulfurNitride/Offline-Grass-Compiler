# Canonical SSE NIF block directory

## Scope

This is the parser-neutral framing prerequisite selected by the stock collision-
NIF inventory. It accepts only canonical little-endian Skyrim SE NIF
`20.2.0.7`, user version `12`, stream version `100`, and returns an immutable
directory over the caller-owned bytes. It does not interpret `NiAVObject`, node
transforms, collision-object links, rigid bodies, shapes, MOPP data, vertices,
or indices.

## Evidence

**Confirmed:** pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the version tuple and
header/type/index/size/string/group framing in
`include/BasicTypes.hpp:135-169` and `src/BasicTypes.cpp:572-695`.
`src/NifFile.cpp:206-227,1478-1501` independently establishes block-size-based
traversal and the root footer after all block payloads. These are format
citations only: the production parser is independently written and neither
links nor copies Nifly.

The prior read-only stock inventory in
[Stock generic-base collision NIF inventory](stock-collision-nif-inventory.md)
establishes why this directory is the next useful collision prerequisite. It
did not count as stock validation of the new implementation; the separate
post-implementation validation below now supplies that check.

## Implemented boundary

**Confirmed by project-authored synthetic tests:**

- the exact header line, file/user/stream tuple, and endian byte are required;
- block counts, type names, per-block type indices, block sizes, strings, group
  values, block extents, and footer roots are bounded before allocation or
  slicing;
- block-size addition, absolute-offset addition, and root-list multiplication
  use checked arithmetic;
- each block exposes its exact absolute byte offset and non-owning byte span;
- type names and strings are owned by the directory, while the source block
  bytes remain caller-owned under an explicit lifetime contract;
- the exact footer consumes the remainder of the file, validates every root
  index, and preserves zero, multiple, ordered, and repeated roots;
- group values remain opaque. The parser validates their framing but does not
  invent a partition or attachment meaning;
- empty canonical directories remain structurally representable; and
- every failure returns a distinct status family and nonempty diagnostic.

The public result and read-only views are declared in
`offline/include/ogc/NifBlockDirectory.h:15-97`. The bounded framing and exact
extent construction are implemented in
`offline/src/NifBlockDirectory.cpp:13-457`. Synthetic fixtures and malformed
coverage are in `offline/tests/NifBlockDirectoryTests.cpp:93-487`.

## Validation

The focused `offline_nif_block_directory_tests` target covers exact type/string/
group metadata, nonadjacent and zero-size block extents, bounded lookup,
multiple/repeated/zero roots, an empty directory, every strict input prefix,
unsupported header/version/endian values, malformed type/index/size/string/
group tables, overflowing or out-of-input block sizes, invalid roots, and
trailing bytes.

The exact four-job build completed and all 11 CTest targets passed. Fixtures are
project-authored; no Skyrim process, plugin, BSA, NIF asset, profile, prefix, or
private capture was read.

### Private stock cross-check

A later read-only disposable harness ran this production decoder over the exact
four-file F-077 snapshot and explicit Meshes1-then-Meshes0 order. The same
12,185 decoded bases selected 8,141 paths; 8,135 were found, the same six were
missing, and all 8,135 decoded with `ready` status. They contained 228,762 block
instances across 92,943 type declarations, with zero unused declarations,
invalid type views, extent inconsistencies, or root-view failures. Every file
had one root, and the root distribution exactly matched F-077: 7,985
`BSFadeNode`, 114 `BSLeafAnimNode`, 35 `BSTreeNode`, and one `NiNode`.

This cross-check took 0.71 seconds at 715,332 KiB peak RSS using the pinned LZ4
1.10.0 build. All decoded bytes remained in memory; the disposable source,
binary, and directory were removed afterward. No game process, profile,
prefix, or Fluorine data was accessed. These private stock observations test
coverage only; the committed acceptance suite remains entirely synthetic.

## Remaining boundary

**Unknown:** this directory establishes no object graph, transform, collision
attachment, shape, filter, compressed-triangle, MOPP, or query semantics. The
next parser may consume exact block views and type names, but every unsupported
payload or graph shape must still fail closed. The existing grass-specific
`DecodeSseGrassNifGeometry` remains separate; this change does not alter or
silently generalize it.
