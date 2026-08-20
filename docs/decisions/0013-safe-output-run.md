# ADR-0013: Require an explicit safe Grass output directory

- Status: Accepted
- Date: 2026-08-17

## Context

Atomic validation of one CGID file does not define which directory a complete
generation run may create or mutate. Accepting an implicit game path, creating
an arbitrary parent tree, following a directory symlink, or clearing a previous
cache would broaden a CLI generation request beyond its named destination.

The CLI and later GUI also need cumulative publication facts for truthful
progress and output-size reporting while cells are streamed independently.

## Decision

Generation requires an explicit absolute path whose final component is exactly
`Grass`. Every existing path component must be a real directory rather than a
symbolic link. The parent must already exist; preparation may create only the
final `Grass` directory with a single non-recursive operation. Existing regular
directories are reused without scanning, deleting, or rewriting their unrelated
contents.

Each cell filename is produced by `BuildGrassCacheFilename` and published
through the validated atomic `CgidFile` boundary. Creation without overwrite is
the default. Replacing existing regular files requires the explicit replace
mode. ADR-0016 adds a separate exact-resume policy whose missing leaves still
use create-new delivery; reused leaves are counted separately from attempted
and published files/bytes.

The directory is revalidated before each file is published. This prevents
ordinary accidental symlink and path misuse, but the portable path-based API is
not claimed to be race-proof against a hostile process concurrently replacing
directory components. A future hardened service boundary would require
platform-specific directory handles and relative open/rename operations.

## Consequences

- A generation command cannot infer or modify a Steam, Proton, mod-manager, or
  game-install output location.
- Missing parent trees and symlinked/non-directory paths fail before output.
- Existing cache directories are never recursively deleted.
- Default and explicit-replace behavior remains identical to the independently
  tested atomic file publisher.
- Streaming CLI and GUI clients receive monotonic publication counters without
  owning filesystem policy.
