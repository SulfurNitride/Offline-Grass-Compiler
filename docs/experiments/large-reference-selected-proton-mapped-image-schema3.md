# Experiment: static selected-Proton mapped-image schema-3 admission

## Scope

This began as a static/build-only contract experiment. A separately authorized
live Fixture A follow-up is recorded below; it did not reach release/ACK and
did not run Fixture B. The compiler remains standalone and
Skyrim/Wine/Proton-independent.

## Contract under test

The native gate retains the existing reported-path/current-file size/hash/path
and held-file identity checks, then requires a `MEM_IMAGE` main-module mapping,
path-only mapped-filename evidence, and exact dynamically resolved
`NtAreMappedFilesTheSame` status `0x00000000` against a read-only `SEC_IMAGE`
view created from the same held file handle. Every map/view/file cleanup path
is transactional and failure refuses. The held file is completely rehashed
after the mapped comparison, with identity, final-path, and expected-size
rechecks before success. `FILE_SHARE_WRITE` remains for selected-Proton
compatibility, so this is not an atomic concurrent-write claim. No
file-content equality, native Windows portability, Windows file-object
identity, Linux image provenance, or PID equivalence is inferred.

The host profile gate is exact and prelaunch. Its five input hashes are:

```text
proton script      f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e
wineserver         e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149
wine64             0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35
x86_64-unix ntdll fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3
x86_64-win ntdll  99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f
profile digest     e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7
```

The digest is SHA-256 of the exact ASCII lines beginning with
`ogc.selected-proton-profile.v1` and the five `*_sha256=` assignments, each
terminated by `\n`. The five file paths are never serialized into events.

The runner also has a separate prelaunch artifact gate for the approved
canonical Windows Release `GrassOracle.dll`. It holds the canonical regular
file with `O_NOFOLLOW`, streams within the 512 MiB bound, and rechecks
device/inode/mode/size before accepting reviewed SHA-256
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c`. A source
override requires an explicit reviewed lowercase digest. The schema/event
markers are compatibility diagnostics only, not identity proof; later staged
copy/native checks remain mandatory and pathname-to-exec retains its TOCTOU
residual.

Later source rechecks, direct staged-overlay hashing, the
host runner's forwarded override attestation all reuse that reviewed digest as
authority; native code does not consume the override as self-module identity.
The staged overlay is rechecked against it immediately before each bounded
Proton-use boundary and actual gamescope launch. A replacement during
source-to-overlay staging therefore refuses before Proton/Skyrim launch; this
does not establish an atomic or immutable copy, and concurrent-write/pathname-
to-exec residuals remain.

## Evidence status

**Confirmed:** source/static tests require schema 3, reject schema 1/2,
cross-bind relation/profile/status through admission, refusal, rendezvous,
root-trigger, release ACK, runner extraction, and census, and reject malformed,
duplicate, boolean-as-integer, wrong-status, wrong-profile, and false-success
records. The runner's profile wrapper opens the five canonical inputs with
`O_NOFOLLOW`, applies bounded descriptor-based hashing and namespace rechecks,
and retains the descriptors through each Proton exec. It re-attests immediately
before each use and performs no global raw-argv scan. The final path-based exec
has a residual TOCTOU window and is not claimed as immutable loaded-runtime
provenance.

**Confirmed:** the exact selected-Proton synthetic capability remains the
bounded evidence in [ADR-0064](../decisions/0064-selected-proton-mapped-image-identity.md).
The existing private artifact predates this schema-3 hardening; its exact
mapping observations and hashes remain valid bounded evidence, but no
post-repair final-run containment claim is made.

**Unknown at the static checkpoint:** no static/build result proved a live Skyrim admission, root
ownership, release/ACK, graph access, process-memory access, native Windows
behavior, or behavior on another Proton/Wine profile. A later Proton-scoped
integration required separate authorization and a fresh controlled run; its
current fail-closed result is recorded below.

## Authorized live Fixture A follow-up (2026-08-24)

**Confirmed:** the bounded attempt sequence comprised two actual launches and
two prelaunch failures: `live01` was an actual stale-schema launch rejected by
current validation; `live02` and `live03` failed before live runtime evidence,
and their exact causes are not retained in durable artifacts; `live04` was the
only current-schema launch. It ran through the isolated runner and produced an
independently validator-accepted schema-3 admission with
the exact selected-Proton profile binding, relation
`main-module-selected-proton-mapped-image-attested`, mapped-image status
`0x00000000`, the expected eight-plugin order, and the three Fixture A cells.
The bounded root rendezvous and root-trigger identity were accepted as well.

**Confirmed blocker:** the ownership census refused with
`status=refused-empty-argument` and `empty_argument_classification=suffix-empty`.
No release ACK, graph/process-memory read, or Fixture B attempt occurred.
This establishes neither WRLD/RNAM merge behavior nor native/Linux ownership
equivalence. The private capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.

The first attempted capture used an ignored stale schema-2/path-only plugin
and was rejected by current validators. The runner was repaired to default to
the pinned Windows Release schema-3 artifact and authenticate its reviewed
SHA-256 from a held bounded descriptor before private setup. A source override
requires an explicit reviewed lowercase SHA-256. Marker checks are
compatibility / stale-build diagnostics only, never identity proof; later
staged-copy/native checks remain mandatory and pathname-to-exec retains its
documented TOCTOU residual. This repair does not promote the earlier artifact
or relax any safety gate.
