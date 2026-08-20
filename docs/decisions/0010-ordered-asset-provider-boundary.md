# ADR-0010: Canonical virtual paths and ordered asset providers

- Status: Accepted
- Date: 2026-08-17

## Context

GRAS records retain model paths with Windows separators and arbitrary case, but
the standalone compiler runs on both case-sensitive and case-insensitive host
filesystems. Plugin load order also does not, by itself, describe loose-file,
archive, or mod-manager asset priority. Letting each later decoder open host
paths directly would duplicate unsafe path handling and silently produce
different winning assets across platforms.

## Decision

Normalize every GRAS MODL once to an ASCII-case-folded, slash-separated virtual
path below `meshes/`. Reject absolute paths, traversal, empty components,
control bytes, drive syntax, and a bare `meshes` root before consulting any
provider.

Asset providers receive only canonical virtual paths and return bytes with
explicit source kind, source name, and source-relative location. Providers are
queried in caller-supplied order and the first successful read wins. A provider
error is terminal; it is never treated as a miss that permits a lower-priority
asset to win.

The initial providers are an in-memory test provider, a Data-style loose
directory provider, and a named-entry Skyrim SE BSA-v105 provider. The loose
provider indexes only the direct `meshes` tree, does not follow symlinks, folds
path case independently of the host filesystem, and rejects two files that
collide after folding. The BSA provider validates its complete metadata before
indexing, reads only bounded entry ranges, handles embedded names and compression
flip semantics, and uses only the manifest-pinned LZ4 target. A build without
that target reports compressed entries as unsupported. Archive discovery,
mod-manager profile interpretation, and NIF decoding remain separate adapters
behind this boundary.

CLI/config input expresses that caller-owned order as repeatable exact
`loose=<Data directory>` and `bsa=<SSE v105 archive>` values, highest priority
first. The core bounds and validates the complete explicit list before returning
providers, retains input-index provenance, and performs no profile discovery.

## Consequences

- Linux and Windows resolve ordinary ASCII Skyrim paths with the same key.
- Malicious or malformed MODL values cannot escape an asset root through path
  syntax.
- Generator CLI wiring can receive the authoritative ordered asset source list
  through the explicit parser; it still cannot infer that order from plugin
  order alone.
- Named stock BSA entries are readable once the caller supplies the archives in
  authoritative priority order. NIF geometry metadata remains a separate gate.
- The loose index is a snapshot. Callers must not mutate or replace indexed
  files while a compilation is reading them.
