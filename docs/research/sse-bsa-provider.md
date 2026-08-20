# Skyrim SE v105 BSA asset provider

## Scope

The standalone provider resolves named files from Skyrim Special Edition BSA
version 105 archives. It is intentionally read-only and implements only the
general named-entry path needed to supply grass NIF bytes to the asset boundary.
It does not discover archives or decide their priority.

## Accepted format

The parser requires:

- `BSA\0` magic and version `105`;
- complete folder-name and file-name tables;
- 24-byte SSE folder records and 16-byte file records;
- exact header totals for folder counts, file counts, and name bytes;
- every stored entry range to begin after metadata and end within the archive;
- unique ASCII-case-folded paths for entries below `meshes/`.

Default compression and the per-file bit-30 flip are combined with XOR. When
archive bit 8 is set, the provider validates and skips the byte-length-prefixed,
NUL-terminated embedded path before reading payload data. Uncompressed payloads
are copied exactly. Compressed payloads begin with a little-endian decoded size
and contain an LZ4 frame.

Decoded asset size is bounded by a caller-controlled limit, 256 MiB by default.
Malformed counts, arithmetic overflow, inconsistent name totals, bad
terminators, metadata overlap, out-of-file data, archive mutation, malformed
frames, and output-size disagreement are terminal source errors.

## LZ4 dependency boundary

The optional decoder is enabled only when CMake receives a packaged `lz4::lz4`
or `LZ4::lz4` target. The offline vcpkg manifest and configuration pin the
registry baseline to `ec62869cdd9f80413abb5e4c1d8b68688df932f4`, whose `lz4`
port is version `1.10.0` and pins the upstream archive by SHA-512. There is no
system-library or `pkg-config` fallback. A build without that pinned target can
still index archives and read uncompressed entries; selecting a compressed
entry returns an explicit unsupported error.

## Validation

Project-authored tests construct complete synthetic v105 archives at runtime.
They cover named case-insensitive lookup, BSA provenance, embedded names,
default-compressed plus flipped-uncompressed entries, compressed-entry decode or
explicit unsupported status, non-v105 rejection, out-of-bounds file offsets,
and folded path collisions. No Bethesda or mod asset is a test input.

## Remaining boundary

Archive discovery and winning priority remain caller-owned. The provider also
does not parse NIF metadata; it returns the winning bytes through the same
parser-neutral `AssetSource` interface as loose and in-memory sources.
