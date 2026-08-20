# Explicit ordered asset-source input

## Purpose

The offline compiler must resolve loose and archived mesh overrides in an order
chosen by its caller. Plugin load order cannot reconstruct mod-manager loose-file
and archive priority, and the standalone core must not inspect a Steam, Proton,
Fluorine, MO2, or Vortex profile to guess it.

`AssetSourceConfig` provides the bounded parser and construction boundary for a
future CLI. It builds on the existing secure loose-directory and Skyrim SE v105
BSA providers without changing their virtual-path or first-found-wins behavior.

## Token contract

A caller supplies repeatable values in highest-to-lowest priority order:

```text
--asset-source loose=/path/to/highest-priority/Data
--asset-source bsa=/path/to/next/archive.bsa
--asset-source loose=/path/to/lower-priority/Data
```

The value syntax is exactly `loose=<Data directory>` or
`bsa=<Skyrim SE v105 archive>`. Parsing splits only the first `=`, so later `=`
characters remain part of the path. Kind names are lowercase and exact. Paths
must be nonempty, control-free, and at most 32,768 bytes; at most 4,096 sources
are admitted. Relative paths are preserved and interpreted by the caller's
working-directory policy. The parser does not canonicalize paths or search for
additional sources.

An empty list is valid at this low-level boundary and performs no discovery.
Generation-mode policy may separately require at least one source.

## API and ordering

`ParseExplicitAssetSourceSpecs` returns typed specifications with their original
input index and deterministic source names:

```text
explicit-asset[0]:loose
explicit-asset[1]:bsa
```

`CreateExplicitAssetSources` validates every supplied filesystem object before
returning any provider. Loose inputs must be readable directories; BSA inputs
must be regular files. Provider construction then applies the existing folded-
path collision and archive-framing checks. A failure returns no partial source
list and identifies the input index.

The successful `sources` vector has exactly the specification order and can be
passed directly to `ResolveGrassModelAsset`. Its first found source wins, while
the provider's existing provenance retains the deterministic source name and
the concrete loose relative path or archive/entry location.

## Validation

`offline_asset_source_config_tests` uses only temporary project-authored data.
It covers exact syntax, first-separator handling, empty/no-discovery behavior,
source/path limits, malformed inputs, two loose directories with reversed
priority, provenance names, a mixed loose-miss/BSA-hit sequence using a
synthetic uncompressed v105 archive, full-set path preflight, provider collision
failure, and rejection of manually reordered or renamed specifications.

No stock archive, profile, mod manager, user INI, or game process is accessed.
Determining the authoritative source list for a particular mod manager remains
the caller's responsibility.

