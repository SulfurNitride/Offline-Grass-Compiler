# Reproducible build report

## 2026-08-25 - SetRotation helper static ABI promotion audit

**Confirmed:** review inspected the three existing ignored in-process logs
`captures/private/20260823-set-rotation-window-helper-01/GrassOracle.log`,
`captures/private/20260823-set-rotation-abi20-postsite-window/GrassOracle.log`,
and `captures/private/20260823-motion-target-private-window2/GrassOracle.log`.
The first 151 helper bytes hash to
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; the
139-byte implementation at target-window `+0x20` hashes to
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
available records. Bounded decoding covers 40 helper instructions and 37
implementation instructions, including the direct call at `0xBE65FE` and
post-call boundary `0xBE6603`. Path-local workspace/source/result-column
ownership is now Confirmed for the captured implementation path. The
surrounding 256-byte adapter window also decodes as 157 instructions with four
direct jumps and four returns.

**Confirmed conclusion:** the private windows correct the initial incomplete
inventory but do not satisfy ADR-0048. The helper's unauthenticated
RIP-relative constants resolve to `0x193B300`, `0x193AF40`, and `0x193B310`;
MXCSR/FTZ/DAZ/rounding/exception preconditions and external entry ownership
also remain Unknown. No arithmetic candidate or production path changed. No
Skyrim, Wine, Proton, Gamescope, or new private capture was used.

Focused static/contract validation passed:

```text
./build/contract-check/CollisionProbeContractTests                 passed
./build/contract-check/CollisionProbeContractTests-debug           passed
./build/contract-check/CollisionProbeContractTests-release         passed
python3 -m unittest tests.test_summarize_collision_capture -q       11 passed
```

The unchanged offline trees also pass full CTest 32/32 in both
`build/offline` and `build/offline-lz4` with `--parallel 4`. Full Python
discovery passes 360 tests with one skipped; compileall, py_compile, tracked
shell syntax, and `git diff --check` pass. No rebuild was required because the
audit changed documentation only; the existing offline targets were
nevertheless rebuilt/verified with four-job limits.

Relevant source hashes:

```text
src/CollisionProbe.cpp bdc8dc585dbaa740a8ff9885f55882d0a5bbdc9cb788d216982d9ca0df4b29bf
src/CollisionProbeContract.cpp 6a2369712b8a8653a3e4a2343a919128010862cadc4cb48f9424e6e302683e71
src/CollisionProbeContract.h 552c5048c928db23912c55de8f7744a8dc195306c7a892f6d659fa78ae004be2
tools/summarize_collision_capture.py 811df8b4047acfa4323eea34a64ad2995a34d047463b5f3a06b9a227875af874
tests/CollisionProbeContractTests.cpp af8fe23b7b5f0fc147fbcc86503e24614368249a89c0fde9682ae8b3cbe1047e
tests/test_summarize_collision_capture.py 11c893b99436ba791e306c99366b1fbd4fe048a5cbe6c3381b53cba04a054bf7
tests/RestorableContextHookTests.cpp 09b761e43315c5e448f18cef11027f3dd5dbd9a9d580091929152fafe21fb83c
```

The smallest decisive next step is a same-image authenticated read-only capture
of the three aligned 16-byte constant targets, plus state/entry evidence for
MXCSR preconditions and external ownership. No candidate or production use is
authorized by this bounded diagnostic.

## 2026-08-25 - In-memory collision logical-CGID assembly preflight

**Confirmed:** the new assembly/parser/core/integration checks pass. The
project-owned fixture reaches the production logical assembler from a
collision-aware placement result, then passes strict measure/decode/byte-exact
re-encode validation for one type, three patches, 125 instances, and 4,148
bytes. The encoded-byte SHA-256 is
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Repeated runs match after normalizing only elapsed timing. A zero-type
fixture emits four in-memory bytes but keeps
native_empty_policy_established=false.

The integration driver proves missing geometry and the bounded 4097-reference
operational case fail nonzero without a completion event. In the assembly mode,
the failed scene outcome is emitted before the assembly summary, and no
cell assembly is run for the failed ray result. It recursively
checks that success and failure roots contain no .cgid, private manifest,
Grass output directory, staging, or temp artifact. Collision assembly remains
diagnostic-only and never validates/accesses/creates an output path.
Its blocked-cell case removes both collision and grass meshes and confirms the
semantic blocked/not-run result does not request grass geometry or fail
operationally.

No Skyrim, Wine, Proton, Gamescope, PE runtime, private capture, modlist, or
generated CGID was used.

Validation for this checkpoint: cmake --build build/offline --parallel 4 and
cmake --build build/offline-lz4 --parallel 4 passed; full CTest passed
32/32 in both trees with --parallel 4; the focused parser/preflight/provider
integration set passed 3/3, and the repaired integration driver passed again
with the blocked-cell case. Full Python discovery
passed 360 tests with one skipped; compileall, py_compile, tracked shell
syntax, git diff --check, and tracked-sensitive/binary audits passed.

Final source hashes:

offline/include/ogc/CompilePlanCli.h e788a31290e9b426e30a15604f2de5f4292e914879ca9cb2928bfae63e1eb4cd
offline/src/CompilePlanCli.cpp eaff92536a069ef360a88504217d9ce60d5793c04091c3e4c97423690b6420b9
offline/tools/CompilePlan.cpp cabef2a1f16a3d5edebad1a5546ee40db9ad359d0c3d965648d99aff1f2d2a73
offline/tests/CompilePlanCliTests.cpp 38d22f3ae6d2f3cf01e5fef725794bc8e8ef036f0c57db44927129e2553b32ad
offline/tests/CollisionScenePreflightTests.cpp ccde95324c5fe8592f69771b2a50d6524b6f70389d2914216438469c4f90efce
offline/tests/CollisionScenePreflightIntegration.cmake a320805e00e8b55116823df621075366256eba288adee6896526f09b50b8e41a

## 2026-08-25 - Collision-ray placement preflight bridge

**Confirmed:** the focused parser, synthetic preflight, and real CLI integration
tests pass 3/3. The integration repeats the project-owned scanned-plugin/NIF run,
normalizes only elapsed timing, proves the explicit ray inputs and deterministic
effect counters (256 baseline instances, 256 scene queries, 125
accepted-unchanged query outcomes, 125 final accepted instances, 131
rejected, delta `-131`, with the same baseline/delta in the summary), and
recursively finds no `.cgid` or
private output. Its 4097-reference provider-preflight case returns nonzero,
reports per-cell ray status `failed` (not semantic `blocked`), and emits no
completion event. No Skyrim, Wine, Proton, Gamescope, PE runtime, private
capture, or modlist input was used.

NGIO source context is pinned to commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`; the local audited files have
SHA-256 `2b3de99ecfb040c7cd80a1f66349d3691db58d41e5d330c2597e2b346d8c5d5a`
(`src/RaycastHelper.cpp`), `07db527e9edf070bf3ea2c17bcdc30d1b13c09603106a8abb54f0800b4e4c6d1`
(`src/Config.cpp`), and
`2f72f50900ed4d170b63db6bfa82f57540ac427596c1f28723011e9118edd654`
(`include/GrassControl/Config.h`). These hashes and lines are source context,
not native-equivalence evidence.

Current bridge source hashes are:

```text
offline/include/ogc/CompilePlanCli.h 9f1152c075e8d7ea36517464688651b6b8215638577f2adfd8ed8732062395d9
offline/src/CompilePlanCli.cpp 5a8959c0092c0319afd05c85697f81f5396bf734f679b10c15c9170356436b46
offline/tools/CompilePlan.cpp ec17bb30cfdb6a8015a225be2307d4c2d932424804d36c1fff08d7d28f28b062
offline/tests/CompilePlanCliTests.cpp 22155f09eb3970bbf248f5a4fc91c950a771a3da12f44242bca82720cf573e5a
offline/tests/CollisionScenePreflightTests.cpp e61123cac3f88170da09093ee4c978beeb389adcf025b93015a5e99c314006ed
offline/tests/CollisionScenePreflightIntegration.cmake 5894d99b06ffa7b64d66099d329cdbd533eef6e3bfc7f992e3afd0f5990bb6c7
```

## 2026-08-25 - Owned normalized collision provider bridge

**Confirmed:** fresh source builds completed with no more than four jobs:
`cmake --build build/offline --parallel 4` and
`cmake --build build/offline-lz4 --parallel 4`. Full CTest passed 32/32 in
each tree with `--parallel 4`; the focused provider/preflight/integration set
passed 3/3. The integration driver was rerun against its exact owned roots
and passed repeatedly, including deterministic output, provider evidence,
no `.cgid`/private output, and nonzero operational-failure behavior.

The project-owned preflight fixture reaches a move-only snapshot containing
one direct normalized scene and provider, passes `CheckScene`, and returns a
deterministic `QueryRay` hit. Provider workspace evidence is the configured
bound (`4096`), not allocator capacity. Ready events use
`project-normalized-direct-slice-provider` and `native_scene_complete=false`.
No Skyrim, Wine, Proton, Gamescope, PE runtime, private capture, or modlist
input was used.

Reproducible source hashes for this bridge are:

```text
offline/include/ogc/CollisionScenePreflight.h 00b3417332a7dfae5bb2ed241f2257117e20b4b38d79814513debdbb148da1cc
offline/src/CollisionScenePreflight.cpp 83a3e1b7553fa9efaee63df0454135ed0ad0ae79ade0a8f5b41d312b511f9e34
offline/include/ogc/NormalizedCollisionSceneProvider.h c20bf0e1c96778ce9b81f2c2532f00dbd4d2e72bdce63a718c94b3571e58a0d7
offline/src/NormalizedCollisionSceneProvider.cpp 6abd62bc61ea3f2b6d58b119883be7b8289d15a915ea34a337ec4e930db70ca8
offline/tools/CompilePlan.cpp 5ea5302bba33a04503f4a50d49d6fb56841e4e9cc63dde96a798ccccd0601cc7
offline/tests/CollisionScenePreflightTests.cpp eb4aeb24c04ce427a9f013c591ed79c2a033951e7a140b26a15fe806b054eff3
offline/tests/CollisionScenePreflightIntegration.cmake f7d37f623382775e6a19b35fb87c4b82ba84f861ba232c75a9fd60902b601772
```

## 2026-08-24 - Current-schema Fixture A fail-closed live checkpoint

**Confirmed:** read-only preflight found the exact selected-Proton 10.0
five-input profile available and matching the pinned profile digest, with no
conflicting exact project unit/process names. The bounded sequence comprised
two actual launches and two prelaunch failures: `live01` was an actual stale
schema-2/path-only launch rejected by current validation; `live02` and `live03`
failed before live runtime evidence, and their exact causes are not retained in
durable artifacts; `live04` was the only current-schema launch. No current
schema evidence was taken from `live01`; its bounded ignored capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live01`.

After a contract-preserving runner repair (physical project-root
canonicalization, current pinned Windows Release DLL default, and a held-FD
pre-private-setup SHA-256 artifact gate), the fresh `live04` Fixture A attempt
reached validator-accepted schema-3 admission, root rendezvous, and
root-trigger identity. It then returned the bounded census refusal
`refused-empty-argument` / `suffix-empty`; no release ACK, graph/process-memory
read, or Fixture B attempt occurred. The current ignored capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`. The
fresh runtime root is retained by the failure-evidence policy, while the exact
project unit and checked process-name inventory are empty after cleanup.

This is bounded admission/mapped-image and fail-closed structural census
evidence only. It does not establish WRLD/RNAM merge, attachment, filtering,
ordering, graph ownership, Linux image provenance, or generation behavior.
No modlist or unrelated process state was inspected.

The approved default plugin is bound before private setup to SHA-256
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c` using a
canonical regular-file `O_NOFOLLOW` descriptor, bounded streaming read, and
device/inode/mode/size rechecks. A source override requires an explicit
reviewed lowercase digest. Marker checks are compatibility/stale-build
diagnostics only, never identity proof; later staged-copy/native checks remain
mandatory and pathname-to-exec retains its documented TOCTOU residual.

The reviewed digest remains authoritative through later source rechecks,
direct staged-overlay hashing, and the host runner's forwarded override
attestation. Native code does not consume that override as self-module
identity. The staged overlay is rechecked against the reviewed digest
immediately before each bounded Proton-use boundary and the actual gamescope
launch. A source replacement during staging is detected and refused before
Proton/Skyrim launch. This is not an atomic or immutable-copy claim;
pathname-to-exec and concurrent-write residuals remain explicit.

Current repaired source/artifact identities used for this checkpoint are:

```text
scripts/run-oracle-large-ref-merge-isolated.sh 32f5a2749f29d8dc950835c114e7f384abb323c47b5bf2299a9c5952b0735bdc
scripts/observer-cgroup-scope.sh 30efae6a74b4aff60f7e3ac4d484474f82e06f6c7c316ba6c0a249c89366bdfd
tools/attest_oracle_plugin.py 52f9bcb3fc6c80d3fe65b37ca9816b7ddedd0314d4f3d1f3ecc32f642c950081
tests/test_large_ref_runtime_capture.py a05c2ab858240cbcc4f7d84e31cda7108a2c82ed4dbd8c8e895c2f483212eaad
build/validation-win-release/GrassOracle.dll b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c
```

Post-repair validation passed: the focused large-reference/profile set passed
131/131; `python3 -m unittest discover -s tests -p 'test_*.py' -q` passed 360
tests with one opt-in skip; offline and offline-lz4 CTest each passed 32/32
with `--parallel 4`; `compileall`, `py_compile`, tracked shell `bash -n`,
`git diff --check`, raw host/private-path audit, and tracked-binary-addition
audit passed. No Windows rebuild was needed for the shell/test/docs-only
repair, and no PE executable was run directly on Linux.

## 2026-08-24 - Compile-plan collision-scene preflight bridge

**Confirmed:** the new `offline_compile_plan --collision-scene-preflight`
mode builds one reusable bounded collision context from the real compile-plan
ordered opaque `ScannedPluginSnapshot` objects, derives resolver/winners from
those objects, indexes the same cell identities, and assembles one direct slice
on demand. Each successful factory owns moved bytes, index, header, and private
digest; failed scan/header decode yields no snapshot. It requires explicit
asset sources, implies base-LAND planning, rejects publication options, and
writes no cache or private manifest. Ready results remain
`project-normalized-direct-slice` with `native_scene_complete=false`; no Skyrim
or runtime execution was performed. This historical 2026-08-24 result is
superseded/extended by current F-179, recorded in the section above, which
adds the owned normalized provider.

`cmake --build build/offline --parallel 4` and
`cmake --build build/offline-lz4 --parallel 4` completed. CTest passed 32/32
in each tree with `--parallel 4`, including the new CLI and preflight seam
tests. The integration driver is repeatable: it deletes only its exact
build-test roots, recreates project-owned fixtures, compares two runs after
normalizing only elapsed time, and checks the nonzero operational-failure
path. No game, private asset, cache, or runtime process was used. Reproducible
source hashes for the repaired bridge are:

```text
offline/include/ogc/CollisionScenePreflight.h 7143472b5d9a2a4e3771a56bf88e90c94ffc8d7f2d9853dc9fdf3ef295ebb367
offline/src/CollisionScenePreflight.cpp 6fc6a8f4f746b0a8bd532a58454a4c7d1349df49d16ad0cfe237f7a00ab05c91
offline/tools/CompilePlan.cpp f963451d9d945d6805b273b4f9996ddf9e4407ebb6451e160543b6fc23fda572
offline/src/CompilePlanCli.cpp 7f015f31889e1ebd84069926e0288c5dd49756c36f14094d256961fa3277d6cc
offline/include/ogc/PluginScanner.h 4cff71ef6df1864eb97df93e75d81908f1b527e70e2bd6f24247bbf9d6d72628
offline/src/PluginScanner.cpp 6397adbcefe051bc5c1dee31ff2349bfd5d070d9540b6d9fa24175d045a9dd18
offline/src/NifCollisionCellScene.cpp 8569255a45de0a0d5c9a9dabf99d968309739e41a0bf652a790ce327ed6f066f
offline/tests/CollisionScenePreflightTests.cpp 896f131d3ebda69605c7296cf0fc43d4fa25080cb08479f825473810357a6618
offline/tests/CollisionScenePreflightIntegration.cmake 63397899b2b795dfbb2173c8cb75e2b3e96f94e4d85fa5a1f091846888c28924
offline/tests/CompilePlanCliTests.cpp e707cda4efa637abb01d89c20348a8f21e408620d7bafa25dc8b0a3f26a74d20
```

Fresh verification for this repaired bridge: both offline and offline-lz4
CTest matrices passed 32/32 with `--parallel 4`; the focused preflight
integration passed twice consecutively. Full Python discovery passed 349 tests
with one opt-in skip. `compileall`, `py_compile`, tracked shell `bash -n`,
`git diff --check`, and the tracked sensitive-artifact audit passed.

## 2026-08-24 - Static schema-3 selected-Proton mapped-image prerequisite (historical checkpoint)

**Confirmed at the static checkpoint:** before the separately authorized live
follow-up above, this milestone performed no live execution. Native source and
Python/static tests now require schema 3 and the exact selected-Proton mapped
image relation/profile/status through admission, refusal, rendezvous, release
ACK, root-trigger, runner extraction, and census. The host gate independently
canonicalizes, rejects symlinks, hashes bounded held descriptors, rechecks the
exact five Proton inputs, and retains those descriptors through each wrapped
exec. The wrapper re-attests immediately before every Proton use; its final
path-based exec retains a documented residual TOCTOU window and is not
immutable loaded-runtime provenance. Native success rehashes the held file
after mapped comparison and rechecks identity/path/size. The runner performs
no global raw `/proc/*/cmdline` scan. The existing private synthetic artifact
predates this hardening; its exact mapping observations and hashes remain
bounded evidence, but no final-run containment claim is inferred
retroactively. At that static checkpoint, no Skyrim/Fixture A/B, release/ACK,
graph, or process-memory authorization followed; the later bounded A result is
recorded above.

**Current CMake registration remains:** each Windows validation tree has 11
tests (six Python contract tests and five native PE launcher-level tests). The
mapped-image Python CTest passes 1/1 in each tree. Full cross-built CTest on
Linux passes the six Python tests and the five unrelated PE executables fail
with `Exec format error`, because Linux cannot execute them directly; this is
not a product regression and does not mean PE runtime tests ran under
Windows/Wine.

Focused large-reference/profile Python tests passed 130/130; full Python
discovery passed 349 tests with one opt-in skip. Offline and offline-lz4
build/CTest remained 30/30 each. Pinned Debug and Release plugin rebuilds completed with
`--parallel 4`; applicable six Python CTests passed 6/6 in each tree. No PE
executable was launched. Current hashes are:

```text
src/LargeReferenceRuntimeCapture.cpp 1a8401a202e30391328125c1cbff4077d45356feb7bd664c67f8514980c54568
scripts/run-oracle-large-ref-merge-isolated.sh 50c3ec402fbf09928ab1a71eea5c789a0a8a47d0f8ddefbb23329693bf8ede76
tools/attest_selected_proton_profile.py a014a5543eeb504d0808dcb1e12f66876ced071f989926bfade45b3fe1804bfc
tools/validate_large_ref_admission.py 6afe9e73b9c24d7b993b03205f11c2202e7acd6cd6854e113e25728c5fd7d5ba
tools/validate_large_ref_refusal.py ee230198b6e8df49e0f92dc1f5bdcf2b0d6dc26df8d73053bdb2329cde226475
tools/large_ref_root_census.py 520c7c8559c3bc2e3cf56c176947ae8c485f28a881a28028bc906df860836be5
tools/validate_large_ref_root_trigger_identity.py c46998515fff29ec1f4dc9b936fac9609de030dd046f267da3071ff3b211dafc
build/validation-win-debug/GrassOracle.dll c0095b3ddc80fe77132bf6766b20c1f9a8e3277bd34b0384fbe406e3d8ea0032
build/validation-win-release/GrassOracle.dll b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c
Debug PE A/B 0617975d728edf83c0d3d446cd5f5870b7b7878a45c657c9181daf82727f2fe4 / 11ebe219a2ce3473649065db576b2b37111334ea2b0fdf6199fe177646e593be
Release PE A/B e4925cde7edaa1f612d67cee11ad12660e9bf077207bb4559063faf9d4106034 / bea6cf1852bc78651b16cd84308611673d0f975ee1ce0d2ce0d7f6e5cc6c82f2
```

## 2026-08-24 - Post-run mapped-image hardening (static only)

**Confirmed:** no Proton/Wine/Skyrim/Gamescope process was launched for this
repair and the one authorized live experiment was not rerun. The independent
validator now checks the held primary/sidecar pair, exact digest framing,
canonical 0600 non-symlink files, final cross-pair namespace identity, and
Fixture A/B observation sizes. The runner has no global `/proc/*/cmdline`
scan; its dedicated transient cgroup is the ownership boundary. Outer raw
Proton/PE symlink or noncanonical inputs refuse before private state creation.
Cleanup publishes `removed` only after deletion succeeds and otherwise retains
truthful evidence.

The existing live artifact predates this post-run hardening. Its exact mapping
observations and hashes remain bounded evidence, but no final-run containment
claim is inferred from the repairs. See [ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md)
and [F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).

Focused post-repair test results: `python3 -m unittest -v
tests/test_mapped_image_identity.py` — 20 passed; full discovery — 334 passed,
one opt-in skip; offline and offline-lz4 CTest — 30/30 each; `compileall`,
`py_compile`, `bash -n`, and `git diff --check` — passed. The pinned builder
rebuilt Debug and Release PE targets with `--parallel 4`; their applicable
`grass_oracle_mapped_image_identity_contract_tests` passed 1/1 in each tree.
The current CMake registration is 11 tests in each Windows validation tree:
six Python contract tests, including the mapped-image test, and five native PE
launcher-level tests. When full cross-built CTest is invoked on Linux, the six
Python tests pass and the five unrelated PE executables fail with the host
error `Exec format error` because Linux cannot execute them directly. This is a
cross-build host limitation, not a product regression; no PE runtime test was run under Windows
or Wine by that invocation.

Post-repair source/fixture hashes are: probe source
`e0193f439e6ced8cdefe6afc7b1872a59676a07dd5cb9be0898d0713d9757e1b`;
Debug A/B `0617975d728edf83c0d3d446cd5f5870b7b7878a45c657c9181daf82727f2fe4` /
`11ebe219a2ce3473649065db576b2b37111334ea2b0fdf6199fe177646e593be`;
Release A/B `e4925cde7edaa1f612d67cee11ad12660e9bf077207bb4559063faf9d4106034` /
`bea6cf1852bc78651b16cd84308611673d0f975ee1ce0d2ce0d7f6e5cc6c82f2`.
Debug/Release `GrassOracle.dll` hashes are
`3b5f9539d0dfb64576a6b3bf1997d9ac42420cff2a17a6f8579ebaa57c91e1de` /
`2fc0dd10e5bb613623c79934bf9fb0fddc4a1c6dd325d26e75df3b901a8af5d3`.

## 2026-08-24 - Static native main-module attestation prerequisite

**Confirmed static boundary (historical pre-repair note):** no Skyrim, Proton,
Wine, Gamescope, Fixture A, or Fixture B process was launched. An earlier
bounded process scan found no matching project unit/survivor; that scan is not
part of the repaired runner, which performs no global raw-argv inspection.
Ignored historical private diagnostic directories were not read or changed.

The native implementation opens the current file at the reported main-module
path, then uses final DOS-path normalization, bounded exact size, and Windows
CNG streaming SHA-256. BCrypt property values are read into separate DWORDs
with exact byte-count checks, and every read/hash failure refuses before
`BCryptFinishHash`. The runner passes only the expected canonical `Z:` path and
decimal size in the child environment after path/stat/hash rechecks; it does
not hold or bind that overlay executable to the loaded image. The historical
schema-2 admission/refusal/rendezvous/ACK/root-trigger validators required the
reported-path/current-file relation. Current schema-3 validators require the
selected-Proton mapped-image relation,
profile digest, and exact mapped-image status across those records. Loaded-
image portability, Linux image provenance, and Windows/Linux PID equivalence
remain explicitly unestablished. See [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).

**Confirmed build/test results:**

- `cmake --build build/offline --parallel 4` — passed.
- `cmake --build build/offline-lz4 --parallel 4` — passed.
- `ctest --test-dir build/offline --output-on-failure --parallel 4` — 30/30 passed.
- `ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4` — 30/30 passed.
- Focused large-reference Python suite (`admission`, `refusal`, `runtime`,
  `root_census`, and `cmdline_shape_refusal`) — 95 tests passed.
- `python3 -m unittest discover -s tests -p 'test_*.py' -q` — 314 tests
  passed, one opt-in test skipped.
- `python3 -m py_compile` on modified Python/tools/tests, `bash -n
  scripts/run-oracle-large-ref-merge-isolated.sh`, and `git diff --check` —
  passed.

The host-side `build/validation-win-debug` and
`build/validation-win-release` requests initially reported their expected
`/work` source-directory mismatch; the caches are valid when evaluated in the
pinned builder. Both trees then rebuilt successfully inside image
`localhost/grass-oracle-builder:latest`, image ID
`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5`, with
the repository mounted at `/work:Z` and VCPKG/CMake parallelism capped at 4:

```text
podman run --rm -v "$PWD:/work:Z" -v "$PWD/.cache/vcpkg:/root/.cache/vcpkg:Z" -w /work --entrypoint bash localhost/grass-oracle-builder:latest -lc 'set -euo pipefail; export VCPKG_MAX_CONCURRENCY=4; cmake --build /work/build/validation-win-debug --parallel 4'
podman run --rm -v "$PWD:/work:Z" -v "$PWD/.cache/vcpkg:/root/.cache/vcpkg:Z" -w /work --entrypoint bash localhost/grass-oracle-builder:latest -lc 'set -euo pipefail; export VCPKG_MAX_CONCURRENCY=4; cmake --build /work/build/validation-win-release --parallel 4'
```

Debug `GrassOracle.dll` SHA-256 is
`bf908bc4c127a684aa2b6b523601a384c3747634b901f3a8cccc4e666fe4454c`;
Release SHA-256 is
`930a1d7b3bf29ecae9bb87d0ba5d911946b2f6d522c56491c741d4b5fd035ceb`.
**Historical pre-mapped-image registration (2026-08-24):** each tree
registered 10 CTests; the 5 Python/source-contract tests passed in each tree via
`ctest --parallel 4 -E
"(control_flow|collision_probe_contract|restorable_context|owner_thread)"`.
The 5 cross-built PE tests in each tree were not executed because Wine is not
available; no Wine/Proton/Skyrim process was launched. Windows compilation is
therefore **Confirmed**, while selected Wine/Proton final-path API behavior
remains **Unknown** pending the explicitly gated diagnostic.

Security-sensitive source hashes for this static checkpoint:

```text
src/LargeReferenceRuntimeCapture.cpp 767a9ac53e22dc8868a29d2b8ec40c45e40f8f13b1366dddc101855697f0a5f2
tools/large_ref_root_census.py 6b9f6bb2f5c7cbf5d78789d6b64598384f0c228b52d94df37bf09c83c98cf9c1
tools/validate_large_ref_admission.py 2c5d12e7205ebdbf29e0ae24c18d38ee948266f1beeb6f49704f38957ff6077a
tools/validate_large_ref_refusal.py ea7986c7bdbb24ae0c99be339598123399f00a80f7ef683835803c134f988a4b
tools/validate_large_ref_root_trigger_identity.py a09860d961e498c9204d49e7cf926c7546badb5b8e440af8356c9fdeafcc50db
scripts/run-oracle-large-ref-merge-isolated.sh 6ce4ab68eb87b86572f930d55ff525118e57515d827a59cca6446c72c11936aa
tests/test_large_ref_runtime_capture.py 5910568eb1b198f39eac4e1229041c5f22e4f864c3f3435ba6b900c571f901ab
tests/test_large_ref_root_census.py 4a423dcce93097e7506b7c8c2b6d5456699239e3d2cbde45ca2307054829062d
tests/test_large_ref_admission.py a8ab6454c08e4082313c5c2d4e36042672f5bb6e413b7b40f4438ed279b568c0
tests/test_large_ref_refusal.py 148b96a748801a98fb9e1037811bc2ca1a0f65e4a51082d56782a638a3344829
docs/decisions/0063-native-module-attestation-contract.md 475d0827d67b32685c51e748a3e0cd834cf3d9c1a3920e04a9fe3410a71abfff
```

This paragraph is a historical pre-ADR-0064 checkpoint. Its statement that a
synthetic PE mapped-image/path-replacement experiment was the smallest next
gate is superseded by the completed selected-Proton diagnostic recorded in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md) and
[F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).
The completed result remains diagnostic-only and does not authorize release,
ACK, graph/process-memory reads, Skyrim/Fixture A/B, or a schema-2 relation.

## 2026-08-24 - Static root-trigger identity prerequisite (historical pre-attestation checkpoint)

**Confirmed static validation:** no Skyrim, Proton, Wine, Gamescope, Fixture A,
or Fixture B process was launched. `cmake --build build/offline --parallel 4`
and `cmake --build build/offline-lz4 --parallel 4` both passed. CTest passed
30/30 in each tree with `--parallel 4`. Focused Python validation passed 50/50
for the root census/cmdline/trigger/runtime suite. Full discovery passed 309
tests with one opt-in skip:
`python3 -m unittest discover -s tests -p 'test_*.py' -q`. Compile/syntax
checks passed: `python3 -m compileall -q tools tests`,
`bash -n scripts/run-oracle-large-ref-merge-isolated.sh`, and `git diff --check`.
No project-owned OGC synthetic survivor was left by tests.

Security-sensitive source/test hashes for this checkpoint:

```text
tools/large_ref_root_census.py fcf85ce54b47bdf4bef97e83bd2394552636ef5422a238a07c9818d559c5881f
tools/validate_large_ref_root_trigger_identity.py 110d4966d4ea4e184076c480efdab125b57c880af31abe08a9ae4acd3cb458d4
scripts/run-oracle-large-ref-merge-isolated.sh a48cab06a3d2c797088cdca5344cfdca5cafd8c82c0ee6749ce8eede48ef72f3
tests/test_large_ref_cmdline_shape_refusal.py e1a15e0ab5a09eb05ca0d8c34fb5a25d18aa620c3b618489691eccc15f206555
tests/test_large_ref_runtime_capture.py 998bdaa3de7d1e6672140f31de28e621281e90c303ca81fe01307679eb975f9e
```

The milestone remains diagnostic-only. The pair validator independently
cross-binds both artifacts and both sidecars before final namespace
rechecks. The artifact labels native module relation and executable provenance
**not-established**; static tests do not authorize a live run, release, ACK,
graph read, or Fixture B.

## 2026-08-24 - Final harmless prefix probe and bounded Fixture A failure (historical pre-cmdline-shape artifact)

**Confirmed live preflight:** Source was clean at `d1d841d` (parent
`692e2e9`); `runtime/private` and `captures/private` were git-ignored; no
matching Wine/Proton/Skyrim process or `ogc-*` unit was active. Static probe
assertions confirmed only fresh private-root writes and the exact
`Proton run cmd.exe /c exit` helper command.

**Confirmed live probe:** Exactly one fresh probe ran under
`ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. Capture
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
runtime `runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`
were mode `0700`; the exclusive `PrefixInitialization.json` was mode `0600`,
847 bytes, SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`, and
strictly validated as `success`, helper `0`, `timed_out=false`,
`identity=verified`. The prefix was fully contained under the fresh runtime
root and contained `system.reg`, `user.reg`, and `userdef.reg`. The final unit
was `not-found/inactive/dead`, its cgroup directory was absent, and the
matching process inventory was empty.

**Confirmed bounded A result (historical, superseded by the structural refusal
artifact recorded below):** After the probe gate, exactly one command ran:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-controlled-a-20260824T221053Z a
```

It exited `1` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service` and runtime root
`runtime/private/large-ref-merge-20260824T221457Z-1710500`. Current validators
accepted the one blocked admission and held root event, but the bounded census
refused `proc cmdline contains an empty argument`. No root census acceptance,
native release ACK, or nonce-bound release exists. The final unit was
`not-found/inactive/dead`, its cgroup was absent, and the matching process
inventory was empty. Fixture B was not run. This is developer-oracle evidence
only; no offline compiler dependency changed.

**Offline validation after the bounded live gate:** strict current-schema
validation of the probe and A artifacts passed; the production Fixture A
manifest parser/resolver passed; focused validation passed (158 tests, one
opt-in skip); full Python discovery passed (295 tests, one opt-in skip);
`python3 -m compileall -q tools tests`, `bash -n scripts/*.sh`, both lifecycle
shell suites, CTest (30/30 with `--parallel 4`), and `git diff --check` all
passed. The deterministic empty-argument census refusal test is included in
the current source hash `0919d12b65921d90713ae7d07ec51da012e36759dfe54cab511ee1ad49759943`.

## 2026-08-24 - Bounded prefix-initialization diagnostic milestone (historical pre-final-repair checkpoint)

**Confirmed static checks:** `bash -n scripts/*.sh`,
`python3 -m unittest -v tests/test_prefix_initialization_diagnostic.py`
(10/10), `python3 -m unittest -v tests/test_observer_cgroup_scope.py`
(57 passed, 1 opt-in skip), `bash tests/test_observer_process_lifecycle.sh`,
`bash tests/test_observer_prefix_cleanup.sh`, and `git diff --check` passed.
Full Python discovery (`python3 -m unittest discover -s tests -p 'test*.py'`)
collected 295 tests with one opt-in skip and passed.
The bounded helper/diagnostic path records exact status, timeout, identity,
and capped output through held runtime/capture descriptors with exclusive
artifact creation. “No registry setup” means no runner-installed Skyrim
installed-path / `reg.exe` stage; Proton prefix initialization did create
normal Wine registry hives. No game or modlist path is part of this harness.

Current source/test hashes for this milestone (the older hash block below is
historical, from the prior root-owner checkpoint):

```text
scripts/observer-process-lifecycle.sh 63523f2be9218ab86efd0e6ce87ae2fafd1aa279f38704c5f01f8848f7b9c164
scripts/run-oracle-large-ref-merge-isolated.sh f1630100e09ccab9e2b57f7caec9f6fa8e604da7ae4b4a1a11c20667cee2e172
scripts/run-prefix-initialization-probe-isolated.sh 27ffd7ffb6ed6234f36712f9592e86d51dfa81129d661967084982ce22087700
tools/run_bounded_helper.py b4512e5ac017b3fc63cc0b3b93975aeb74b87fdc9fb7f6c43c99c70ea6a9e4dd
tools/write_large_ref_prefix_initialization.py a247af4d920f3ead37330ad8ebd45a135654571758838c273673060f313b7075
tests/test_prefix_initialization_diagnostic.py 482156ca2d4b86575f38eed5fa5e74d8b37e961783c3634a4f1aed1b70ee9729
```

**Historical pre-final-repair controlled live diagnostics:** Three total
fresh-prefix probes were run,
each under the existing authenticated transient service/cgroup boundary and
only `Proton run cmd.exe /c exit`. The first exposed an instrumentation defect:
`ulimit -f 16` caused Proton's prefix copy to fail with
`OSError: [Errno 27] File too large`; it is not valid Proton evidence. “No
registry setup” in this report means no runner-installed Skyrim installed-path
/ `reg.exe` stage; corrected Proton initialization did create normal Wine
registry hives. The two corrected probes created complete prefixes and recorded
helper status 0, but the pre-final-`exec` tracked-helper identity check refused.
Their private
artifacts are under ignored `captures/private/prefix-initialization-probe-*`
and roots under `runtime/private/prefix-initialization-probe-*`. All transient
units were collected and read-only checks found no Wine survivor. The final
`exec` repair was covered statically but not live-proven because the three-run
limit was reached. At this historical checkpoint only, stable live bootstrap
remained **Unknown**; no Skyrim,
Gamescope, SKSE, runner-installed Skyrim installed-path / `reg.exe` registry
stage, modlist, A, or B operation occurred. Proton prefix initialization did
create normal Wine registry hives in the corrected attempts.
This historical record is superseded by the successful final-repair probe in
the checkpoint at the top of this report.

## 2026-08-24 - Bounded root-owner correlation, deadline, and ACK validation

The reviewed implementation is in
`src/LargeReferenceRuntimeCapture.cpp`,
`tools/large_ref_root_census.py`,
`scripts/run-oracle-large-ref-merge-isolated.sh`,
`tests/test_large_ref_root_census.py`, and
`tests/test_large_ref_runtime_capture.py`. The existing admission/refusal
source contracts remain unchanged. The Linux module is private
oracle-validation infrastructure; offline core and production CLI paths do
not require Wine, Proton, or Skyrim.

Historical source hashes for the prior root-owner checkpoint are:

```text
src/LargeReferenceRuntimeCapture.cpp 6a453cd7254973ee43f14ce2adb5e1c0ebf5b9b028687144bc8f3290991d3b15
tools/large_ref_root_census.py 3f1c0e73d376ab690af8c343774c1f134fdc50c49e2c344297730e5fec94b4a7
scripts/run-oracle-large-ref-merge-isolated.sh e19bc3c04489185195be559ca3c6137f3882c782e4620b846be2fcfe3d360f80
tests/test_large_ref_root_census.py 9e3f0f869026c4c89d074fd37105c4978f4732e21829422f4cf44f4bcb5e387b
tests/test_large_ref_runtime_capture.py 3a760922a9a15156b9a8a08adb39eab8a422b9981792f4cc0028b75d5f74aa16
CMakeLists.txt 7c4013fae61f37d9e8afa8b37b243af2bf48fff8d6339f8181330a856707fe26
```

Static/synthetic validation completed:

The repaired result contract is `status=correlated-match` with
`launch_correlation=nonce-bound-metadata`,
`executable_provenance=not-established`, and
`staged_image_mapping=not-observed`. The Python protection helper mirrors the
native six-base readable `VirtualQuery` allow-list and rejects execute-only,
no-access, guard, and unknown modifiers. A single injected monotonic deadline
covers image hashing, member/proc reads, artifact writes, and release; the
native `large-ref-root-release-ack` is required after release before success.

```text
python3 -W error -m unittest tests.test_large_ref_root_census tests.test_large_ref_runtime_capture tests.test_large_ref_admission tests.test_large_ref_refusal -q  # 76/76 passed, warning-clean
python3 -W error -m unittest discover -s tests -p 'test_*.py' -q       # 284 passed, 1 opt-in skip
python3 -m compileall -q tools tests                         # passed
bash -n scripts/run-oracle-large-ref-merge-isolated.sh        # passed
ctest --test-dir build/offline --output-on-failure --parallel 4 # 30/30 passed
git diff --check                                              # passed
```

The capped package build used the installed
`localhost/grass-oracle-builder:latest` image and the repository mounted at
`/work:Z`:

```text
podman run --rm --tmpfs /vcpkg-cache -v "$PWD:/work:Z" -w /work --entrypoint bash localhost/grass-oracle-builder:latest -lc 'set -euo pipefail; scripts/build.sh'  # passed; CMake/vcpkg concurrency 4
build/GrassOracle.dll sha256 678443484b4b8ac981d0103abd0f4adcec6284f1a66c987483cc0929e8e31a19 size 1386496 mode 0755
dist/GrassOracle-0.3.67.zip sha256 ad8af95c3cb2ec3477cd7a76e7add40a49bbd126e547a5a05077429874fe6338 size 475440 mode 0644
```

Controlled A diagnostics remain non-decisive. Initial/rerun/rerun2 had
malformed native JSON (fixed quote); fixed/final2 had disappearing maps;
final3/final4 had helper map deletion races; final5 had valid `(deleted)` map
paths; final6 timed out; final7-final10 showed no staged image map and led to
the nonce-correlated launch-metadata contract; final11 failed prefix registry setup;
final12 and the first post-repair
`captures/private/evidence-a-root-rendezvous-20260824` run exited before
registry/Skyrim logs and left only `winedevice.exe` for bounded systemd
stop-timeout collection. The evidence-A runtime root is
`runtime/private/large-ref-merge-20260824T203645Z-1611567`; no census artifact
exists. Post-run checks found no project process or transient unit. Fixture B
was not run because A never produced decisive evidence. No live PID/starttime/
UID/cgroup/mapping identity is claimed. The later lead-controlled A run
`captures/private/evidence-a-root-rendezvous-20260824-lead1` exited before
registry/Skyrim/capture artifacts; runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended after one
bounded SIGABRT/SIGKILL `winedevice.exe` collection, with an absent/empty final
unit and no survivor. Together with final12 and the first post-repair A
attempt, this is the third consecutive post-repair setup/lifecycle failure.
Retries are stopped; Fixture B was not run because A never produced decisive
evidence. Map coherence, allocator lifetime, Windows/Linux PID equivalence,
freezer applicability, and all graph behavior remain **Unknown**.

## Historical superseded synthetic multi-range RNAM graph snapshot

> Superseded by the dynamic root-first/raw-replay report below; retained as
> historical pre-redesign evidence.

## 2026-08-24 - Confirmed dynamic graph snapshot, raw replay, and final17 attestation

The current schema-2 source performs root-first remote pointer discovery,
retains exact bytes in private `graph-snapshot.bin`, and publishes a mandatory
attested `graph-harness.json`; no child-range manifest is accepted. Current
source identities are:

```text
tools/rnam_graph_snapshot.py 6fef7a148c20cc8b1b89aa8af100c27b7d991eef93adb8b242865053b00ff335 (1575 lines)
tests/test_rnam_graph_snapshot.py 65fc50d067f7823db488143ba306ddce62652d2b01c6a94c03e92d2e3da8d796 (770 lines)
tools/rnam_freeze_snapshot.py 1b61283557bcf14fed1905c4d614e7e14de2064831d90a47b3c80254fa204fd1
scripts/rnam-graph-thaw-recovery.py fc71a4e9fcdb19adc7dd720319cec8e67ac5acf8918dc7331a46893a80e305c3
scripts/rnam-freeze-thaw-recovery.py fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea
```

Focused graph+sentinel validation is 41/41 (19 graph tests plus 22
schema-1 transport tests); full discovery is 260 collected, 259 passed, one
opt-in skipped. `compileall`, `py_compile`, `bash -n`, semantic validator
checks, lifecycle shell suites, and `git diff --check` passed.

Fresh harmless final17 roots for this source identity are:

```text
success order-A: captures/private/rnam-graph-final17-a-H5XVsf
  graph-harness.json sha256 af15b31feceb1001a97d4bd752afea8e14b18f19a21da5fdc11b6ed341999096
  graph-accepted.json sha256 5d4dc3241dec1b94bc80ca5d17bc64edc721efd1663333212b7c5223e1ff8049
  graph-artifact.json sha256 33d3dea5338a1081f8874d632468cb961a30357de2c40fdbb9660aa4065bb532
  graph-snapshot.bin sha256 c5ebb2ed8f4c4fa408eded77da05c0b2bc57cf1266fde7c334da87afa8b2801a size 716 mode 0600
  graph-semantic.jsonl sha256 04113befe821a9356c13862cf3b0181bf83822976e9d38a56603814a1cab1c29
  canonical-content sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
  iteration sha256 dd110bba4a7ce54662b00ce67a66449571eb9ecf75901d75349ba6c123715521
success order-B: captures/private/rnam-graph-final17-b-tsaFNz
  graph-harness.json sha256 9788ed2e599036e69948e8b5b2c2f24bfe04c6e63e06af7300a09f631cfdd17c
  graph-accepted.json sha256 1f8f96581ca4ac57ef0b5e20f7e4a95f2b7f0cac6796f3f31dcda4b847460b42
  graph-artifact.json sha256 ef1c4ad9969bedb3494fb9e952914f50bfadc7d0104044ec2f78b7e38b479ccb
  graph-snapshot.bin sha256 dfc6e9f1ceec7a3d43b8ba6545a974983264c3e3c8988c1a47db82725935710c size 716 mode 0600
  graph-semantic.jsonl sha256 e6af67cfb543e0c3c898bfc3c18097d9ac510fbcbaf6617b2b47d01485632120
  canonical-content sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
  iteration sha256 6938d9a4713fa5f059df3ac06796b80078077934a2f3b68574c9055a38c56ea5
declared failure: captures/private/rnam-graph-final17-failure-sgSPsF (helper status 1, thaw/recovery status 0)
  graph-harness.json sha256 a033ee37c5ee69e6910004ca296e739e8f1c37ee8742e42f03e546d19197161b
  graph-recovery.json sha256 c41072604ed86344f25dd6947075a75cf649696e470ea04359836cf735e61876
forced termination: captures/private/rnam-graph-final17-forced-bUsqBh (manager recovery confirmed)
  graph-harness.json sha256 d078650d1969a3a82fc98c676cb098864f6de25dda16c07c3782237de1ed3c0f
  graph-recovery.json sha256 66dabb0be64b0e49ae061d5464a651c7047530af4e2c16a26b8bb930ebd50e3a
pre-frozen: captures/private/rnam-graph-final17-prefrozen-RBsOrp (refusal preserved freeze until harness cleanup)
  graph-harness.json sha256 fa507f886a82a3d3bfa50fc23e49c193c61ef39ccf540afe01d47d87e5fcafe3
  graph-recovery.json sha256 b3f75e157d1c741fa94359c43246d93cd0b8e07be68bb21dd8d88d826d394b78

Both success raw files replayed through `read_graph_artifact` and both
semantic files passed the existing summarizer. Their canonical-content hash is
equal while raw iterator hashes differ. Every final17 harness report binds
the nested result/recovery/accepted evidence (or explicit refusal), exact
`not-found/inactive/dead` unit states, empty membership, and zero cleanup
errors. No graph unit remains. Earlier final12, final13, final14, final15,
and final16 roots are historical/superseded by final17.

The final17 live matrix was run after the report/recovery test edits. It used
only the project-owned harmless fixture; no Skyrim/Wine/Gamescope process,
modlist, or proprietary data was accessed.

<!-- Historical final12 records retained below for provenance. -->

success order-A (historical final12): captures/private/rnam-graph-final12-a-fB9yAW
  graph-accepted.json sha256 2ebadcfb709ebbc54fd955ab362becc142bbb942a928ced1f1394d7071d8563c
  graph-artifact.json sha256 cdfba544a8b3e075411ccddc11b9a15ffb562e89f3359c88b2a7e45ff1fc6f51
  graph-snapshot.bin sha256 a453808270cdc03de4cc506fd0cac7a076c411caf84320dc32bb1e7e36c96842 size 716 mode 0600
  graph-semantic.jsonl sha256 04113befe821a9356c13862cf3b0181bf83822976e9d38a56603814a1cab1c29
  canonical sha256 165f52d1bd99aae73459c1f2d725d6b54666dac8857e5da4e95dc4bf88ff511c
  canonical-content sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
  iteration sha256 dd110bba4a7ce54662b00ce67a66449571eb9ecf75901d75349ba6c123715521
success order-B (historical final12): captures/private/rnam-graph-final12-b-Nq93vy
  graph-accepted.json sha256 08b4c0160eaf5f888337403b311c75a896d3dc81ebd360ae39d827a9186a38e2
  graph-artifact.json sha256 ae93b9e61422718c31b48e74b82a0d69f90ac2cb416d03ff4c14a3be54f4a6ff
  graph-snapshot.bin sha256 054c34cc675e025aa448e9bd1bc7a8817b3759cce086bad825ff5c49e6a69963 size 716 mode 0600
  graph-semantic.jsonl sha256 e6af67cfb543e0c3c898bfc3c18097d9ac510fbcbaf6617b2b47d01485632120
  canonical sha256 08570ee90c6334452f5fc023f4de1810e6583d4096540de1565ae0b28f6a089d
  canonical-content sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
  iteration sha256 6938d9a4713fa5f059df3ac06796b80078077934a2f3b68574c9055a38c56ea5
declared failure (historical final12): captures/private/rnam-graph-final12-failure-02Zgwo (helper status 1, thaw/recovery status 0)
forced termination (historical final12): captures/private/rnam-graph-final12-forced-j05MJf (manager recovery confirmed, thaw 0/0/1)
pre-frozen (historical final12): captures/private/rnam-graph-final12-prefrozen-2h8ENw (refused and preserved freeze until harness cleanup)
```

Both success rendezvous files contain no `sections` or `sentinel_address`
field. Both semantic files validate through the existing summarizer; their
content-only canonical SHA-256 is
`7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a`, while
raw iteration hashes differ. Every final root reports both transient units
`not-found/inactive/dead` with empty membership. No tracked private files or
project fixture processes remain.

> The historical pre-redesign source hashes, test totals, and `final3-*` roots
> in the following body are superseded and are not evidence for this source.

The separate schema-2 graph diagnostic added no native/package target. It uses
the pinned CommonLib layout evidence recorded in `docs/SOURCES.md` and leaves
the production map gate unchanged.

### Historical pre-redesign graph checkpoint (superseded)

Working-tree source identities for this graph checkpoint are:
`tools/rnam_graph_snapshot.py` SHA-256
`13f83833fd41b592a8d05a93e6ef33d8f35e9efce1fda1df12b7e0af42622065`,
`scripts/run-rnam-graph-snapshot.sh` SHA-256
`14dc42bae16bdbc5a518e4e22c2135debd35626b52b8f15e3050babfa4a83545`,
`scripts/rnam-freeze-thaw-recovery.py` SHA-256
`a0235b145cb77662d74bdf4a97fdd829a3ee50a99ac5f5e33e1479d99b863175`, and
`tests/test_rnam_graph_snapshot.py` SHA-256
`6ad8d67aa73068134036e8e2e30f0eb939b0e10d293052b7abecbdd161377dbf`.

```text
python3 -m unittest tests.test_rnam_graph_snapshot -v  # Ran 10 tests, OK
python3 -m unittest tests.test_rnam_graph_snapshot tests.test_rnam_freeze_snapshot -q  # Ran 32 tests, OK
python3 -m unittest discover -s tests -p 'test_*.py' -q  # Ran 251 tests: 250 passed, 1 opt-in skip
python3 -m compileall -q tools tests scripts  # passed
python3 -m py_compile tools/rnam_graph_snapshot.py scripts/rnam-freeze-thaw-recovery.py tests/test_rnam_graph_snapshot.py  # passed
bash -n scripts/run-rnam-graph-snapshot.sh  # passed
python3 tools/summarize_large_ref_runtime_capture.py validate captures/private/rnam-graph-final3-success-a-UzIrMV/graph-semantic.jsonl  # passed
python3 tools/summarize_large_ref_runtime_capture.py validate captures/private/rnam-graph-final3-success-b-kUkqox/graph-semantic.jsonl  # passed
bash tests/test_observer_process_lifecycle.sh  # passed
bash tests/test_observer_prefix_cleanup.sh  # passed
bash tests/test_oracle_ownership_cleanup.sh  # passed
bash tests/test_oracle_collision_modes.sh  # passed
git diff --check  # passed
```

Fresh harmless live schema-2 runs used unique ignored `captures/private/` roots:
success order-A and order-B, declared failure, forced reader termination, and
pre-frozen refusal all returned 0 at the harness boundary. Armed runs emitted
exclusive graph artifact/semantic/accepted records, thawed/recovered to
`freeze=0,frozen=0,populated=1`, and collected both transient units; the
pre-frozen run preserved its pre-existing freeze until harness cleanup. The
semantic records were accepted by the existing runtime-map validator and had
equal content-only canonical hashes (`7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a`)
with distinct raw iteration hashes. These are diagnostic
live-host transport checks, not Skyrim/Wine or engine evidence.

Current retained private success roots are
`captures/private/rnam-graph-final3-success-a-UzIrMV` (accepted SHA-256
`33dcc46eb73d2cd856d9cfdac7f48438bd7b60d09717b05eb90bec720163ade2`) and
`captures/private/rnam-graph-final3-success-b-kUkqox` (accepted SHA-256
`1a9f92f2bdb8fc7102d488bac514457993c50663ca9265a2a7471fb75bee9cf2`). Their
content-only canonical SHA-256 is
`7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a`; the
declared-failure, forced-termination, and pre-frozen roots and receipt hashes
are listed in `docs/RESEARCH_LOG.md`.

## 2026-08-24 - Confirmed repaired harmless RNAM freeze/read/thaw transport

This milestone added no native/package target and therefore did not rebuild
the Skyrim DLL. Focused validation ran on systemd `259 (259.8-1.fc44)` and
kernel `7.2.0-ogc4.1.fc44.x86_64` with `cgroup2fs`.

Working-tree source identities for this uncommitted repair are:
`tools/rnam_freeze_snapshot.py` SHA-256
`92ed4abd5ac989b5374952e4363bb8fe6add7a4dde2321e562bdbfb9dac670fb`,
`scripts/rnam-freeze-thaw-recovery.py`
`fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea`,
`scripts/run-rnam-freeze-snapshot.sh`
`3c133abf23398f942fe1c50ad57b88af4ce64e83242683a6574d1e3a48a8cfcd`, and
`tests/test_rnam_freeze_snapshot.py`
`817fbe51fe84ec03e92ece6d8d659c3f1c3f603bceff3bd8e0f5a7b65b3e117d`.

```text
python3 -m unittest tests.test_rnam_freeze_snapshot -v  # Ran 22 tests, OK
python3 -m unittest discover -s tests -p 'test_*.py' -q  # Ran 241 tests: 240 passed, 1 opt-in skip
python3 -m compileall -q tools tests  # passed
bash -n scripts/run-rnam-freeze-snapshot.sh  # passed
python3 -m py_compile tools/rnam_freeze_snapshot.py scripts/rnam-freeze-thaw-recovery.py tests/test_rnam_freeze_snapshot.py  # passed
git diff --check  # passed
bash tests/test_observer_process_lifecycle.sh  # passed
bash tests/test_observer_prefix_cleanup.sh  # passed
bash tests/test_oracle_ownership_cleanup.sh  # passed
bash tests/test_oracle_collision_modes.sh  # passed
bash scripts/run-rnam-freeze-snapshot.sh success /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-success-65U6Dh  # exit 0
bash scripts/run-rnam-freeze-snapshot.sh fail-after-freeze /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-declared-failure-TipTPI  # exit 0, expected helper status=1
bash scripts/run-rnam-freeze-snapshot.sh forced-termination /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-forced-kill-rRhF5R  # exit 0
bash scripts/run-rnam-freeze-snapshot.sh pre-frozen /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-pre-frozen-cHNY17  # exit 0, expected refusal
```

Decisive success evidence was target
`ogc-rnam-freeze-target-20260824T165625Z-419738.service`, reader
`ogc-rnam-freeze-reader-20260824T165625Z-419739.service`, PID/starttime
`1419744/17183999`, cgroup device/inode `30/97978`, one target member,
freeze/thaw state `1/1/1` then `0/0/1`, and 49-byte snapshot device/inode/size
`54/49946360/49`, SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`.
The retained lease was device/inode/size `54/49946359/1226`, SHA-256
`8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290`. The
declared error helper thaw was `0/0/1`, with retained lease
`54/49946369/1226`, SHA-256
`32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6`.
The forced reader was SIGKILLed after freeze and actual manager recovery
reported `confirmed`, status 0, retained lease `54/49946377/1226`, SHA-256
`e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718`, and
thaw `0/0/1`; pre-frozen refusal reported no lease and recovery
`lease-missing`. Every root includes `harness.json` and proved both units
`not-found/inactive/dead` with empty cgroups. No proprietary file, runtime
capture, or private game asset was added to tracking; fixture roots are
ignored under `captures/private/`. The lexical-alias setup root
`rnam-freeze-final3-success-WN2Dqi` is retained failed/debug evidence; all
`final3-*`, `final2-*`, `final-*`, and `rnam-freeze-repaired-*` roots remain
historical/superseded/non-evidence.

## 2026-08-24 - Confirmed base-master-aware Fixture A/B admission

Exactly one A command and, only after exact A success, exactly one B command
were run. Both returned exit 0 and produced one validator-accepted blocked
admission event. No rebuild was needed; the reviewed artifacts remained:
DLL SHA-256 `888151abeed8bf8c8ed54059ce5810b7fffdbb52fc0c3745ff0eb3d1dab06ac4`
(1,374,720 bytes), ZIP SHA-256
`abfded36e21405ef33b66281c4d754f39a05f162e9ce50b43534cdc6e02bb717`
(471,141 bytes).

The reviewed implementation/runtime package used for both captures is commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01 a  # exit 0
bash scripts/run-oracle-large-ref-merge-isolated.sh captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01 b  # exit 0
python3 tools/validate_large_ref_admission.py captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01/GrassOracle.log --expected-exe-sha256 c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 --expected-address-library-sha256 c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 --expected-target-input-sha256 0b76a2079d4b952f0062840c936a8c00919d5badfaac15416e3a95d2330ad42c --expected-case fixture-order-a --expected-worldspace 05000800  # passed
python3 tools/validate_large_ref_admission.py captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01/GrassOracle.log --expected-exe-sha256 c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9 --expected-address-library-sha256 c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452 --expected-target-input-sha256 19340ef2408f1b5bcc12fe5ea1edd09ae61ff0db1339f6bdca41e9f268a9c8bc --expected-case fixture-order-b --expected-worldspace 05000800  # passed
```

A's event had the exact A order, WRLD, and cells `06000A08`, `07000A09`,
`07000A0A`; B's event had the exact B order, WRLD, and cells `07000A08`,
`06000A09`, `06000A0A`. Both native gates accepted zero light plugins. Each
capture contained no map payload or ready/forbidden event. A's unit
`ogc-large-ref-merge-20260824T145755Z-1358459-22023.service` was inactive/dead,
`Result=success`, empty cgroup, 16.203 seconds wall, 13.473 seconds CPU, 1.4G
peak; root `runtime/private/large-ref-merge-20260824T145755Z-1358467` was
device 54/inode 49936548. B's unit
`ogc-large-ref-merge-20260824T145912Z-1360488-9462.service` had the same final
state, 16.304 seconds wall, 13.518 seconds CPU, 1.4G peak; root
`runtime/private/large-ref-merge-20260824T145912Z-1360496` was device 54/inode
49940885. No project-owned survivor remained. This confirms runtime order/FormID
identity only; synchronized RNAM/map, merge/attachment, collision, CGID,
generation, accuracy, and throughput remain unproven.

## 2026-08-24 - Fixture A/B case-binding hardening

This follow-up changed native runtime source, so the package was rebuilt with
the repository build wrapper (four parallel jobs). No Skyrim process or live
Fixture A/B run was started. The runner and native case/WRLD behavior were
covered synthetically; the exact runtime order remains unproven.

```text
python3 -m unittest tests.test_large_ref_admission tests.test_large_ref_refusal tests.test_large_ref_runtime_capture -q  # 51/51 passed
python3 -m unittest discover -s tests -p 'test_*.py' -q                  # 219 collected, 218 passed, 1 opt-in skip
bash -n scripts/run-oracle-large-ref-merge-isolated.sh                  # passed
python3 -m compileall -q tools tests                                    # passed
git diff --check                                                         # passed
cmake --build build/offline --parallel 4 && ctest --test-dir build/offline --output-on-failure --parallel 4              # 30/30
cmake --build build/offline-lz4 --parallel 4 && ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4    # 30/30
cmake --build build/offline-debug --parallel 4 && ctest --test-dir build/offline-debug --output-on-failure --parallel 4 # 30/30
./scripts/build-container.sh  # passed
```

`build/GrassOracle.dll` is 1,374,720 bytes with SHA-256
`888151abeed8bf8c8ed54059ce5810b7fffdbb52fc0c3745ff0eb3d1dab06ac4`;
`dist/GrassOracle-0.3.67.zip` is 471,141 bytes with SHA-256
`abfded36e21405ef33b66281c4d754f39a05f162e9ce50b43534cdc6e02bb717`.

## 2026-08-24 - Fixture A load-order refusal

Exactly one separately approved Fixture A command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB
peak). The runner accepted exactly one structured refusal for
`fixture-order-a`, WRLD `02000800`, reason `full-plugin-count-mismatch`,
expected 5 full plugins, observed 8. No admission, map, ready, or forbidden
event was accepted. The private capture remains preserved.

The exact unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
(`not-found/inactive/dead`, `Result=success`, empty `ControlGroup`). The
retained root `runtime/private/large-ref-merge-20260824T141648Z-1319652`
matched device 54/inode 49929013 and remains intact; no project-owned runtime
process survived. This is a fixture load-order refusal only. At this
historical pre-live checkpoint, Fixture B was not run and no
CELL/RNAM/map/merge/attachment/generation or throughput conclusion followed;
the next step was a separately reviewed diagnosis of the eight-plugin fixture
load order. The later approved A/B admissions are recorded at the top of this
report and supersede that pending boundary for bounded admission identity.

## 2026-08-24 - Base-master-aware Fixture A/B contract repair

This was a static/synthetic milestone; no Skyrim process, normal Steam/Proton
profile, modlist, or live Fixture A/B run was started. The retained failed-A
refusal remains **Confirmed** evidence of the old five-versus-eight mismatch.
At that pre-live checkpoint, the repaired contract was **Inference/Hypothesis**
pending runtime admission:
five canonical full masters, `MergeMaster.esm`, then A/B sibling order; eight
full plugins, zero lights, WRLD `05000800`; A cells `06000A08`, `07000A09`,
`07000A0A`; B cells `07000A08`, `06000A09`, `06000A0A`.

Validation commands and results:

```text
python3 -m unittest tests.test_large_ref_admission tests.test_large_ref_refusal tests.test_large_ref_runtime_capture -v  # 49/49 passed
python3 -m unittest discover -s tests -p 'test_*.py' -q                    # 217 collected, 216 passed, 1 opt-in skip
build/offline/offline_large_reference_fixture_parser_tests FIXTURE a      # passed
build/offline/offline_large_reference_fixture_parser_tests FIXTURE b      # passed
cmake --build build/offline --parallel 4 && ctest --test-dir build/offline --output-on-failure --parallel 4          # 30/30
cmake --build build/offline-lz4 --parallel 4 && ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4 # 30/30
cmake --build build/offline-debug --parallel 4 && ctest --test-dir build/offline-debug --output-on-failure --parallel 4 # 30/30
bash -n scripts/run-oracle-large-ref-merge-isolated.sh                         # passed
python3 -m compileall -q tools tests                                             # passed
git diff --check                                                                  # passed
python3 tests/test_observer_prefix_process_scan.py                                # 15/15 passed
bash tests/test_observer_process_lifecycle.sh                                     # passed
bash tests/test_observer_prefix_cleanup.sh                                        # passed
bash tests/test_oracle_ownership_cleanup.sh                                       # passed
bash tests/test_oracle_collision_modes.sh                                         # passed
./scripts/build-container.sh                                                      # passed, four-job package build
```

Rebuilt artifacts: `build/GrassOracle.dll` is 1,374,720 bytes with SHA-256
`63544acf0dba43b4c6dfc058b2067f93e9aac1bedaa5dddd555a432529525927`;
`dist/GrassOracle-0.3.67.zip` is 470,974 bytes with SHA-256
`cd9c5d19eebeb409b104f1d3e64e9cd93c06551682545802b029664ff58bb6c8`.
The package contains only `SKSE/Plugins/GrassOracle.dll`; no proprietary
asset or Address Library database was added to tracking.

## 2026-08-24 - Confirmed stock admission and retained cleanup

Exactly one separately approved command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0; tool wall time was 16.133 seconds. The transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. Its private,
ignored capture contains exactly one validator-accepted schema-1 admission:
`status=blocked`, `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the canonical five-plugin order at indices 0–4. No forbidden
map/ready event was accepted.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` remains intentionally
retained after exact cleanup/retention finalization; read-only identity matched
device 54/inode 49924587. The unit was `not-found/inactive/dead`,
`Result=success`, with an empty `ControlGroup`, and no project-owned runtime
process survived. This is admission and cleanup/retention transport evidence
only; it does not establish map/RNAM/merge/attachment/grass behavior or
compiler throughput. At that earlier stock-only checkpoint, Fixture A/B
remained separately gated and was not run; the later A/B evidence at the top of
this report supersedes that pending boundary for bounded admission identity.

## 2026-08-24 - Descriptor-bound runtime-root retention repair

The one authorized dummy attempt used unit
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` and returned status
1 after approximately 2.45 seconds at
`root-removal/root-removal-command/remove-command-failed`. Read-only checks
proved the transient unit collected (`not-found/inactive/dead`, empty cgroup)
and no matching process remained; the preserved root is
`/tmp/ogc-scope-probe-tjuc6zoq`. The exact suppressed removal-command cause is
**Unknown**; no retry was made at that earlier failed checkpoint. A later
separately approved harmless retained-root probe is recorded below.

`observer-process-lifecycle.sh:1154-1237` now invokes
`observer_finalize_runtime_root_retained` after the existing exact zero-process
proof. The boundary validates scope, real root and held FD/device/inode
identity, reports the canonical retained root, and performs no filesystem
mutation. Automatic garbage collection is a separate unsupported
parent-owned boundary. No C++/package source changed, so no package rebuild
was performed.

Final non-runtime results: cleanup-evidence 13/13; combined focused 106 tests
(105 passed, one opt-in skip); full Python discovery 216 tests (215 passed, one
opt-in skip). `python3 tests/test_observer_prefix_process_scan.py`, lifecycle
and prefix-cleanup shell suites, compileall, affected `bash -n`, and
`git diff --check` passed.

The parent generates the exact transient unit before launch and uses that
value for systemd invocation, exclusive publication, timeout cleanup, and the
retained validation marker. A valid-but-wrong unit name cannot redirect proof.

The one approved harmless retained-root probe then passed first try under
`ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service` (status 0;
unittest 2.468 seconds; tool 2.396 seconds). It produced the exact complete
diagnostic and retained marker, and read-only checks confirmed
`not-found/inactive/dead`, `Result=success`, empty cgroup, and no surviving
scoped process. Root `/tmp/ogc-scope-probe-iuzfg5yc` remains intentionally
retained. This is cleanup/collection/retention transport evidence only, not
Proton, Skyrim, stock, or map evidence.

## 2026-08-24 - Bounded capture-helper refusal protocol

One controlled dummy scope run used unit
`ogc-large-ref-merge-20260824T115250Z-1192414-4718.service` and returned
status 1 after approximately 2.189 seconds. The closed stage was
`cleanup-prefix-scan/scan-failed`; authenticated detail was `status=2`,
`descriptor-bound scanner capture failed`. The unit was collected, no matching
process remained, and `/tmp/ogc-scope-probe-ft927p9y` remains preserved. A
safe anonymous-open check confirmed regular `O_TMPFILE`/`nlink=0` support on
the earlier preserved filesystem; the exact helper failure remains Unknown.

The helper refusal protocol is bounded canonical ASCII/backslash-escaped hex
with exact framing, byte-count/cap, and allowed-byte validation in lifecycle;
malformed, extra-record, or oversize records remain generic fail-closed
errors. No package rebuild was needed because this was Python, shell, test,
and documentation-only work. No additional helper-diagnostic probe was run
for that historical repair checkpoint; the later retained-root probe is
recorded in the latest section above.
Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
passed, one opt-in skip), 110 combined focused tests (109 passed, one opt-in
skip), and 208 full Python tests (207 passed, one opt-in skip).

## 2026-08-24 - Authenticated scoped capture-helper membership

One controlled dummy scope run used unit
`ogc-large-ref-merge-20260824T112433Z-1169017-28712.service` and returned
status 1 after approximately 2.210 seconds. The closed stage was
`runner-cleanup/cleanup-prefix-scan/scan-failed`; authenticated detail was
`status=3`, `observer prefix scan refused: /proc/1169127/environ has no scoped
prefix identity`. The unit was collected, no matching process remained, and
`/tmp/ogc-scope-probe-4bk4b8h7` remains preserved. The capture-helper
attribution is an Inference; the prior 2.176-second scanner cause remains
Unknown. No additional membership-diagnostic probe was run for that historical
repair checkpoint.

The repaired scoped scanner authenticates the capture helper's UID,
starttime, held-cgroup membership, and direct runner parent before excluding
it; the scanner also proves it is the helper's direct child, preventing a
cgroup sibling from forging the chain. Verify/signal/unscoped paths cannot
  accept helper trust, and unrelated environment-less cgroup members still veto
  cleanup. The counts in this historical membership entry predate the
  coprocess framing repair; current counts are recorded in the latest section
  above. No package rebuild was needed.

## 2026-08-24 - Dummy scope harness runtime-directory capability repair

One controlled dummy scope run used unit
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` and returned
status 1 after 2.156 seconds. The closed stage was
`runner-cleanup/cleanup-prefix-scan/scan-failed`; authenticated detail was
`status=2`, `descriptor-bound runtime directory identity is missing`. The
unit was collected, no matching process remained, and
`/tmp/ogc-scope-probe-vexk6tce` remains preserved. This confirmed an omitted
runtime-directory capability in the pre-repair opt-in harness; no additional
probe was run for that historical repair checkpoint. No package rebuild was needed because only the
test harness, shell/Python tests, and documentation changed.

The repaired harness opens/identity-attests and registers the dummy runtime
directory after setup, retains cgroup/runtime descriptors in the parent and
trusted capture path, and closes both in the external child; scanner children
still receive only cgroup. Counts below are refreshed by the final static
validation.

## 2026-08-24 - Descriptor-bound scanner capture repair

Shell/Python-only repair: `tools/capture_observer_prefix_scan.py:1-476`
creates anonymous `O_TMPFILE` scanner captures relative to the held runtime
directory FD, while `scripts/observer-process-lifecycle.sh:190-360` refuses
to scan without that identity. Scoped scanner children receive only the
authenticated cgroup FD; unscoped children receive none. The admission and
collision runners export the held runtime FD/device/inode. Final static
validation collected 107 focused tests (106 passed, one opt-in skip) and 205
tests in full discovery (204 passed, one opt-in skip); compileall, shell syntax,
shell suites, and diff-check passed. No package rebuild is required because no
compiled/package source changed and no additional runtime/probe was launched
during this pre-probe repair.

## 2026-08-24 - Scope-probe diagnostic-loss evidence and harness repair

Exactly one harmless opt-in probe ran at 2026-08-24 04:00:46 CDT under unit
`ogc-large-ref-merge-20260824T090046Z-1086123-10274.service`; it returned
status 1 in 2.177 seconds with empty unittest stderr. Journal output recorded
start/started/main-exited-status-1/failed. The unit was collected and no
matching process or temporary artifact remained. The failure stage is
**Unknown** because the pre-repair test asserted status before reading its
diagnostic and `TemporaryDirectory` cleanup erased that file. No runtime
cleanup success claim follows.

The opt-in test now emits a bounded early inner-service diagnostic and parses
it before asserting subprocess status. Only the inner service owns the EXIT
trap; outer bootstrap cannot overwrite it. Missing output retains the original
status/stderr and remains an Unknown outer-bootstrap-versus-inner-writer
boundary. Parent reads are bounded no-follow regular-file reads with identity
reattestation. The test-only timeout path publishes an allowlisted unit,
applies RuntimeMaxSec below the parent deadline, and stops/polls that exact
unit before any successful cleanup. This is shell/Python-only; no package
rebuild is required. At that earlier repair checkpoint the real probe had not
yet been rerun; the later approved retained-root result is recorded above.

The test-only timeout proof accepts `is-active` rc=4 only after a successful
exact state query proves `LoadState=not-found` (plus a separate exact
load-state query); delayed collection is boundedly polled, and generic query
or manager errors fail closed. The direct `systemd-run` client is reaped with
bounded communicate/terminate/kill steps after the exact-unit proof attempt.

A later approved opt-in invocation failed before any launch in 0.001 seconds:
the harness passed unsupported `capture_output` to `subprocess.Popen`. No
Popen child, transient unit, or process existed in read-only postchecks. Its
preserved `/tmp/ogc-scope-probe-zcsv2frg` root contains only prelaunch harness
artifacts and remains intentionally retained. This is not runtime or cleanup
evidence. The call now uses explicit `stdout=PIPE`/`stderr=PIPE` kwargs and a
mocked regression; the corrected opt-in harness was subsequently run under
separate approval, with the retained-root result recorded above.

A separate approved dummy experiment subsequently reached the cleanup stage
once: unit `ogc-large-ref-merge-20260824T095316Z-1121275-8032.service` returned
status 1 after 2.176 seconds with the exact closed event
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Read-only checks proved the
unit collected and no matching process remained; `/tmp/ogc-scope-probe-e70zeezu`
remains preserved with its diagnostics. The scanner's precise cause remains
Unknown. This is harness cleanup evidence only, not map/runtime evidence.

## 2026-08-24 - Cleanup ordering and FD capability repair

Shell/Python-only repairs added tracked-child zombie reaping before scans,
validated external close lists, exact stage/reason pairs, and diagnostic-only
probe instrumentation. No C++ or packaged source changed, so no DLL/package
rebuild was performed. The existing 0.3.67 artifact hashes remain applicable
to the prior packaged source. That pre-coprocess focused cleanup/scoped/
admission/refusal/runtime run collected 109 tests (108 passed, one opt-in
skip); current post-repair counts are recorded in the latest section, and
compileall, tracked shell syntax, and diff-check passed.
Lifecycle, ownership, collision, and prefix-cleanup shell suites passed. The
prefix-cleanup suite uses a bounded synthetic `/proc` view for its owned test
processes, so unrelated host `/proc` metadata cannot affect that deterministic
test. The redesigned real probe was intentionally not executed at that
historical checkpoint; the later approved retained-root probe is recorded in
the latest section.

## 2026-08-24 - 0.3.67 cleanup-stage evidence checkpoint

The shell/Python lifecycle checkpoint added closed cleanup/runtime-retain stage
telemetry and descriptor-bound `CleanupFailure.json` evidence. No C++ or
packaged input changed, so no DLL/package rebuild was performed and the
existing 0.3.67 artifact hashes below remain applicable to the prior packaged
source. Focused cleanup-evidence tests passed 5/5; full Python discovery passed
172 tests (171 passed, one opt-in skip); compileall, affected shell syntax, and
`git diff --check` passed. The legacy global prefix-cleanup shell test remains
host-blocked by an unrelated unreadable `/proc` environment entry and fails
closed without signaling.

One authorized harmless transient-cgroup dummy-child probe was run once. It
returned status 1 without a captured stderr diagnostic, so it is inconclusive
and does not establish exact cleanup/runtime-retain success. No Proton/Skyrim
runtime, fixture, modlist, preserved-root removal, or unrelated process action
occurred.

## 2026-08-24 - 0.3.67 canonical stock-master contract

Version 0.3.67 retains schema 20. The stock runtime/validator/Plugins.txt
contract now requires `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`,
`HearthFires.esm`, and `Dragonborn.esm` at indices 0–4, with zero light mods.
Fixture A/B remains unchanged; only fixture cases recompute sibling indices.
The prior count-five refusal is Confirmed. The exact name/order mapping was
Inference/Hypothesis during this implementation pass and was later confirmed
by the controlled runs recorded below. No runtime was launched during the
implementation pass itself.

An earlier subsequently approved stock command was run:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-fivebase01 stock`. It
returned status 1 after 16 seconds. The preserved capture contains exactly one
validator-accepted blocked admission record with the five canonical plugins,
runtime `1.6.1170.0`, case `stock-solitude`, WRLD `00037EDF`, and no map/ready
event. `admission.jsonl` SHA-256 is
`a2a5e8d4a98b40abdeae2c529cdf66461d680a85d6e9324302de1f48bfa0ec75`;
`Summary.json` SHA-256 is
`7d65048b213f0b18fbae54b5d1b4fada0909b0206d1579d9fded10287972b3cf`.
The runtime root
`runtime/private/large-ref-merge-20260824T075628Z-1061771` remains preserved
because cleanup did not prove zero exact-prefix ownership. Registry setup
produced an exact installed-path row (diagnostic SHA-256
`ceb204d3d4a6d43ba2546785522de5cb81d44467a8ef1b06ca9590af8e76d301`). This
is historical admission and five-plugin order evidence only; map semantics and
cleanup success are not claimed. No fixtures or modlists were accessed.

A later separately approved stock command was run:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-retain01 stock`. It
returned exit 0 in 16.133 seconds and produced exactly one validator-accepted
blocked admission with `reason=map-stability-unproven`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the canonical five-plugin order. The transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` was collected
(`not-found/inactive/dead`, empty cgroup, `Result=success`). The retained root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` matched device
54/inode 49924587. This confirms admission and exact cleanup/retention
transport only; the blocked event/empty `cells[]` is not map/RNAM/grass or
throughput evidence. At that earlier stock-only checkpoint, Fixture A/B
remained gated and was not run; the later A/B evidence at the top of this
report supersedes that pending boundary for bounded admission identity.

Validation after the five-master source changes:

- Focused admission/refusal/runtime-capture Python tests: 47/47 passed. The
  new coverage rejects wrong, missing, and swapped canonical DLC entries,
  behaviorally renders stock/A/B `Plugins.txt`, and proves fixture
  sibling-index logic is case-gated.
- Full Python discovery: 167 tests (166 passed, one opt-in skip).
- Offline Release, pinned-LZ4 Release, and Debug CTest matrices: 30/30 each.
- The capped Windows Release/package build used
  `CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
  `cmake --build /work/build --target package_mod --parallel 4`.
  `GrassOracle.dll` is 1,374,208 bytes, SHA-256
  `c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804`;
  `GrassOracle-0.3.67.zip` is 470,868 bytes, SHA-256
  `a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`.
- Tracked shell syntax, compileall, three focused lifecycle/ownership shell
  suites, and `git diff --check` passed. No runtime was launched and no
  private root/capture was removed.

## 2026-08-24 - 0.3.66 controlled stock refusal run

Exactly one approved command was run:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-refusal01 stock`.
It returned status 3 in 15 seconds. The runner and
`tools/validate_large_ref_refusal.py` accepted exactly one refusal event with
reason `full-plugin-count-mismatch`, expected full-plugin count 2 and observed
count 5. Runtime/case/worldspace identity was
`1.6.1170.0`/`stock-solitude`/`00037EDF`; no admission, map, ready, or
forbidden event appeared. `refusal.jsonl` and valid deterministic
`RefusalSummary.json` were preserved; successful `Summary.json` was absent.

The preserved runtime root is
`runtime/private/large-ref-merge-20260824T073553Z-1049714`; the capture and
raw diagnostics remain under ignored private paths. The bounded transient
service was collected and no project-owned runtime process remained in the
post-run audit. No fixture run, map traversal, or unrelated process action
occurred. This is refusal/plugin-count evidence only; the next safe step is a
separately approved load-order diagnosis.

## 2026-08-24 - 0.3.66 structured refusal diagnostic checkpoint

Version 0.3.66 retains schema 20. `src/LargeReferenceRuntimeCapture.cpp`
now emits the separate schema-1 `large-ref-merge-refusal` event for normal
validated kDataLoaded gate failures, with a closed reason and only
already-attested identities/details. The map-stability path remains the
existing blocked admission event; no live map traversal or cell attachment was
added. `tools/validate_large_ref_refusal.py` is a separate strict validator.

The runner classifies exactly one refusal apart from admission, writes
`refusal.jsonl` and deterministic valid non-success `RefusalSummary.json`
through held descriptors, re-attests both directory entries after summary
creation, preserves raw diagnostics, and exits status 3 without creating the
successful admission `Summary.json`. Mixed, duplicate, malformed, forbidden,
or invalid records fail closed. No Proton/Skyrim runtime was launched in this
implementation checkpoint; the earlier no-event stock attempt remains
launcher/plugin-start evidence and supplies no refusal reason.

Validation after source changes:

- Focused refusal/admission/runtime-capture Python tests: 45/45 passed,
  including summary JSON parsing, summary unlink/replacement attacks, and
  the exact one-nibble-per-digit worldspace-token parser contract.
- Pinned Windows container package build used
  `CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
  `cmake --build /work/build --target package_mod --parallel 4`.
- Fresh artifacts: `GrassOracle-0.3.66.zip` (470,762 bytes, SHA-256
  `17006c97b6a9e90e74d14448fbe45e0ed5641719f7944bae43255606835e63a1`) and
  `GrassOracle.dll` (1,373,696 bytes, SHA-256
  `a8544241d5f4833cd80ad31ac2433622cb18bce331078343b9b1054187cbe0d5`).
- The existing Windows `BUILD_TESTING=ON` cache was also invoked with the same
  four-job cap, but its imported test configuration failed before compiling
  tests because the container target lacked the C++ standard include path
  (`cstddef`); the Release plugin/package target above compiled and linked the
  changed C++ source successfully. No runtime was launched.
- A fresh pinned-toolchain `BUILD_TESTING=ON` configure in
  `/work/build-win-tests` then compiled all 34 Windows targets, including the
  strict hook/observer and owner-thread fixture test executables. Those PE
  test binaries were not executed on Linux; this is compile evidence only.

Full Python discovery completed with 165 tests (164 passed, one opt-in skip);
the focused refusal/admission/runtime-capture tests were 45/45. Offline
Release, pinned-LZ4 Release, and Debug CTest matrices each passed 30/30.
Tracked shell syntax, compileall, and `git diff --check` passed. Three focused
shell suites passed; the legacy global prefix-cleanup suite remained blocked
by an unrelated unreadable `/proc` environment entry and failed closed without
signaling. The separate
offline-vcpkg cache could not configure because its CMake cache points to an
expired temporary vcpkg path; no source claim is based on that failed cache.
No old 0.3.65 artifact hash is reused for this source change.

## 2026-08-24 - 0.3.65 WRLD RNAM admission-only checkpoint

Version 0.3.65 retains schema 20. The runtime mode now emits only the
structured `large-ref-merge-admission` event after exact target/load-order and
fixture-cell checks, with `status=blocked` and
`reason=map-stability-unproven`; it never traverses live maps. The runner polls
for exactly one validated event while the launcher remains active and then
uses bounded exact-prefix pidfd cleanup. Stock was the mandatory first smoke;
the preserved capture contained no admission event and showed only launcher
startup (`skse64_loader.log` through `launching`), so fixtures A/B were not
eligible. A polling error-propagation defect then obscured that result by
invoking the non-executable validator and reporting `Permission denied`.

The scoped launcher checkpoint now requires a unique transient user-systemd
unit before capture/runtime mutation or any Proton child. The pinned systemd
rejects `--scope --wait` together, so the runner uses the tested
`--service-type=exec --wait --collect` equivalent with
`KillMode=control-group`; the inner process validates the exact unified cgroup
under the current user's `app.slice` and holds its device/inode plus bounded
`cgroup.procs` descriptor. Scoped cleanup enumerates only that held PID set,
rechecks membership around exact identity/pidfd operations, and has no global
`/proc` fallback or numeric signaling. Prefix initialization and registry
helpers are finite tagged children. Synthetic tests passed. The one approved
harmless probe returned status 1; its failure stage remains Unknown because
the pre-repair test erased its diagnostic before assertion. No Skyrim/runtime
launch or preserved-root removal occurred.

Implementation references for this checkpoint are
`scripts/observer-cgroup-scope.sh:1-103`,
`scripts/observer-cgroup-scope.py:1-171`,
`scripts/observer-process-lifecycle.sh:1-1277`,
`scripts/observer-prefix-process-scan.py:1-843`, and
`tests/test_observer_cgroup_scope.py:1-2651`.

The post-review runner repair now holds the fresh capture, runtime-root, and
created-prefix directory descriptors, traverses each candidate log with
descriptor-relative `O_DIRECTORY|O_NOFOLLOW` opens, and writes normalized and
preserved outputs with held-descriptor `O_EXCL|O_NOFOLLOW` opens. Real spdlog
prefixes are decoded strictly, legacy map/ready events are rejected, and
extraction failure cannot invoke the validator. The admission file remains
open while the validator consumes that exact descriptor; its directory entry
is re-attested by device/inode before and after exclusive `Summary.json`
creation, so unlink/replace cannot become a false success.
Registry setup now uses a descriptor-created fixed ASCII
`query-installed-path.cmd` rather than an inline `cmd.exe` command; script and
output objects are both bounded, no-follow, and re-attested before the exact
decoded-row check.

Validation completed:

- Historical full Python discovery for this pre-probe repair: 204 passed, 1
  opt-in skipped (205 collected); the real transient cgroup probe had not yet
  been rerun after diagnostic repair. This includes the admission validator and
  adversarial duplicate/identity/order/map-content, descriptor, and
  symlink-boundary tests.
- Focused admission harness tests: 22/22, including Steam client-root
  propagation, registry write/query ordering, confined registry output,
- exact UTF-8/UTF-16 row parsing, fixed Windows-side redirection, and
  failure short-circuit behavior. Prefix scanner tests: 15/15, including
  external non-Wine partial identities and likely-Wine/runtime-cwd rejection.
  Scoped cgroup tests: 24 passed, 1 opt-in skipped (25 collected); at this
  pre-probe checkpoint the real transient bootstrap/validate/enable probe had
  not yet been rerun. It includes fake systemd
  re-exec/mismatch, real bootstrap/validate-and-hold
  collection, short-read accumulation, inherited-scope rejection,
  outside-cgroup unreadable exclusion, inside-cgroup
  missing/partial/foreign-UID identity,
  membership migration, timeout helper suppression, and unit/path policy. The
  host probe ran once under a transient user service; no game runtime launch
  was required for these focused harness tests.
- Offline Release, pinned-LZ4 Release, and Debug matrices: 30/30 CTests each.
- Focused lifecycle shell tests, `compileall`, tracked shell syntax, and
  `git diff --check`: lifecycle/ownership/mode suites passed. The legacy
  global real-`/proc` prefix-cleanup test is blocked on this host by an
  unrelated unreadable `/proc` environment entry and was not bypassed;
  scoped cgroup tests avoid global enumeration.
- The pinned Windows container build used
  `CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
  `cmake --build /work/build --target package_mod --parallel 4`. Final
  artifacts: `GrassOracle-0.3.65.zip` (468,590 bytes, SHA-256
  `21b9608edd1cb9f8b69ac298948cae8b1d44409c37720385ae9e17c62bf9f46f`) and
  `GrassOracle.dll` (1,368,064 bytes, SHA-256
  `ad863805fc18668ee135170e4981041cb36a6c746adcdda9c155f5bb9b13192b`).

The launcher-parity repair changed only shell/Python harness/tests and
documentation; the previously built DLL/package contents are unchanged, so
the above artifact hashes remain applicable. The Steam client root and
dedicated-prefix registry setup are source/test-proven; one fresh parity-gated
stock attempt exercised prefix initialization and failed closed in registry
setup before Gamescope/Skyrim launch.

The follow-on cleanup/attestation prerequisite changed only shell/Python and
documentation. Registry query output now uses fixed Windows-side redirection
to `C:\ogc-registry\installed-path-query.txt` inside the held dedicated
prefix; outer Proton stdout is not parsed. The scanner ignores only clearly
external non-Wine one-variable partial environments and continues to reject
likely-Wine, runtime-cwd, malformed, unreadable, duplicate, or in-scope
ambiguity. No runtime was launched for this change, and the existing artifact
hashes remain applicable.
The read-only scanner check against the preserved failed root returned status 3
on unrelated unreadable `/proc/3089/environ`; no process action or root removal
was performed. This is expected fail-closed behavior, while the external
partial-environment exemption is synthetic-test evidence only.

The approved effective stock smoke was run with
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-runtime-final stock` and
returned status 1. It was inconclusive launch/plugin-start evidence: the
preserved capture contains no `admission.jsonl`, `Summary.json`, or
`GrassOracle.log`, an empty `skse64.log`, and only
`skse64_loader.log` through `launching`. Exact-prefix cleanup refused
ambiguous process metadata, so the fresh root
`runtime/private/large-ref-merge-20260824T041442Z-956390` and private capture
remain preserved. No validated admission event was accepted and no fixture A/B
run was started. A prior polling defect had invoked the non-executable
validator and reported `Permission denied`, obscuring the primary no-event
result; the current runner invokes the validator through `python3` and
propagates extraction/validation failures. A single subsequent parity-gated
stock attempt used
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T044924Z-parity stock` and
returned status 1 during dedicated-prefix registry setup, before
Gamescope/Skyrim launch. Its bounded registry output contained only Proton
diagnostic text, not an accepted exact row; no admission, map, ready, or game
log event was produced. Exact-prefix cleanup refused ambiguous process
metadata (`/proc/954022/environ`), preserving
`runtime/private/large-ref-merge-20260824T044924Z-969631` and its capture.
This is a parity-harness failure and does not alter the earlier no-event
classification or establish Skyrim admission. No fixture A/B run was started.
Runtime map stability, merge/order, attachment, collision membership, and
generation stay Unknown and `largeReferenceMergeUnknown` remains blocking.
Unrelated user Faugus/Proton processes were observed and left untouched.

The one approved current stock attempt was then run exactly once with
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-approved01 stock`.
It returned status 1 in approximately 5.6 seconds. The fresh capture contains
only the empty `proton-logs/` directory; it has no `admission.jsonl`,
`Summary.json`, `GrassOracle.log`, `skse64.log`, or `gamescope.log`. The
preserved runtime root is
`runtime/private/large-ref-merge-20260824T061012Z-1010861`. Its only bounded
registry-query artifact is
`compatdata/pfx/drive_c/ogc-registry/installed-path-query.txt` (25 bytes,
SHA-256 `efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`)
decodes as `reg: Invalid system key.\r\n`. That direct Windows-side
diagnostic is **Confirmed**; the precise cmd/Wine parsing mechanism remains
**Unknown**. This is a **Confirmed** pre-launch dedicated-prefix
registry/readback-boundary failure, not Skyrim admission evidence. The
transient user-systemd unit was collected, read-only audit found no
project-owned Skyrim/Proton/Wine descendants, the root and capture were
preserved, and no fixture A/B run or retry was made. No unrelated process was
signalled and no modlist was accessed.

The fixed-batch stock attempt was run exactly once with default settings:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`.
It returned status 1 after 1,229.559 seconds, exhausting the default
1200-tick admission poll. The 187-byte fixed query script has SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`; its
253-byte output and copied registry diagnostic match at SHA-256
`4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558` and
contain one exact decoded overlay row. Registry setup therefore cleared. The
preserved root contains bounded `skse64.log` (1,295 bytes, SHA-256
`b68ebc266f5c0d886ec994828391bc1a8cfce18bcc8e3c8b8be522caa59f62d0`),
`GrassOracle.log` (84 bytes, SHA-256
`21860ec930f359abfc04ffa1aa397523895f9f14a9ed355dae0479a081f9dcf3`), and
`gamescope.log` (8,777 bytes, SHA-256
`bb7c035c557a64af8e201ab3a797fef61a8330dcfed21e3c82cceaa605908130`), but no
`admission.jsonl`, `Summary.json`, or forbidden map/ready event. No validator
result exists because no admission record was extracted. The root
`runtime/private/large-ref-merge-20260824T062951Z-1019787` and capture remain
preserved; no fixture/retry or map evidence exists. The transient unit was
collected and the post-run audit found no project-owned process.

## 2026-08-23 - 0.3.64 WRLD RNAM runtime-map capture checkpoint

The development version is 0.3.64 with schema 20 unchanged. The new
`large-ref-merge` mode, bounded C++ map contract, deterministic fixture
generator, production parser/resolver validator, summarizer/comparator, and
headless exact-prefix runner are separate from CollisionProbe and offline
generation. The runtime mode currently refuses live map traversal with
`map-stability-unproven`; native merge/order/attachment remains Unknown.
Two earlier direct-loader stock Solitude attempts produced no ready event and
are retained only as inconclusive launch-environment diagnostics; at this
0.3.64 checkpoint the repaired runner had not been launched.

Validation completed:

- `./scripts/build-offline.sh` with the project four-job cap: all 30/30
  registered offline CTests passed.
- The existing pinned-LZ4 and Debug offline trees were rebuilt with
  `--parallel 4`; each also passed 30/30 CTests.
- Strict direct C++ contract compile/run for
  `offline/src/LargeReferenceRuntimeCapture.cpp` and its focused test passed;
  the production parser/resolver validator passed both generated A/B fixture
  orders. The independent Python hierarchy validator also passed the legal
  type-0/1/4/5/6/8/9 nesting, FourCC labels, signed XCLC-derived labels,
  TES4 HEDR/master fields, and one-byte WRLD DATA checks. The generator's
  pre-write walker is bounds-only; engine acceptance of the intentionally
  minimal WRLD remains Unknown.
- `python3 -m unittest tests.test_large_ref_runtime_capture -v`: 9/9 passed;
  full `python3 -m unittest discover -s tests -p 'test_*.py'`: 103/103 passed;
  `compileall`, tracked shell syntax, and `git diff --check` passed. The
  production parser now proves that every sibling WRLD override uses raw
  master-slot `00000800` and resolves to `MergeMaster.esm`; only new sibling
  CELLs use current-plugin-local IDs.
- Pinned container package command used
  `CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
  `cmake --build /work/build --target package_mod --parallel 4` through
  `scripts/build-container.sh`. The Windows Release plugin/package rebuilt
  successfully; cross-built Windows executables were not run under Wine.
  Final artifacts were `GrassOracle-0.3.64.zip` (464,908 bytes, SHA-256
  `6e68588f44d39fd29a30b00a006d1da08430d2dde14c4e063ed2978799010fec`) and
  `GrassOracle.dll` (1,357,824 bytes, SHA-256
  `2713074609858b5dff80794c43e636a4b308e44a3c4c08aa1956aeafd45331ec`).
  Runtime failure reporting was rebuilt as an enum-selected literal
  `OutputDebugStringA` fallback; it does not invoke SKSE/fmt logging from
  catch paths.

The first capped package attempt was blocked by the container's absent
`/vcpkg-cache` directory; the corrected invocation created that directory
inside the disposable container and remained capped at four jobs. The second
failed run retained only bounded startup text under the ignored
`captures/private/large-ref-stock-failure-20260824T020004Z` directory. Both
exact runtime roots were removed only after scanner zero-process proofs; no
Skyrim process remained. These are launcher-environment diagnostics, not
empty-map evidence. At this 0.3.64 checkpoint the repaired runner had not been
launched. The final modlist, GUI, and generation were not accessed.

## 2026-08-23 - 0.3.63 fixture-first observer checkpoint

The development version is 0.3.63 with schema 20 unchanged. The generated
Windows context cave remains rejected with `unwind-metadata-unproven`; the new
observer is fixture-first only and is not wired into CollisionProbe. The
platform-neutral core strict test passed in normal and NDEBUG modes. The
pinned Windows `BUILD_TESTING=ON` Release tree compiled both new observer test
executables and the MASM fixture object, and `ctest -N` registered seven tests.
Python discovery passed 94/94, including the static request-handshake contract;
compileall, tracked shell syntax, and `git diff --check` passed.
A core exception entry is counted before state/identity admission; an exact
owned trap during disarming is consumed without sampling while the drain
barrier completes, and mismatched events continue search. Disarm rechecks the
admission count while the owner is suspended and boundedly retries after a
resume if an entry was active. A pre-write arm context mismatch performs no
debug-context write, and rollback failures retain the concrete
write/readback/resume reason. The owner/controller handshake uses
`SignalObjectAndWait` on the request event, so consuming that request proves
the owner is parked. Timeout zero is rejected before publication; a
post-publication timeout or wait failure is fail-stop, with no cancel/retry
Boolean state that could overlap a later request.
A fresh exact-prefix Proton 10.0 diagnostic reached all 13 fixture calls and
disarmed cleanly, but the instrumented fixture exited status 1 (expected
fail-closed assertions): normal Proton delivered zeroed
DR0-DR3/DR6/DR7 fields to the VEH, so the strict observer published no samples;
a fixture-only fallback observed 26 exact entry/post traps. The single
approved cleanup invocation returned `cleanup=0`, proved zero matching
processes, and removed only that root. This is a bounded Proton compatibility
blocker, not native-Windows proof. Read-only before/after process snapshots
contained no unrelated identities.

The capped Windows Release plugin/package build used
`CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
`cmake --build ... --target package_mod --parallel 4`. It produced:

- `GrassOracle-0.3.63.zip`: 459,769 bytes,
  SHA-256 `35b9b4756595b7c55b2ec05cf0bbc932652fb7a6c94e646ffeada52929280764`.
- `GrassOracle.dll`: 1,345,536 bytes,
  SHA-256 `0b509dbed485164e6505ac1761d651eb3a58e8f24535dc098f93463824a053e8`.

The host lacks CommonLibSSE for a full native CMake configure, so host core
validation used direct strict g++ normal/NDEBUG commands. Python/shell/full
offline matrices are unchanged from the preceding checkpoint and were not
re-run for this native-only observer addition. No Skyrim, modlist, or runtime
ABI process was launched; the bounded Proton fixture diagnostic is the only
runtime execution and exact-three promotion remains prohibited.

## 2026-08-23 - 0.3.62 runtime observer safety checkpoint

The development version is 0.3.62 with schema 20 unchanged. The generated
Windows context cave is deliberately not runtime-admitted: the shared
`RuntimeObserverInstallGate` returns `unwind-metadata-unproven` before cave
allocation, quiescence, patch writes, callback publication, or sampling. A
focused mutation-callback test exercises the same gate used by the actual
`WindowsContextObserver::Install` boundary and confirms zero mutation. The
relocator and transaction tests are synthetic groundwork only; exact-three ABI
capture and arithmetic promotion remain prohibited.

The replacement owner-thread hardware-breakpoint/VEH design is recorded as a
hypothesis in ADR-0052 and has not been implemented or launched. Capped native
validation passed all five registered host CTests (including the strict hook
test) in Debug and the strict hook test in NDEBUG/Release trees. The standard,
pinned-LZ4, and Debug offline matrices each passed
29/29 CTests. Python discovery passed 90/90; compileall, shell syntax, and
`git diff --check` passed. The pinned Windows BUILD_TESTING=ON Release tree
registered and compiled all five tests (cross-built Windows tests were not
executed because Wine is unavailable). The package is 459,543 bytes with
SHA-256
`8eb4089216ce5794548d1ed34f61f3206583f9425c5c2a386d799fa6c1b66c9a`; its
embedded `GrassOracle.dll` is 1,345,024 bytes with SHA-256
`f66df08451761d1a019ae2a1ed88de47eb0ac72ed79a1b535e458b805bb16402`.

Exactly one clean controlled non-Skyrim Proton 10.0 `cmd.exe /c exit` smoke ran
in fresh project-owned root `runtime/private/abi-observer-smoke-clean-814627`.
Ownership variables were set only on the Proton child and cleanup helpers, not
the parent/scanner. One cleanup invocation returned success despite Proton's
idle `wineserver -k` advisory nonzero, because the exact scanner proved zero
owned processes; the guarded removal then removed only that root. The exact
match count before removal was zero, unrelated WINEPREFIX/compatdata identities
were unchanged before/after, and no project-owned process remained. An earlier
parent-export harness attempt (`abi-observer-smoke-062-812024`) is explicitly
non-evidence; its preserved root was later removed only after an exact zero
scan. This smoke is not universal Proton evidence. No Skyrim, normal Steam
prefix, unrelated profile, final modlist, or ABI runtime was accessed.

## 2026-08-23 - 0.3.61 exact-prefix collision-runner cleanup

Final lifecycle correction (shell/Python only): launcher, external observer,
and wineserver helper processes now receive both exact canonical ownership
variables. Their direct waits are bounded and read-only; no numeric PID
TERM/KILL remains. Timed-out children remain tracked for exact-prefix scanner
cleanup, and a timed-out helper does not start a second helper. Focused
mocked live/reused-PID tests passed, including no-signal/no-unproven-wait
assertions. No Wine, Proton, Skyrim, or modlist runtime was launched for this
correction; the earlier smoke below is historical evidence from the prior
cleanup milestone and was not rerun.

The confirmed cleanup incident involved 44 long-lived project-owned
`winedevice.exe` descendants under dedicated collision-loader prefixes, with
deleted cwd paths. No Skyrim/GrassOracle process was active during the audit;
verified project-owned PIDs were terminated and the matching count is now
zero. This milestone changes shell/Python lifecycle code only; no plugin
binary/package rebuild was required.

Focused validation passed:

- `bash tests/test_observer_process_lifecycle.sh`
- `bash tests/test_oracle_ownership_cleanup.sh`
- `bash tests/test_oracle_collision_modes.sh`
- `bash tests/test_observer_prefix_cleanup.sh`
- `python3 -m unittest discover -s tests -p 'test_*.py'` (90/90)
- shell syntax, Python compile checks, and `git diff --check`

The controlled smoke used one fresh project-owned prefix and only Proton
`cmd.exe /c exit` under a 60-second deadline. Exact `-k`/`-w` cleanup,
pidfd-only TERM/KILL signaling after final identity revalidation, and the final
zero-process proof passed; the fresh runtime root was removed. No Skyrim,
normal Steam prefix, final modlist, or runtime ABI capture was accessed. The
smoke is not universal Wine/Proton evidence. No project-owned process was
left running by the smoke or focused tests; the unrelated Fluorine prefix was
verified read-only before/after and remained unchanged.

The final post-KILL/reap-fix pidfd smoke used fresh root
`runtime/private/collision-loader-final-cleanup-smoke-20260823T223545Z-788820`;
its exact prefix scan returned zero after cleanup and only that root was
removed.
An earlier setup-only attempt omitted the empty `compatdata` directory and
Proton failed before creating any process; that root was closed separately by
the same exact zero-process proof and is not evidence. At the successful
smoke's read-only preservation check, the unrelated Fluorine PID/starttime set
was empty both before and after (an earlier check had observed 13 unchanged
identities); no unrelated process was signaled.

## 2026-08-23 - 0.3.61/schema 20 bounded RIP-relative relocator

The pinned Windows container completed the four-job Release plugin/package
build after the hook relocator, actual-cave verification, and concrete site
analysis changes. The invocation exported
`CMAKE_BUILD_PARALLEL_LEVEL=4` and `VCPKG_MAX_CONCURRENCY=4`; the package
target was built with `cmake --build /work/build --target package_mod
--parallel 4`. The package is 464,180 bytes with SHA-256
`472a7d95ff004dcb34b645dae2618534bcc1c9a3060652de71a3f5bbdf0858bb`;
its embedded `GrassOracle.dll` is 1,352,192 bytes with SHA-256
`f72d70219807e1dfdf468fef50aa676787b4b8b2bd00853a1966f9879b1b9043`.
The only compiler diagnostic is the existing non-fatal clang-cl
`/Zc:preprocessor` warning; the new failure-reason mapping is exhaustive.
The Zydis 4.1.1 audit additionally enforces non-NONE branch metadata and
rejects INTERRUPT/UINTR, SGX/VTX/system families, non-ENDBR CET, explicit
undefined/interrupt-return/TSX mnemonic families, and IP/EIP-relative forms.
Focused INT3, software interrupt, UIRET, UD2, CET INCSSPD, XEND, XABORT, and
address-size tests pass; the remaining enumerated mnemonic policy is enforced by
the decoder's explicit fail-closed switch but is not represented as a separate
fixture claim.

A fresh pinned Windows `BUILD_TESTING=ON` Release tree
(`build/hook-reloc-win-tests-final`) was configured with the same four-job
limits and built the plugin plus all five registered test targets.
`ctest -N` confirmed the five entries; cross-built Windows tests were not
executed because Wine is unavailable.

The strict native hook tests passed in normal and `NDEBUG` builds. Standard
offline Release, pinned-LZ4 Release, and Debug matrices each passed 29/29
CTests. Python discovery passed 90/90; compileall, tracked shell syntax, and
`git diff --check` also passed. The concrete helper/post selector now calls
`AnalyzeDisplacement` before `ValidateSnapshot`, so synthetic selection of the
11-byte helper and 7-byte post boundaries requires a verified plan; the runtime
admission gate still rejects the generated cave before installation.

The earlier interrupted dependency build used an uncapped invocation that
spawned `/usr/bin/ninja ... -j17`; it is not evidence for this milestone.
No Skyrim process was launched and no private runtime bytes were retained.

## 2026-08-23 - 0.3.60/schema 20 helper-site diagnostic

The pinned Windows container completed the 0.3.60/schema-20 Release plugin
build with at most four parallel jobs. The package is 463,095 bytes with
SHA-256 `dd665b57504e39948ba34968b9df389bdfc56b7f36144c587cbd0488479ffa22`;
its embedded `GrassOracle.dll` is 1,350,144 bytes with SHA-256
`8d8eb56139426a80df9a7ace185da3e3b5ba79b630ce8ad4c8eae7605b2b2ae7`.

One fresh isolated pine04 window-only diagnostic was run from these sources.
It produced exactly 16 lines for each of the SetRotation implementation,
target/post, and quaternion-helper windows. The diagnostic log SHA-256 is
`c1d1cf31a7baf43432ef2a602ef5d90b33e1c2d47e2127ab36f0691d23474018`.
The earlier schema-20 ABI attempt (log SHA-256
`d0d1e36fb1eaa7630321115c7e531821ae92edecca260f8d7d7e2d13800b58c4`) failed
before installation with no relocation-safe boundary and is non-evidence. The
current typed source classification is helper-entry
`displaced-instruction-unsafe`; the other two ABI repeats were not run. No ABI
attestation or arithmetic/provider promotion exists. Existing 0.3.59/schema-19 hashes below
are historical and are not final-source evidence for this worktree.

## 2026-08-23 - Schema-19 finite SetRotation discriminator corpus

- GrassOracle 0.3.59/schema 19 records 13 reviewed finite binary32 inputs
  through the exact verified SetRotation target. It retains complete 12-lane
  matrix output, separate translation, and exact original/restored matrix
  snapshots. No helper ABI or arithmetic provider is promoted.
- Three fresh isolated final-source pine04 processes agree on semantic digest
  6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
  normalized-summary SHA-256
  23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78.
  Accepted log hashes are
  4f381990e5668d1f596b5640a2fc82c683a7ce0caba0dc97d91a5c93185ca19b,
  211485e02cc739296f3b4a45ee59cbd9de34a1e042f8dc91e94cd56ae2e6ff92, and
  0b4977ffc533716561e650a0843956b9df97eefc2ed461cfeeea2eeb6a380cf3.
- The final-source DLL is 1,302,016 bytes, SHA-256
  022a76b11f113ff2190a288d36295b206ec7b14ff3f734407f459a9d0e4946ae.
  The four-job Windows Release package is 444,488 bytes, SHA-256
  90a5c1abca4fe43a2c5c2b98dcee2dd237da91de27cf064d6f912d0c1ae63fd3.
  A separate pine05 process retains experiment fields absent; its log hash is
  7c88e176872960b1d4a6a87396cf2936b95aa34cc2ae38028c2a0333791f2c9c.
- Private normalized-field candidate comparisons match 124/156 for
  separate-rounded conventional diagonal order, 84/156 for normalize-first,
  72/156 for transpose, and 67/156 for normalize-first transpose. These
  named aggregate comparisons are evidence separation only; no native helper
  association is established.
- Strict host C++ contract tests passed in normal and NDEBUG builds. Standard
  offline Release, pinned-LZ4 Release, and Debug trees each passed 29/29
  CTests. The pinned Windows container compiled schema-19 Release and Debug
  plugin/test trees with at most four jobs; each registered four CTest targets
  with ctest -N. Debug used the disposable release-CRT include because debug
  CRT import libraries are unavailable in the container; cross-built Windows
  tests were not run because Wine is unavailable.
- Full Python discovery passed 79/79, including the expanded C++/Python corpus
  gates; compileall, tracked shell syntax, and git diff --check passed.
  No normal profile, final modlist, proprietary tracked data, or new
  controlled-runtime residue was retained.

## 2026-08-23 - Schema-18 SetRotation through-path experiment

- GrassOracle `0.3.58`/schema 18 records six fixed binary32 inputs and complete
  12-lane matrix-column output through the exact verified SetRotation target.
  The public provenance is `verified-set-rotation-output`; this is not a
  direct helper ABI or arithmetic promotion.
- Three fresh isolated pine04 processes accepted the final-source experiment
  and agree on semantic digest
  `294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
  normalized-summary SHA-256
  `a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
  Accepted log hashes are `2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
  `1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
  `b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
- The final-source DLL is 1,300,992 bytes, SHA-256
  `2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`.
  The four-job Windows Release package is 444,399 bytes, SHA-256
  `84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`.
- A private clean-room comparison fits `216/216` complete matrix lanes across
  the six-input, three-process corpus. Conventional diagonal ordering misses
  9 lanes and normalize-first misses 96; nonzero W/padded lanes are observed.
  This is bounded SetRotation through-path evidence, not helper ABI or
  arithmetic attribution, and no candidate is promoted.
- Standard offline Release, pinned-LZ4 Release, and Debug matrices, focused
  C++/Python contracts, full Python discovery, compileall, tracked shell
  syntax, and `git diff --check` remain required validation; no production
  provider/generator/CGID wiring changed.
- Final validation completed with standard offline Release, pinned-LZ4 Release,
  and Debug each passing 29/29 CTests; host strict contract tests passed in
  Debug and `NDEBUG` builds. Windows Release and Debug schema-18 trees each
  compiled the plugin and four test targets with no more than four jobs;
  Windows test execution is unavailable because Wine is not installed, so
  `ctest -N` confirmed the four registered targets in each tree.
- Full Python unittest discovery passed 79/79; the focused summarizer suite
  passed 11/11. Python compileall, tracked shell syntax, and `git diff --check`
  also passed.

## 2026-08-23 - Native SetRotation quaternion-helper checkpoint

- GrassOracle 0.3.57/schema 17 requires the exact SetRotation direct call at
  RVA `0xBE65FE` to target `0xA89B70`. Windows unwind metadata and complete
  reachable Zydis flow resolve one helper range, `[0xA89B70,0xA89C07)` (151
  bytes), with no direct calls or external tail jumps. The normalized record
  contains only RVAs, sizes, SHA-256s, and closure metadata.
- Three fresh isolated pine04 processes agree on semantic digest
  `15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
  normalized-summary SHA-256
  `3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a`.
  All used DLL SHA-256
  `586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`.
- The four-job Windows Release package is
  `dist/GrassOracle-0.3.57.zip` (441,821 bytes), SHA-256
  `94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
  Arithmetic, provider/generator wiring, collision/CGID behavior, and GUI
  behavior remain unchanged and unsupported.
- Final validation passed with no more than four build jobs: standard offline
  Release, pinned-LZ4 offline Release, and offline Debug each passed 29/29
  CTests; Windows Release rebuilt the plugin/package and Windows Debug rebuilt
  `GrassOracle.dll` plus both native test targets using the disposable
  release-CRT include. Focused C++ contract/control-flow tests passed, Python
  discovery passed 79/79, the capture summarizer passed 11/11, and compileall,
  tracked shell syntax, and `git diff --check` passed. One isolated process
  produced no completion record and was rejected as non-evidence; it was not
  included in the exact-three agreement and its private runtime residue was
  removed.

## 2026-08-23 - Native SetRotation target-closure checkpoint

- GrassOracle 0.3.56/schema 16 resolves pine04's checked motion vtable slot
  through exact adapters `[0xB32870,0xB3287F)` and
  `[0xBE65B0,0xBE65C2)` to unwind-described implementation
  `[0xBE65D0,0xBE665B)`. The schema retains only normalized RVAs, sizes, and
  SHA-256 metadata. Two early no-mutation preflights and two failed strict
  external-observer attempts are non-evidence; the observer gate was not
  weakened. Private fixed-window bytes remain ignored.
- Three fresh isolated processes agree on semantic digest
  `369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
  and normalized-summary SHA-256
  `4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
  All used DLL SHA-256
  `52966c39f6a8c909bc85764923c8f92c2b78d836f815f3c4b9f7fba11da0a931`.
- The final four-job Windows package build produced
  `dist/GrassOracle-0.3.56.zip` (437,258 bytes), SHA-256
  `12fb1ecbd4dbee51bc8cc1d64effa7331ff3976666cfc8b51b367bf633f18b15`;
  its 1,277,952-byte DLL has the capture hash above. Final validation details
  are: standard Release, pinned-LZ4 Release, and Debug offline builds each
  passed 29/29 CTests; Python discovery passed 79/79; the host-native collision
  contract, native Zydis control-flow tests with and without `NDEBUG`, Python
  byte-compilation, tracked shell syntax, and `git diff --check` passed.
  Windows Release and Debug each compiled the plugin plus both native test
  executables and discovered four CTest entries; those Windows executables
  were not run on the Linux host. Every build used at most four jobs. No
  modlist, provider/generator wiring, attached scene, or CGID output was
  accessed.

## 2026-08-23 - Native same-quaternion reset checkpoint

- GrassOracle 0.3.55/schema 15 forces identity then reapplies pine04's original
  quaternion through checked executable `hkpMotion` vtable slot `0x0D` while
  the body remains unattached. One initial unwind-range diagnostic was rejected
  before mutation and is non-evidence. Three corrected isolated processes
  agree on semantic digest
  `4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
  and normalized-summary SHA-256
  `70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
  Identity is exact; the original quaternion restores both swept copies and all
  nine original motion-matrix bits exactly.
- The final four-job Windows build produced
  `dist/GrassOracle-0.3.55.zip` (430,855 bytes), SHA-256
  `9456749b93a204eb328d0aa8a153bf6075535fb45cc6da7037932d9763e94ff9`;
  its 1,264,128-byte DLL has SHA-256
  `3bbaf548f9e226bf4814f6f7e823a3af6033b550529ad805d9c4296304ed639a`.
  Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with at most four build jobs. Python discovery passed 79/79;
  the host-native collision contract, Python byte-compilation, all tracked
  shell syntax checks, and `git diff --check` passed. Private captures remain
  ignored; Skyrim is closed, no loose override remains, and no final modlist,
  provider/generator wiring, or CGID output was accessed.

## 2026-08-23 - Exact positive-Z quarter-turn checkpoint

- A private bounded derivative changes only the stock pine05 owner Ni matrix
  to exact row-major `[0,-1,0,1,0,0,0,0,1]`; its SHA-256 is
  `a9807d960c5455996195489f1aaccd31230778ece230b542c4ba4a3df9ea0f79`.
  Three isolated schema-14 processes agree on semantic digest
  `23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
  and normalized-summary SHA-256
  `1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.
  Both native quaternions are `[0,0,0x3F3504F3,0x3F3504F3]`; native motion
  columns contain `0x33800000` residuals and `0x3F7FFFFF`/`0xBF7FFFFF`
  off-diagonals. All captures used GrassOracle DLL SHA-256
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
- The isolated placement candidate now accepts exact identity or this one exact
  positive-Z quarter turn and rejects uncaptured rotations. Standard Release,
  pinned-LZ4 Release, and Debug offline builds each passed 29/29 CTests with at
  most four build jobs. Python discovery passed 79/79; the host-native
  collision contract, Python byte-compilation, all tracked shell syntax
  checks, and `git diff --check` passed. The Windows plugin/package is
  unchanged. Private inputs/captures remain ignored; the loose override was
  removed, Skyrim is closed, and no final modlist, provider/generator wiring,
  or CGID output was accessed.

## 2026-08-23 - Controlled capsule rotation-source checkpoint

- A private stock pine05 extraction matches the catalog SHA-256
  `971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
  Two ignored bounded derivatives change only the serialized rigid quaternion
  or only the owner Ni rotation to identity; their SHA-256 values are
  `a290e22b96a522f197fd9b980024514af872d6f55f852cc3e75f94761ec2169f`
  and
  `65624589ee12061ef13c537d5f1a2145653920d39f8cbd347f98bea9096f3e4e`.
  No asset bytes are committed.
- Three isolated rigid-identity processes reproduce the unmodified pine05
  semantic digest
  `959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
  and normalized-summary SHA-256
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
  Three owner-identity processes retain the original rotated rigid quaternion
  but produce exact identity native rotation, agreeing on semantic digest
  `bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
  and normalized-summary SHA-256
  `c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
  All six captures used GrassOracle DLL SHA-256
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
- The isolated placement candidate now uses exact identity owner-world
  rotation plus direct serialized rigid translation and fails closed outside
  that rotation domain. Standard Release, pinned-LZ4 Release, and Debug
  offline builds each passed 29/29 CTests with at most four build jobs. Python
  discovery passed 79/79; the host-native collision contract, Python byte-
  compilation, all tracked shell syntax checks, and `git diff --check` passed.
  The Windows plugin/package is unchanged: the package SHA-256 remains
  `9dfd911dc7bee0874bbdcc332f29dc260fc09f2464c639b99ef62f584148b8e9`
  and its DLL remains
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
  No final modlist, provider/generator wiring, or CGID output was accessed.

## 2026-08-23 - Rigid-translation discriminator checkpoint

- GrassOracle 0.3.54 schema 14 binds the strongest Demand-surviving translated
  capsule found by a bounded full-path five-master catalog comparison. One
  schema-13 preflight was rejected before its ray classes were known and is
  non-evidence. Three fresh schema-14 processes agree on semantic digest
  `b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
  and normalized-summary SHA-256
  `25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.
- Native motion translation equals serialized rigid translation exactly.
  Runtime owner-world Y times captured scale in component-wise binary32 is one
  ULP lower, providing the first decisive discriminator against that general
  owner arithmetic. The isolated placement candidate matches the new capsule
  fields/identity rotation/translation, and the x86 SSE ray candidate matches
  all nine exact outcomes, expanding controlled coverage to 36.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with at most four build jobs. Python discovery passed 79/79;
  the host-native collision contract, Python byte-compilation, all tracked
  shell syntax checks, and `git diff --check` passed. The final clean four-job
  Windows rebuild produced `dist/GrassOracle-0.3.54.zip` (428,927 bytes),
  SHA-256
  `9dfd911dc7bee0874bbdcc332f29dc260fc09f2464c639b99ef62f584148b8e9`;
  its 1,259,520-byte DLL has SHA-256
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
  The schema-14 captures used the earlier verified plugin SHA-256
  `d306025a0d086c06da3e8ace0e09e735bd56ab0b85cbee61813ebd06a1d41f2a`;
  capture and clean-rebuild hashes are recorded separately. Private captures
  remain ignored; no final modlist, attached scene, provider/generator wiring,
  or CGID output was accessed.

## 2026-08-23 - Native quaternion/source-equivalence checkpoint

- GrassOracle 0.3.52 schema 12 adds direct bounded copies of both declared
  swept-transform quaternions after exact unattached rigid-body identity.
  Three fresh isolated processes for each pine and the translated branch agree
  exactly. Their normalized-summary SHA-256 values are
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`,
  `c8853cd89c4dc2dfba1289c60edaa8e1f3ec4038071cda0af655ab7bf8295bb6`,
  and `62eaafd3d576c03932bf1fd392fe97c3822cb3bc4fead70ee20c6d57954edd90`.
  Quaternion0 equals quaternion1 within every fixture; serialized/native
  component changes range from one to three ULP for the nontrivial pines.
- One unknown-fixture schema-12 preflight was rejected before its ray classes
  were known and remains non-evidence. GrassOracle 0.3.53 schema 13 binds that
  multi-node stock capsule explicitly. Three fresh processes agree on semantic
  digest
  `1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
  and normalized-summary SHA-256
  `65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.
  Its serialized quaternion components one ULP below signed half become exact
  signed halves in both native quaternions.
- The fixture does not resolve source causality. Transposed composed owner-
  world rotation and normalized serialized rigid quaternion both predict the
  exact native matrix. Serialized rigid translation equals native translation
  directly, and composed owner-world translation times captured world scale
  independently yields the same bits. A straightforward binary32 quaternion-
  matrix comparator misses three pine04 diagonals, so no general candidate or
  production provider behavior is promoted. ADR-0040 preserves both inputs and
  requires a source-divergent fixture.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with at most four build jobs. Python discovery passed 79/79;
  the focused host-native collision contract, Python byte-compilation, tracked
  shell syntax checks, and `git diff --check` passed. The final clean four-job
  Windows rebuild produced `dist/GrassOracle-0.3.53.zip` (428,914 bytes),
  SHA-256
  `03f99697967ab2f94409f3d371ba6af6a63cbc009bc4a41588e7882a46975113`;
  its 1,259,008-byte DLL has SHA-256
  `ea8aa179e9705c514ffaa327c2b0b4f25994f94da3d529541019411c14f40140`.
  The schema-13 captures used the earlier verified plugin SHA-256
  `4cc9f70f8379f3096dce475a7a721dcf4d15c13eef839c7f606c4f9c261ce1da`;
  capture and clean-rebuild hashes are recorded separately rather than
  substituted. Private captures remain ignored; no final modlist, attached
  scene, generation path, or CGID output was accessed.

## 2026-08-23 - Serialized rigid-transform disambiguation checkpoint

- Private selector manifest schema 3 now emits the exact four serialized
  rigid-body translation and quaternion component bits already retained by the
  parser. A fresh ignored five-master manifest contains 15,031 rows and has
  SHA-256
  `1a32c46a4635d4c6e41d08d71108ee18aee9f90758dd5ff38b81b043fbc1130d`;
  all 4,832 binding-level primitive transform rows have two four-component
  lowercase-hex arrays, with zero malformed rows. Binding rows can repeat
  assets and are not substituted for distinct-owner totals.
- The translated DLC1 fixture's serialized rigid translation bits are exactly
  its captured native motion-translation bits. Its serialized quaternion has
  zero XYZ and positive W, while native motion rotation is exact identity.
  Owner translation times Havok world scale numerically reaches the same
  translation, but is only correlation and no longer selected as the source.
  The corrected standalone contract copies serialized rigid translation and
  fails closed on every nonzero quaternion XYZ value. General quaternion
  conversion remains Unknown.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with at most four build jobs. Python discovery passed 79/79;
  the focused host-native collision contract, Python byte-compilation, tracked
  shell syntax checks, and `git diff --check` passed. A second bounded `jq`
  audit reconfirmed all 15,031 private rows use schema 3, found 4,832 transform
  rows, and found zero malformed arrays. The GrassOracle 0.3.51 package is
  unchanged; this checkpoint changes only offline catalog/placement research
  code and documentation. Private manifests remain ignored, and no final
  modlist, attached scene, provider, generator, or CGID output was accessed.

## 2026-08-23 - Translated capsule placement checkpoint

- GrassOracle 0.3.51 schema 11 binds exact local-ray classes to pine04,
  pine05, and one translated DLC1 branch; unknown capsule paths and mismatched
  results fail closed. Three fresh isolated translated-fixture processes agree
  on semantic digest
  `8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
  and normalized-summary SHA-256
  `d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.
  All used plugin SHA-256
  `1ab956ccab9bb0eb7842a77fa2c720fea7233c10f70531d27b1141af1ecb6059`.
- The translated fixture preserves serialized capsule radius/endpoints and Ni
  owner transform bits. Owner translation times Havok world scale numerically
  reproduces native rigid-motion translation; the later schema-3 checkpoint
  above establishes that the serialized rigid translation already equals the
  native value and supersedes the earlier source interpretation. The SSE
  local-ray candidate matches all nine new exact outcomes, expanding
  controlled coverage to 27 comparisons.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with at most four jobs. Focused host-native collision-contract
  and capsule tests passed; Python discovery passed 79/79, including the
  schema-11 summarizer's 11 tests. Python byte-compilation, tracked shell
  syntax checks, and `git diff --check` passed. The final clean four-job
  Windows rebuild produced `dist/GrassOracle-0.3.51.zip` (428,464 bytes),
  SHA-256
  `e5ce6fc89dd23e26c744a2aa2e33f059238de1d44fa63422ba3224587538ec21`;
  its 1,256,960-byte DLL has SHA-256
  `42e601c15d10c395816abc2762fd8c449d9fb00025e0dff4df8e1943b8ac6916`.
  The capture plugin hash above identifies the earlier exact runtime input;
  clean rebuild binary hashes are recorded separately and are not substituted
  into that evidence.
- Private captures and catalog manifests remain ignored. No final modlist,
  attached collision scene, provider/generator wiring, or CGID output was
  accessed.

## 2026-08-23 - Distinguishing nine-ray capsule checkpoint

- GrassOracle 0.3.50 schema 10 expands the fixed local capsule corpus from
  three to nine rays and records each initial output fraction. Three fresh
  pine05 processes agree on semantic digest
  `6814961950f8f6649ea7239717f0930b012cf9f440f251b32e8a780d5b7e5832`
  and summary SHA-256
  `cf4a9160623e35d8eb19f2a629507ae15a2533630c97e43278180c322b8a07d9`.
  Three pine04 processes agree on digest
  `2dd94cdbda1c3d24988a6f9b81b57d0ebe4bd688407fe3f604b9023ed37482f1`
  and summary SHA-256
  `098a2b91eaa4c6835c7c496867659e74ed858f66020a416a3feb52a926c47c20`.
  All used plugin SHA-256
  `a09860a9575306e2b6fd67c3c5044027a2fc9a2a3bebe3deececb42e343c0123`.
- Both fixtures return hit bits `[1,0,1,1,0,1,1,0,0]`; the near-axis hit is
  body for pine05 and cap A for pine04. The isolated standalone candidate
  matches all 18 exact fractions, normals, types, and sentinels on this host.
  The conventional analytic comparator's maximum fraction error rises to
  169,739 ULP, while its class predictions still match.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with no more than four build jobs. The host-native focused
  collision contract passed; Python discovery passed 78/78; Python byte-
  compilation, tracked shell syntax checks, and `git diff --check` passed.
  The final clean four-job Windows rebuild produced
  `dist/GrassOracle-0.3.50.zip` (428,346 bytes), SHA-256
  `7809ba0ce692b8c785b69c2372796c7daf660ceefa72e0f928b03a16e652fe3d`;
  its 1,256,960-byte DLL has SHA-256
  `92feda39f4dbf8874edb3c41858f4988c17c7cffa8dcfe90f7b4871d5b5cbb0a`.
- The six private captures remain ignored. No final modlist validation, CGID
  output, attached body, world query, or production collision wiring occurred.

## 2026-08-23 - Native capsule-ray candidate checkpoint

- Added the isolated standalone
  `ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1` contract and one CTest.
  On the controlled x86-64 host, exact-bit regression covers two captured stock
  capsule inputs times three fixed rays and matches all schema-9 body/miss/cap
  fractions, normals, types, and sentinels. Synthetic validation covers
  non-finite values, radius and maximum-fraction gates, inside-start rejection,
  sentinel preservation, and hardware reciprocal-square-root disclosure.
- Standard Release, pinned-LZ4 Release, and Debug offline builds each passed
  29/29 CTests with no more than four build jobs. The host-native focused
  collision-probe contract passed. Python discovery passed 78/78; Python byte-
  compilation, tracked shell syntax checks, and `git diff --check` passed.
- After removal of the temporary semantic diagnostic, the clean four-job
  Windows container build produced `dist/GrassOracle-0.3.49.zip` (428,057
  bytes), SHA-256
  `f60b2cb3582297f3aac635a4cfccbffbf4259cc287f470946e05cfe1c55a0b91`.
  Its 1,255,424-byte DLL has SHA-256
  `b91984a9d9fd10adfd878cfd61272e1f154d9b13f3d4d3de7579f40ac35e7800`.
- No private capture, proprietary asset, game process, final modlist, scene
  attachment, world query, or CGID output was accessed. The candidate remains
  research-only pending broader branch coverage and a CPU-independent normal
  arithmetic contract.

## 2026-08-23 - Exact local capsule-ray checkpoint

- Added `GrassOracle 0.3.49` schema-9 local capsule-ray capture. The contract
  requires the exact three project ray inputs, audited slot-8 executable range,
  hidden one-byte native result buffer, expected body/miss/cap hit classes,
  finite hit fraction/normal fields, unchanged miss sentinels, invalid shape
  keys, zero hierarchy indices, and unchanged unattached capsule/body state.
- Three final `treepineforest05.nif` runs agree on semantic digest
  `32616fc39b32729a18cfeb0a58893f04b29d9b1dfef7b07fd84a7f0b0cee2b2c`
  and normalized summary SHA-256
  `2d86c07f75631e771268334e23da44567cb13a52630af2b7e058938560a2f33f`.
  Three `treepineforest04.nif` runs agree on digest
  `cf025c6b315743ce467eab0b850927716184b13a1fc5da20541beba0b1baf9a0`
  and summary SHA-256
  `2c104f3c07d37e1348f9e41f6a072d72c0b95b97adbaa5f1ac50887c85d9b88f`.
  All six captured plugin inputs have SHA-256
  `c59378950e917a6850dde7068ca7d94e0189d1c9ff0e9c7c049c225d5a5592c3`.
  The audited 1,391-byte function range has SHA-256
  `2e4c509daa06a941d414ddae12800c333a3b429c5649e3b75d0c082b8ba511d0`;
  no raw code was retained. The explicitly project-labelled analytic candidate
  matches all hit classes but differs from native hit fractions by at most 274
  ULP and is not promoted as exact compiler behavior.
- The final four-job Windows container build produced
  `dist/GrassOracle-0.3.49.zip` (428,057 bytes) with SHA-256
  `e27154d08b36dc342ac3b96a1104a689147b55c8c44b161cc0a9a8dcecc7626b`;
  its 1,255,424-byte DLL has SHA-256
  `6b0f12742ed17d461632114569177e53fb0a0639ec073c9f6ef81c14cc0ce28b`.
  Standard Release, pinned-LZ4 Release, and Debug offline builds passed 28/28
  CTests each with at most four build jobs. The rebuilt focused host collision
  contract passed, Python discovery passed 78/78, and Python byte-compilation,
  all tracked shell syntax checks, and `git diff --check` passed. No final
  modlist, body attachment, world physics query, or cache output was accessed.

## 2026-08-23 - Distinguishing capsule-transform checkpoint

- Added `GrassOracle 0.3.48` schema-8 exact zero-tolerance capsule AABB capture
  under a fixed project-owned orthonormal transform with nonzero translation.
  The contract requires the exact 12 input bits, NaN-initialized finite/
  non-inverted XYZ output, and strict MOPP/capsule field separation.
- Three fresh `treepineforest05.nif` runs agree on semantic digest
  `e17bf99a0be11a706d28fdac28970f4d4a1e2fd29c5f5934b032020a1eef7b8f`
  and normalized summary SHA-256
  `aae283f86667c27a77788936dcb0cdbef86e9c60c23b24242f4242c756ff3ff5`.
  Three `treepineforest04.nif` runs agree on digest
  `8ef21af69c180446c58b1019fea6d3989bdf7a86898df9bd5472c26553c857bf`
  and summary SHA-256
  `e1acfa848945a8dae5c27d7fbf43df965d1968301549a62c06f6e02e07492122`.
  All six inputs used plugin SHA-256
  `f8cf5519142a29d3e442cc29285531c57224a753ae68116bb83b63d15afec482`.
  Their only common match among the 15 enumerated commutative separate-rounded-
  multiply/add trees is
  `((product0 + product1) + (product2 + translation))`.
- The final four-job Windows container build produced
  `dist/GrassOracle-0.3.48.zip` with SHA-256
  `c26f94105913ac8da1fd3eb221b5324879ae9a30f828038c2ea8eb190999f40e`;
  its DLL SHA-256 is
  `a31cf75aad41db3f9d6148c090aa2893eba90c235b68952fc5ed80fa0441efde`.
  Standard Release, pinned-LZ4 Release, and Debug offline builds passed 28/28
  CTests each. The rebuilt focused host collision contract passed, Python
  discovery passed 77/77, and Python byte-compilation, tracked shell syntax,
  and `git diff --check` passed. No final modlist, body attachment, physics
  world query, or cache output was accessed.

## 2026-08-23 - Exact native capsule-AABB checkpoint

- Added `GrassOracle 0.3.47` schema-7 zero-tolerance capsule AABB capture for
  explicit identity and exact captured rigid-motion transforms. Output is
  initialized to NaN; only declared XYZ lanes are retained; finite,
  non-inverted, present bounds are mandatory for capsule readiness and remain
  disjoint from MOPP records.
- Three `treepineforest05.nif` runs agree on semantic digest
  `a030bd09656e48e2900b11ef95232cb60cad07cfe395c6b729448d9cf7a93550`
  and normalized summary SHA-256
  `0fe36462ad9d8e2021335ca75c053935145087fe3da5462befc3e82a7a6063c1`.
  Three distinguishing `treepineforest04.nif` runs agree on digest
  `28d40619b1161cdd468d169dfb112a54dacabbf01c608ce68f477b2b6af7c0f4`
  and summary SHA-256
  `bc6c258933a50ef53ca16f72653722972ec5c7bb61f14e90a6888ee76d2c874f`.
  Both exact-three groups match identity and `project_f32_v1` motion AABB
  candidates in all 24 bound components. The six captured plugin inputs share
  SHA-256 `c91058a22b11a59a0869f0f2bcf1159d0f7bb99b2541b9a030eacbfb625120c6`.
- The four-job Windows container build produced
  `dist/GrassOracle-0.3.47.zip` with SHA-256
  `260275e69679f1ba6de4d513339c55c229c5ff919ac1c78b71c34a76ad8b046e`.
  Standard Release, pinned-LZ4 Release, and Debug offline builds passed 28/28
  CTests each with at most four build jobs. The focused host contract passed,
  Python discovery passed 76/76, and Python byte-compilation, all tracked shell
  syntax checks, and `git diff --check` passed. No attachment, physics query,
  cache output, or final modlist was accessed.

## 2026-08-23 - Direct-capsule transform-capture checkpoint

- Added `GrassOracle 0.3.46` schema-6 exact Ni owner local/world and native
  rigid-motion transform fields. Only nine Havok matrix and three translation
  components are retained; SIMD padding is excluded. Null runtime child slots
  are skipped as absent edges. Ready records require finite populated
  transforms and nonzero Ni scales; malformed or missing fields fail closed.
- Three final pine runs agree on semantic digest
  `545b38c7cc9c77c0d5d1a9f7467a6dd11a118c694fe2eb815b0f6fa39daa6604`
  and normalized summary SHA-256
  `b3ea6460c8be17c20a24ed8d534848a061ccc53282205c65cd30149fe1c62f8e`.
  Runtime Ni owner bits equal serialized bits exactly. Havok's corresponding
  rotation columns differ by at most `2^-22`; the exact conversion remains
  unknown. Three final aspen runs agree on unsupported-type diagnostic digest
  `61476ac44df8cbb88d4e78bd482025811a5718307b9e29e929126af8abf8cf3c`
  because the demanded runtime graph contains no collision owner.
- The four-job Windows container build produced
  `dist/GrassOracle-0.3.46.zip` with SHA-256
  `74272b07879243c4ab9deaad567cb8637ca723761c511e7908f98c9f87314b8b`.
  Standard Release, pinned-LZ4 Release, and Debug offline builds passed 28/28
  CTests each with at most four build jobs. The focused host collision contract
  passed, Python discovery passed 76/76, and Python byte-compilation, all
  tracked shell syntax checks, and `git diff --check` passed. No final modlist,
  attachment, query, or cache output was accessed.

## 2026-08-23 - Exact direct-capsule loader-field checkpoint

- Added `GrassOracle 0.3.45` schema-5 exact `hkpCapsuleShape` identity and
  bounded radius/vertex/world-scale capture. The 18-slot prefix follows the
  pinned declaration; ready capsule records are disjoint from MOPP records.
  The runner admits only schema-5 capsule-ready records with a semantic digest.
  The Windows container build completed with four jobs; package SHA-256 is
  `0f97fa7fd9c14a997f7c9402454f5e586e777d2ae583df2960a9ad5db454bb1a`.
- The stock first-failure census classifies 2,813 of 4,966 owner-unavailable
  cells as serialized primitive-ready: 211 box, 1 sphere, 1,842 capsule, 759
  convex-vertices, zero unknown kind; 2,153 are not primitive-ready. Two full
  outputs were byte-identical with SHA-256
  `76be4b7478988b3193ac20de19314caca0eebb605ab86a8167b75474e61935cb`.
- A new ignored 12,185-row private selector manifest (26,732,150 bytes,
  SHA-256 `89f9a79a216de0b19f921e6ef1bb1b49c227788dbbc36ef55b25780264e41c08`)
  retains exact capsule field bits. Its public output is 4,241 bytes with
  SHA-256 `29e0a844ccf779bc9631041c4e131a6d3fc67fb4408ecb17c39cbdce1f64ccb1`.
- Three final isolated runs used only the controlled project stock game copy
  and selected `meshes/traps/trapdartportsingle01.nif`. Runs 07--09 agree on
  semantic digest
  `2f531007e5d6ee6a288e4b65a4df6e4f7a1ae1387ec987b157455a3520c14545`;
  private normalized summary SHA-256 is
  `7e7787f93bd65419785da35abb5eec44a8c837fffee6588174c20f455d9f5d34`.
  Serialized radius/XYZ match native fields exactly and native W equals radius.
  No final modlist, attachment, physics query, or cache output was accessed.
- Complete standard Release, pinned-LZ4 Release, and Debug offline builds passed
  28/28 CTests each. The focused native collision-contract test passed, Python
  discovery passed 74/74, and Python byte-compilation, tracked shell syntax,
  and `git diff --check` passed. Synthetic tests cover capsule readiness,
  malformed/non-finite fields, MOPP/capsule separation, exact-three normalized
  agreement, and runner/schema gating.

## 2026-08-23 - Bounded direct-CELL collision-slice checkpoint

- Added stable project reference body identities, exact serialized rigid-body
  layer retention, opt-in direct-slice geometry demand, and a transactional
  cell-local assembler that validates snapshot/content provenance and feeds the
  normalized BVH provider. Successful results always retain unresolved
  blockers and report `nativeSceneComplete=false`; default geometry demand is
  unchanged. The public collision-selection event is schema 7 and the new
  `--cell-scene-census` writes no private data or cache.
- Complete standard Release, pinned-LZ4 Release, and Debug builds passed 28/28
  CTests each with at most four build jobs. Full Python discovery passed 73/73;
  Python byte-compilation, tracked shell syntax checks, and `git diff --check`
  passed. Synthetic coverage includes shared
  asset/reference body separation, canonical provider construction, unchanged
  default demand, explicit slice demand, exact content-provenance rejection,
  unsupported serialized layer, aggregate resource failure, stable placement
  digest, and CLI mode compatibility.
- Two final controlled pinned-LZ4 census runs used only the project stock test
  copy's Skyrim.esm, Update.esm, Meshes1.bsa, then Meshes0.bsa. Their complete
  schema-7 stdout was byte-identical with SHA-256
  `b77fff2ed4bafc4b851207cb35b4ea975eda5263eac442d9ef5c3b1848d2cdb2`.
  The census examined 7,844 referenced cells and built 1,336 candidate-bearing
  exterior slices plus one excluded-only slice: 2,866 bodies and 1,859,729
  transformed triangles. All 1,337 successful slices retained native merge
  unknown and zero claimed native completeness. First failures were 1,266
  physical-blocked, 236 asset-unavailable, 4,966 owner-unavailable, 38
  unsupported identities, and one resource-limited cell; unsupported-layer,
  placement-failure, and allocation-failure totals were zero.
- Direct-slice demand marked 3,257 asset ordinals, decoded 1,918 viable assets,
  and retained 635,090 local triangles from 4,535,636 input elements /
  10,148,692 bytes. The default private-placement mode remains at 311 demanded /
  205 decoded assets and 41,162 local triangles.
- Two default-mode private placement runs remained exactly 712,929 lines and
  531,567,023 bytes. Stable reference body keys changed ready-row digests as
  intended; both new runs had SHA-256
  `6f396b5510bf31cb551193670ef71d1ded73a4ee4a53d51ab93cf1c0bf764aa1`.
  The ignored first output is under `captures/private/`. No Skyrim process or
  final modlist was accessed, and no proprietary/private input is tracked.

## 2026-08-23 - Compact stock reference-placement checkpoint

- Replaced dynamically owned placement-summary error and digest strings with a
  finite diagnostic code and optional fixed 32-byte SHA-256. Exact JSON text is
  reconstructed, unknown messages/malformed digests fail closed, and summary
  `stringBytes`/`digestBytes` are zero. On the current GNU/Linux build the row
  is 216 rather than 272 bytes; 712,929 fixed rows require 153,992,664 rather
  than 193,916,688 bytes. No cap was raised and no row is omitted.
- Complete standard Release, pinned-LZ4 Release, and Debug builds passed 28/28
  CTests each with no more than four build jobs. Full Python discovery passed
  73/73; `compileall`, all tracked shell syntax checks, and `git diff --check`
  passed. Added tests cover the complete unique diagnostic vocabulary, zero
  dynamic summary storage, one-byte string-policy success, preserved non-ready
  JSON errors, fixed ready digests, deterministic serialization, and
  transactional caps.
- Two controlled pinned-LZ4 runs used only the project stock test copy's
  Skyrim.esm, Update.esm, Meshes1.bsa, then Meshes0.bsa. Their private placement
  outputs were byte-identical: 712,929 lines, 531,567,023 bytes, SHA-256
  `53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`.
  Statuses were 634 normalized-ready / 143,971 transformed triangles, 332
  owner-unavailable, 50 asset-unavailable, 661,741 physical-blocked, and 50,172
  unsupported-membership. Every row had the exact bounded native rotation
  contract and v2 project-normalized placement convention. Streaming validation
  confirmed ready AABB/digest fields and null non-ready geometry fields.
- The first ignored private manifest remains under `captures/private/`; the
  disposable byte-comparison repeat was removed. The private JSON is only
  5,303,889 bytes below its unchanged 512 MiB logical cap, so compiler scene
  construction must consume compact rows directly rather than require this
  diagnostic output. No Skyrim process or final modlist was accessed.

## 2026-08-23 - Normalized CMSD chunk-transform checkpoint

- Added valid transform-table resolution and the explicitly project-owned
  `normalized-cmsd-chunk-transform-v1-xyzw` formula. Transform records now
  count toward decoder and authoring input caps. Complete standard Release,
  pinned-LZ4 Release, and Debug builds passed 28/28 CTests each with no more
  than four build jobs. Full Python discovery passed 73/73; `compileall`, all
  tracked shell syntax checks, and `git diff --check` passed.
- Two controlled read-only pinned-LZ4 selections used only the project stock
  test copy's Skyrim.esm, Update.esm, Meshes1.bsa, then Meshes0.bsa. Their
  3,058-byte schema-6 outputs were byte-identical with SHA-256
  `eafc325a182e16d0cc5772163e91caf50afb1aad54bbce675932e5a5ca43f8e6`.
  Schema 6 labels the exact normalized transform convention; catalog-only
  remains schema 3.
  All 205 demanded/attempted assets are normalized-local ready with zero
  geometry failures, 41,162 triangles, 307,583 input elements, and 679,092
  input bytes. The delta from the prior census is exactly 307 transform records
  and 9,824 bytes; 5,085 viable undemanded assets remain skipped.
- The opt-in private placement-summary run then failed transactionally at cell
  ordinal 11,362/reference ordinal 2,219 with
  `placement summary retained storage exceeds policy`. No output file was
  created. At that checkpoint this identified compact summary/error storage as
  the next bounded prerequisite rather than justifying a larger cap or dropped
  rows; the compact checkpoint above subsequently closes it.
- No Skyrim process was launched, no final modlist was accessed, and no game
  asset, private manifest, Address Library data, or proprietary binary was
  added to the repository.

## 2026-08-23 - Offline native REFR rotation integration

- Added the standalone C++ `native-refr-transform-f32-v1` implementation and
  integrated its exact matrix bits into normalized collision-reference
  placement. The core target's existing `-ffp-contract=off`/MSVC `/fp:strict`
  policy remains active, and the implementation adds explicit binary32
  volatile-store barriers at every promoted arithmetic boundary.
- Focused standard-tree builds used `cmake --build build/offline --parallel 4`
  for the placement and authoring-inventory targets; both focused CTests pass.
  Complete standard Release, pinned-LZ4 Release, and fresh standard Debug
  builds then passed 28/28 CTests each, always with at most four build/test
  jobs. Exact tests cover signed zero, the tiny threshold, normal reduction,
  noncommuting fixture bits, association-discriminator bits, bounded-domain
  rejection, transposed diagnostic placement, retained audit bits, and JSONL
  contract/convention fields. Full Python discovery passed 73/73; `compileall`,
  shell syntax, and `git diff --check` passed.
- A disposable optimized GCC parity harness compared the C++ implementation
  with the Python promotion oracle over deterministic seed `0x52454652`: 4,096
  random bounded angle triples plus five signed-zero/threshold/domain cases,
  for 4,101/4,101 exact status-and-matrix results. Its generated binary remains
  under ignored `build/`; no fixture or private input was persisted.
- No Skyrim process was launched, no final modlist was accessed, and no private
  capture, game asset, Address Library data, or proprietary binary was added.

## 2026-08-23 - Event-gated six-reference runtime closure

- Fresh pinned-container Debug (`build/refr-debug-cell-event`) and
  Release/NDEBUG (`build/refr-release-cell-event`) trees were configured with
  `BUILD_TESTING=ON`, the pinned shared dependency tree, manifest installation
  disabled, and no more than four parallel jobs. Both built all C++ test
  executables and `GrassOracle.dll`; incremental final-source rebuilds rebuilt
  the plugin after each runtime-driven correction. Container-side `ctest -N`
  registers four tests in both trees.
- The final Release DLL SHA-256 is
  `fb7aaf6a007e1945beeead8a2b7b3675d2f23103aeb39c837604a30e21bc70a0`.
  It exactly matched staged `build/GrassOracle.dll` before launch. The isolated
  runner verified the pinned executable, private Address Library, source and
  overlay plugin identities, used a fresh Proton prefix, and removed the
  runtime child after bounded cleanup.
- Three final-source captures' exact five-file owner-only manifests verified.
  Runner metadata reports complete launch, artifact preservation, cleanup, and
  finalization for each. Every schema-2 record is `ready` with six sorted
  samples, seven complete code ranges, all sample/code completeness booleans
  true, the full observation shape, and 54/54 exact comparator bits in one
  class. Their
  normalized semantic SHA-256 for all three is
  `e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`.
- Earlier development runs remained fail-closed while establishing the
  asynchronous boundary: immediate/global/cell-list selection found one
  persistent reference, while event-retained selection found all six before
  the final idempotent allowlist contract reached `ready`. No private log,
  runtime code bytes, game binary, Address Library data, or capture is tracked.
  No final modlist was accessed. The strict three-run analyzer reports exact
  semantic agreement and `promotion_gate=true`.

## 2026-08-23 - Clean-room f32 transform comparator validation

- This milestone changed only the Python summarizer/tests and documentation;
  no C++ rebuild was required. The comparator uses explicit binary32 barriers,
  bounded finite-lane checks, exact native matrix sequencing, and a separate
  non-promotable host-float64 diagnostic.
- Focused summarizer tests passed 11/11 and full Python discovery passed 73/73.
  `compileall`, shell syntax checks, and `git diff --check` passed. The
  existing pinned Windows Debug/Release plugin trees remain valid for this
  Python-only change; cross-built CTest execution remains unavailable without
  Wine.
- Existing approved archived run7--run9 records were consumed only through
  the explicit schema-1 migration/tooling boundary. Aggregate output was
  295 samples, `2655/2655` exact native matrix bits, `max_abs_error=0.0`,
  and `promotion_gate=false`; no raw values or private paths were emitted.
- No Skyrim process was launched; no runtime capture, final modlist, tracked
  private artifact, or promotion was produced.

## 2026-08-21 - Exact six-reference Tamriel fixture rebuild

- Fresh pinned-container Debug (`build/refr-debug-tamriel-final`) and
  Release/NDEBUG (`build/refr-release-tamriel-final`) trees were configured from the exact
  six-reference Tamriel fixture sources with `BUILD_TESTING=ON` and built with
  `--parallel 4`. Both compiled the plugin and Zydis-linked C++ tests using
  the existing pinned `vcpkg_installed` tree with manifest installation
  disabled. Debug used the disposable release-CRT project include because
  debug CRT import libraries are unavailable in the container.
- Debug used the established pinned-container command with
  `-B /work/build/refr-debug-tamriel-final`, `-DCMAKE_BUILD_TYPE=Debug`, the pinned
  vcpkg/toolchain/triplet settings, `-DCMAKE_PROJECT_INCLUDE=/work/build/refr-review-runtime.cmake`,
  `-DBUILD_TESTING=ON`, followed by
  `cmake --build /work/build/refr-debug-tamriel-final --parallel 4`. Release used
  the same command with `-B /work/build/refr-release-tamriel-final`,
  `-DCMAKE_BUILD_TYPE=Release`, and without the debug project include.
- The final selector correction was in `src/RefrTransform.cpp` at
  `2026-08-21 16:42:02.382569389 -0500`; the resulting Debug and Release
  `GrassOracle.dll` artifacts were at `16:42:11` and `16:42:13`, respectively.
  The control-flow test source set was unchanged and its final executables
  remained at `16:37:15` (Debug) and `16:37:28` (Release), each postdating its
  own source inputs. The latest summarizer test source was at
  `2026-08-21 16:36:57.312512721 -0500` and was covered by the Python checks.
- After the selector correction, the pinned container reran
  `cmake --build /work/build/refr-debug-tamriel-final --parallel 4` and
  `cmake --build /work/build/refr-release-tamriel-final --parallel 4`; both
  rebuilt the plugin successfully. The final C++ source/test edits therefore
  precede their relevant plugin/test artifacts.
- Strict native Zydis control-flow tests passed in normal and `-DNDEBUG`
  builds with `-Wall -Wextra -Wpedantic -Werror`. Each Windows tree registers
  four CTest targets; cross-built Windows tests remain non-runnable here
  because Wine is unavailable. Python discovery passed 70/70, including the
  exact fixture identity/sample-set tests; focused summarizer coverage passed
  8/8. `compileall`, shell syntax, and `git diff --check` passed.
- No Skyrim process, capture, private bytes/logs, final modlist, or promotion
  was accessed.

## 2026-08-21 - Direct tail-transfer closure final-source rebuild

- Fresh pinned-container Debug (`build/refr-debug-tail-final`) and
  Release/NDEBUG (`build/refr-release-tail-final`) trees were configured from
  the direct-tail
  closure sources with `BUILD_TESTING=ON` and built with no more than four
  parallel jobs. Both compiled the Zydis-linked control-flow test and the
  `GrassOracle.dll` plugin. The pinned container reused
  `build/refr-release-leaf/vcpkg_installed` with manifest installation
  disabled; no dependency or private files were changed. Debug used the
  disposable release-CRT project include because debug CRT import libraries
  are unavailable in the container.
- Exact Debug command: `podman run --rm --entrypoint bash -v
  "$PWD:/work:Z" grass-oracle-builder -lc 'set -euo pipefail; export
  VCPKG_MAX_CONCURRENCY=4; cmake -S /work -B /work/build/refr-debug-tail-final -G
  Ninja -DCMAKE_BUILD_TYPE=Debug
  -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
  -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake
  -DVCPKG_APPLOCAL_DEPS=OFF -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets
  -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux
  -DVCPKG_HOST_TRIPLET=x64-linux
  -DVCPKG_INSTALLED_DIR=/work/build/refr-release-leaf/vcpkg_installed
  -DVCPKG_MANIFEST_INSTALL=OFF
  -DCMAKE_PROJECT_INCLUDE=/work/build/refr-review-runtime.cmake
  -DBUILD_TESTING=ON; cmake --build /work/build/refr-debug-tail-final --parallel 4'`.
  Release used the same command with `refr-release-tail-final`,
  `-DCMAKE_BUILD_TYPE=Release`, and without
  `-DCMAKE_PROJECT_INCLUDE=/work/build/refr-review-runtime.cmake`.
- The latest C++ source/test was
  `tests/RefrTransformControlFlowTests.cpp` at
  `2026-08-21 15:52:22.703162928 -0500`. Debug control-flow and collision
  test artifacts were at `15:57:54`; Debug `GrassOracle.dll` was at
  `15:57:58`; Release test artifacts were at `15:58:07`; and Release
  `GrassOracle.dll` was at `15:58:12`. Every listed Windows artifact
  postdates the complete C++ source/test set. The later PE checker source and
  Python regression test edit at `16:03:57.321542820 -0500` was validated by
  the focused/full Python checks below; no C++ rebuild was needed.
- `ctest -N` registered four tests in each tree. The Windows test executables
  were not run because Wine is unavailable in this Linux container. The strict
  native control-flow test was compiled and executed against pinned Zydis
  4.1.1 with `-std=c++20 -Wall -Wextra -Wpedantic -Werror` and passed.
- Python discovery passed 69/69, including the exact expected PE interval and
  path-free CLI error contract tests. The focused PE checker suite passed 7/7.
  `compileall`, shell syntax checks, and `git diff --check`
  passed. No Skyrim process, capture, private bytes, final modlist, or
  proprietary artifact was accessed.

## 2026-08-21 - Third exact leaf-range post-edit rebuild (superseded)

- Fresh pinned-container Debug (`build/refr-debug-third`) and Release/NDEBUG
  (`build/refr-release-third`) trees were configured from the then-current
  third-envelope source edits with `BUILD_TESTING=ON` and built with
  `cmake --build ... --parallel 4`. The pinned container reused the existing
  Zydis/CommonLib `vcpkg_installed` tree at
  `build/refr-release-leaf/vcpkg_installed` with manifest installation
  disabled; no dependency or private files were changed. Debug used the
  disposable release-CRT project include because debug CRT import libraries
  are unavailable in the container.
- Successful configure/build commands used `cmake -S /work -B
  /work/build/refr-debug-third -G Ninja -DCMAKE_BUILD_TYPE=Debug
  -DCMAKE_TOOLCHAIN_FILE=/opt/vcpkg/scripts/buildsystems/vcpkg.cmake
  -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake
  -DVCPKG_APPLOCAL_DEPS=OFF -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets
  -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux -DVCPKG_HOST_TRIPLET=x64-linux
  -DVCPKG_INSTALLED_DIR=/work/build/refr-release-leaf/vcpkg_installed
  -DVCPKG_MANIFEST_INSTALL=OFF -DCMAKE_PROJECT_INCLUDE=/work/build/refr-review-runtime.cmake
  -DBUILD_TESTING=ON`, followed by `cmake --build
  /work/build/refr-debug-third --parallel 4`; Release used the same command
  with `refr-release-third` and `-DCMAKE_BUILD_TYPE=Release`, without the
  Debug CRT include.
- The latest relevant source was `tests/RefrTransformControlFlowTests.cpp`
  at `15:18:01.446673095 -0500`; the newest edited production source was
  `src/RefrTransformLeafRange.cpp` at `15:17:46.641813531 -0500`. All final
  artifacts postdate every relevant source: Debug tests at `15:22:38`, Debug
  `GrassOracle.dll` at `15:22:42`, Release tests at `15:22:51`/`15:22:52`,
  and Release `GrassOracle.dll` at `15:22:56` (all on 2026-08-21).
- Each tree registers four CTest targets. Cross-built Windows tests remain
  non-runnable without Wine; strict native Zydis tests and repository checks
  were rerun after the source edits.

## 2026-08-21 - Prior post-review Windows rebuild (superseded)

- Fresh pinned-container Debug (`build/refr-debug-final`) and Release/NDEBUG
  (`build/refr-release-final`) trees were configured from the current
  checkout with `BUILD_TESTING=ON` and built with `cmake --build ...
  --parallel 4`. The configure used the pinned container's existing
  Zydis-containing `vcpkg_installed` tree with manifest installation disabled;
  no dependency or source files were changed. Debug used the disposable
  release-CRT project include because the container lacks debug CRT import
  libraries.
- The effective configure/build commands were `cmake -S /work -B
  /work/build/refr-debug-final -G Ninja -DCMAKE_BUILD_TYPE=Debug
  -DCMAKE_TOOLCHAIN_FILE=/opt/vcpkg/scripts/buildsystems/vcpkg.cmake
  -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/work/cmake/windows-msvc-clang.cmake
  -DVCPKG_APPLOCAL_DEPS=OFF -DVCPKG_OVERLAY_TRIPLETS=/work/cmake/triplets
  -DVCPKG_TARGET_TRIPLET=x64-windows-clang-linux -DVCPKG_HOST_TRIPLET=x64-linux
  -DVCPKG_INSTALLED_DIR=/work/build/refr-release-leaf/vcpkg_installed
  -DVCPKG_MANIFEST_INSTALL=OFF -DCMAKE_PROJECT_INCLUDE=/work/build/refr-review-runtime.cmake
  -DBUILD_TESTING=ON` followed by `cmake --build
  /work/build/refr-debug-final --parallel 4`; Release used the same command
  with `refr-release-final` and `-DCMAKE_BUILD_TYPE=Release`, without the
  Debug CRT include.
- The final relevant source timestamp was
  `src/RefrTransformLeafRange.cpp` at `13:24:55.901828919 -0500`. All final
  plugin and test artifacts postdate it: Debug control-flow/collision tests
  at `13:38:48`/`13:38:48`, Debug `GrassOracle.dll` at `13:38:52`, Release
  control-flow/collision tests at `13:39:02`/`13:39:02`, and Release
  `GrassOracle.dll` at `13:39:07` (all on 2026-08-21).
- Each final tree registers four CTest targets. Cross-built Windows tests
  remain non-runnable here because Wine is unavailable; strict native Zydis
  tests and the repository checks were rerun after these builds.

## 2026-08-21 - Exact cfg01 leaf-range fallback (superseded build)

- An earlier pinned-container Debug (`build/refr-debug-leaf`) and Release/NDEBUG
  (`build/refr-release-leaf`) run configured trees with `BUILD_TESTING=ON`
  and built with no more than four jobs. Each compiled the plugin DLL,
  Zydis-linked control-flow tests, and the new pure leaf-range contract code.
  Debug used the disposable release-CRT project include because the container
  lacks debug CRT import libraries; no tracked workaround was added.
- Those artifacts predate the final source timestamps and are retained only as
  historical evidence; the final-source build evidence is in the post-review
  rebuild above.
- The strict native test now covers both exact allowlist pairs, target/start/
  end/spec mismatches, invalid ordering, cap, module/readability/executable/
  unwind-overlap rejection, and CFG escape/decode failure. Cross-built Windows
  tests remain non-runnable here because Wine is unavailable.
- No private cfg01 bytes were reread, no Skyrim process/capture/final modlist
  was accessed, and no promotion or proprietary artifact was produced.

## 2026-08-21 - Instruction-aware REFR review corrections

- Fresh pinned-container trees `build/refr-debug-review2` (Debug, using the
  disposable project-include `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL`
  override because debug CRT import libraries are absent) and
  `build/refr-release-review2` (Release/NDEBUG) were configured with
  `BUILD_TESTING=ON` and built with `cmake --build ... --parallel 4`. Each
  compiled `GrassOracle.dll` and both C++ test executables. Those artifacts
  are superseded for final-source evidence by the post-review rebuild above.
- Both fresh trees register four CTest targets. The cross-built Windows tests
  were not executed because Wine is unavailable; the final source was instead
  compiled and executed natively against official pinned Zydis 4.1.1 with
  `-Wall -Wextra -Wpedantic -Werror`, and the focused analyzer test passed.
  Coverage includes UD0/UD1, transaction/JRCXZ/LOOP metadata assumptions,
  exact unwind-entry review invariants in source, and both branch worklist
  orders for middle targets.
- Python discovery passed 67/67; `compileall`, shell syntax, and `git diff
  --check` passed. No retry02/private bytes were reread, and no Skyrim
  process, capture, final modlist, promotion, or proprietary artifact was
  accessed.

## 2026-08-21 - Instruction-boundary-aware native REFR analyzer

- The pinned container configured and built fresh root `BUILD_TESTING=ON`
  Debug (`build/refr-debug-zydis`) and Release/NDEBUG
  (`build/refr-release-zydis2`) trees with no more than four jobs. Both built
  the GrassOracle plugin and Zydis-linked control-flow and collision contract
  test executables; the Release tree also rebuilt `GrassOracle.dll` after the
  final analyzer changes. The initial Debug container lacks debug CRT import
  libraries, so the read-only validation used a disposable project-include
  override selecting the available release CRT; the project sources and test
  target still compiled as Debug. No tracked build workaround was added.
- The pinned container package install resolved `zycore 1.5.2` and Zydis
  `4.1.1#1` from vcpkg port tree
  `6851f43c4942dfc1a44c43336e8f2febf1775138`, and the plugin linked
  `Zydis::Zydis` successfully. Cross-built Windows test executables cannot run
  in this Linux container (Wine is unavailable); the same control-flow source
  was compiled and executed natively with strict `-Wall -Wextra -Wpedantic
  -Werror` against official Zydis v4.1.1 and passed.
- Focused C++ coverage now exercises straight-line/RET, the observed `EB 0A`,
  forward/backward branches, conditional dual paths, loops, direct-call
  extraction/in-range and duplicates, invalid/truncated/outside/middle edges,
  indirect/far/system transfers, unreachable unsafe bytes, immediate-data
  false positives, caps, and repeat determinism. Python discovery passed
  67/67; `compileall`, shell syntax, and `git diff --check` passed.
- No Skyrim process, final modlist, private retry bytes, new runtime capture,
  profile, Steam/Proton/Fluorine state, or proprietary artifact was accessed.
  Schema 2, capture isolation, promotion gates, and offline
  placement/collision/CGID behavior remain unchanged.

## 2026-08-21 - REFR runner finalization correction

- The shared runner finalizer now bounds wineserver shutdown, launcher
  graceful/TERM/KILL escalation, and reaping. It removes the dedicated runtime
  child only after exact cleanup is observed; otherwise it retains residue and
  returns nonzero. Signal/abnormal-exit paths use the same bounded route when
  initialized, while preflight refusal can emit truthful `not-launched`
  metadata.
- Metadata and `SHA256SUMS` use secure write plus readback/identity
  verification. The manifest contains exactly the existing expected top-level
  artifacts and excludes itself; `proton-logs` is optional diagnostic output
  outside the success manifest. No success is reported if either write,
  verification, required artifact, marker/schema, or cleanup gate fails.
- Executable fixture tests cover metadata/manifest write failure, missing
  artifacts, TERM/abnormal exit, hanging cleanup, exact manifest validation,
  and bounded Oracle discovery. No Skyrim launch or process action was made
  for this correction.

## 2026-08-21 - REFR runner finalization recovery and one valid retry

- The runner finalizer was hardened without changing native capture semantics:
  Gamescope output is redirected into the dedicated runtime child and allowed
  a bounded graceful-exit window after prefix shutdown; Oracle-log discovery
  is bounded/no-follow and accepts exactly one validated owner-only candidate;
  incomplete outcomes attempt safe diagnostic preservation, explicit metadata
  booleans, and an exact hash list of existing expected artifacts. Metadata and
  hash writes are now independently required and verified for success.
- Full Python discovery passed 60/60, focused containment passed 9/9, and
  shell syntax, compileall, and `git diff --check` passed. No offline or
  plugin rebuild was needed for this runner-only change.
- The first post-hardening invocation was refused when an unrelated Skyrim
  process appeared between read-only checks. It launched no game: the
  disposable owner-only runtime child created before refusal was removed by
  cleanup, leaving only the empty retained owner-only capture directory. After
  that process exited naturally, one new child was the sole actual game launch and completed with
  `capture_complete=true`, all artifact/completion/cleanup booleans true, and
  verified owner-only artifacts with no residual runtime child. Its normalized
  schema-2 record is `partial-code` with 295 samples and three ranges,
  `direct_callee_complete=true`, `sample_selection_complete=true`, and
  `control_flow_complete=false`; the target range is incomplete while both
  direct-callee ranges are complete. It was not sent to the strict three-run
  analyzer and does not promote native behavior.

## 2026-08-21 - Corrected-schema native REFR capture safe failure

- Preflight was clean at commit `32c7da4f8543a1fdd649a189ab812badbc7863a8`;
  pinned executable and Address Library hashes matched, and the container
  rebuilt the 0.3.43 plugin with at most four jobs. Focused REFR Python tests
  passed 12/12 and the runner's pre-existing-process guard was clear.
- One fresh isolated launch loaded the pinned executable and rebuilt plugin
  according to private diagnostics, but emitted no completion marker or
  schema-2 record within the bounded 120-second wait. The runner cleaned the
  isolated child/process and then failed closed because `gamescope.log` was
  absent while handling the incomplete capture.
- The attempt is invalid/non-evidence. The analyzer was not run because there
  were not three valid schema-2 runs; no normalized metrics, digest, candidate,
  or promotion result exists. No additional launches or offline matrix
  rebuilds were performed pending runner failure-path correction.

## 2026-08-21 - Native REFR review recovery

- Closed the corrected-schema/security review boundary without a live launch.
  The default analyzer rejects schema 1; the explicit
  `--legacy-schema-1-partial` command reproduces archived runs 7-9 as
  `inconclusive` with normalized SHA-256
  `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589` and a
  false promotion gate. Python discovery passed 56/56, the focused REFR
  Python tests passed 12/12, the direct C++ tests passed in both Debug and
  `-DNDEBUG` Release, shell syntax/bytecode checks passed, and
  `git diff --check` passed.
- A fresh root CMake `BUILD_TESTING=ON` host test tree (`build/refr-host-release3`)
  registered all four project CTest tests and executed them 4/4, including the
  new control-flow target. The isolated cleanup replacement simulation leaves
  both expected residue and the detected replacement/quarantine untouched.
- The standard offline and pinned-LZ4 matrices each built and passed 28/28
  CTest targets. The container plugin build passed and produced
  `GrassOracle-0.3.43.zip`.
- An unrelated Skyrim process was observed before a possible fresh capture;
  it was neither touched nor terminated. The archived schema-1 runs were only
  migrated in memory as partial evidence (normalized SHA-256
  `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`).

## 2026-08-20 - Native REFR transform probe boundary

- Bumped `GrassOracle` to `0.3.43`. The new opt-in
  `GRASS_ORACLE_MODE=refr-transform` path is isolated from default grass and
  collision modes, pins Skyrim 1.6.1170 and the private Address Library, and
  validates ID 19753's exact loaded unwind range before any call.
- Added the private runner and public-only three-run analyzer. Synthetic
  analyzer tests passed; they cover malformed/truncated/wrong-runtime/bad
  bounds, missing or duplicate/inconsistent runs, partial statuses, candidate
  Euler discrimination, negative/foreign bounds, and raw-code rejection.
- The archived three private repeats (`refr-transform-run7`, `run8`, `run9`)
  are schema-1 records with distinct process tokens, 295 samples, three
  legacy ranges, and identical legacy normalized semantic SHA-256
  `515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
  Range digests are stable at target RVAs `0x2E8890` (`728bf839a3572a75e65268fa5a459f73e1847d48c7adc55f635cb38d0909e301`),
  `0x3BF500` (`f717ad0a09b1fba4f7eb6b27a9375888034371355384684b853221118c33bcad`),
  and `0xD198C0` (`35ccf95db216c0cddd1689ca8d6813af698071231a0702b7c7ae5854ab5e4d65`).
  They contain Y-only, Z-only, identity, and noncommuting XYZ observations,
  but no X-only observation. In-memory conservative migration to schema 2
  sets control-flow completeness false and produces normalized semantic
  SHA-256 `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`.
  One matrix-equivalence class with two aliases remains admissible and no
  class has exact matrix-bit coverage; the gate is therefore false and no
  native transform is promoted or used to alter offline placement behavior.
- Validation passed with no more than four build jobs:

  ```text
  ./scripts/build-container.sh                                  # passed
  ./scripts/build-offline.sh                                   # 28/28 passed
  cmake --build build/offline-lz4 --parallel 4                  # passed
  ctest --test-dir build/offline-lz4 --output-on-failure        # 28/28 passed
  bash -n scripts/run-oracle-refr-transform-isolated.sh         # passed
  python3 -m unittest discover -s tests -p 'test_*.py' -v       # 53/53 passed
  git diff --check                                               # passed
  ```

- A fresh corrected-schema runtime repeat was not attempted: an unrelated
  Skyrim process was observed, and the runner must fail closed rather than
  touch or terminate it. The archived schema-1 runs can only be normalized as
  partial evidence because they do not contain the corrected control-flow
  completeness field.

## 2026-08-20 - Exact Soul Cairn missing-VHGT initializer

- Built `GrassOracle 0.3.42` and ran the isolated read-only capture against
  Skyrim `1.6.1170.0` using only
  `runtime/private/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin`
  (SHA-256
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`). The
  capture used private runs `captures/private/20260821T022421Z/` and
  `captures/private/20260821T022739Z/`; raw code/log artifacts are ignored and
  untracked. No final modlist, Steam/Fluorine profile, or unrelated Skyrim
  process was inspected or modified.
- The exact ID 18788 range was `0x2ACF00..0x2AD0E0` (`0x1E0` bytes). Complete
  direct-callee ranges established allocation, all four relative-height,
  packed-normal, color, percent, extents, coordinate, and base-height writes;
  see F-061 and the completed experiment for the evidence classification.
- Added and tested the exact four-record primary-LAND initialization guard.
  Source-plugin encoded FormIDs are accepted only when winning LAND/CELL/WRLD
  provenance is the canonical Dawnguard source, resolved WRLD is `001408`,
  effective DNAM bits are `0x00000000`, raw WNAM is `0x0000003C`, resolved
  parent is `Skyrim.esm:00003C`, PNAM is `0x0004`, and exact LAND/CELL/
  coordinate/layer/state/absent-plane conditions pass. Focused tests cover
  all four tuples, override/provenance/WRLD-state rejection, near-misses, and
  no-mutation failure behavior.
- Validation passed with no more than four build jobs:

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ctest --test-dir build/offline --output-on-failure               # 28/28 passed
  cmake --build build/offline-lz4 --parallel 4                     # passed
  ctest --test-dir build/offline-lz4 --output-on-failure           # 28/28 passed
  bash -n scripts/run-oracle-isolated.sh scripts/build.sh           # passed
  ```

- The five-master standard and pinned-LZ4 compile-plan runs both completed
  with 52,183 ready cells and zero failures. Standard totals were 110,357,625
  candidates, 19,517,021 instances, and 624,544,672 payload bytes. The four
  formerly `missing-height-data` cells now report ready with instances
  `4645,2436,14726,3238`; every placement field for the other 52,179 cells is
  unchanged against the pre-fix baseline. No output files were published.

## 2026-08-20 - Normalized NIF owner-space diagnostic

- Added `NifCollisionOwnerAttachment` and catalog root-to-owner path retention.
  The path and attachment limits are caller-narrowable; successful result and
  index storage reports use actual retained path, triangle, error, and digest
  capacities. The normalized convention is explicitly project-owned: row-major
  parent*local composition uses binary64 intermediates and final finite
  binary32 conversion. It does not claim native/runtime/world/scene/query
  readiness or clear serialized semantic blockers.
- Focused validation passed:

  ```text
  cmake --build build/offline --parallel 4 --target offline_nif_collision_owner_attachment_tests offline_nif_collision_asset_catalog_tests offline_collision_authoring_inventory_tests offline_nif_collision_asset_select
  ctest --test-dir build/offline --output-on-failure -R 'offline_nif_collision_asset_catalog_tests|offline_collision_authoring_inventory_tests|offline_nif_collision_owner_attachment_tests'
  ```

  The three focused tests passed. They cover exact catalog path parent/index
  retention and per-owner/aggregate caps; identity, translation, negative
  scale, noncommuting composition, AABB extrema, fixed canonical digest,
  binary64 overflow versus binary32 range overflow, post-conversion
  degeneracy, malformed paths, owner mismatch, empty geometry, transactional
  vector release, semantic blockers, and once-per-asset integration/storage.
  The private asset serializer is bounded to 512 MiB and emits a digest only
  for normalized-ready rows; default public schema-2 JSON remains unchanged.
  Final source extents are `offline/include/ogc/NifCollisionOwnerAttachment.h:1-210`,
  `offline/src/NifCollisionOwnerAttachment.cpp:1-746`,
  `offline/src/NifCollisionAssetCatalog.cpp:157-762`,
  `offline/tools/NifCollisionAssetSelect.cpp:1-970`,
  `offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
  `offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
  `offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

- Full validation passed in both configured trees with four jobs:

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ctest --test-dir build/offline --output-on-failure --parallel 4   # 26/26 passed
  cmake --build build/offline-lz4 --parallel 4                     # passed
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4 # 26/26 passed
  git diff --check                                                  # passed
  ```

  Both load-order CLIs accepted `--help` and `--version`. Both asset-select
  binaries rejected synthetic missing-plugin inputs before writing either
  opt-in private destination; the asset-select CLI constructs the normalized
  owner-space index only when `--private-manifest` is requested, so default
  public execution retains its prior failure/resource boundary. No game/
  mod/profile state or proprietary input was accessed.

## 2026-08-20 - Large-reference authoring audit

- Added the bounded occurrence-order audit, parser, CLI aggregate counters,
  and opt-in private numeric JSONL. Focused synthetic targets passed:

  ```text
  cmake --build build/offline --target offline_large_reference_audit_tests offline_load_order_scan_cli_tests offline_load_order_scan --parallel 4  # passed
  build/offline/offline_large_reference_audit_tests       # passed
  build/offline/offline_load_order_scan_cli_tests         # passed
  build/offline/offline_load_order_scan --help            # passed; trust/file bounds shown
  build/offline/offline_load_order_scan --version         # passed
  ```

- The audit tests cover source-order retention, same-definition duplicate
  grouping, missing placed/physical data, empty inputs, caller occurrence and
  group limits, independent dual non-live targets, a two-live-WRLD RNAM
  mismatch, a unique authoring match that retains native/runtime unknown bits,
  actual direct-CELL synthetic metadata and physical-found counter,
  retained-capacity/work preflight, and bounded JSON failure. The parser tests cover option forms, `--`,
  duplicate/missing/unknown errors, and help text. `ReadFile` catches bounded
  resize/read allocation and length failures. `SerializeLargeReferenceAuditJsonl`
  is factored into the core and covered for deterministic one-row JSONL shape,
  raw-control exclusion, and transactional narrow-limit failure. The factored
  `WriteLargeReferenceAuditJsonl` handoff test proves a failed serialization
  preserves an existing destination without invoking atomic replacement;
  allocation/length catch paths leave owned errors empty and use fixed caller
  fallbacks.
- Full matrices and process smokes passed:

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ctest --test-dir build/offline --output-on-failure --parallel 4   # 26/26 passed
  cmake --build build/offline-lz4 --parallel 4                     # passed
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4 # 26/26 passed
  ```

  Both trees accepted `--help`/`--version`; explicit private-audit process
  smokes rejected a missing plugin and created no private output. `git diff
  --check` passed. This milestone makes no native merge, attachment,
  world-transform, Havok/MOPP, or scene/query claim.

## 2026-08-20 - Collision authoring hardening correction

- Standard focused targets passed after the exclusive temporary-file and
  actual-capacity correction:

  ```text
  cmake --build build/offline --target offline_collision_authoring_inventory_tests offline_json_tests offline_nif_compressed_mesh_geometry_tests offline_private_output_tests offline_nif_collision_asset_select --parallel 4  # passed
  build/offline/offline_collision_authoring_inventory_tests  # passed
  build/offline/offline_json_tests                         # passed
  build/offline/offline_private_output_tests               # passed
  ```

  The geometry target also exited successfully without test output. The
  inventory tests cover two-ready-asset remaining budgets, actual vector/string
  capacities, and residual empty CMSD output; private-output tests cover
  exclusive existing-file/symlink collisions, replacement, alias rejection,
  and failed replacement cleanup.
- Private-output validation assumes each requested target is in a
  caller-controlled directory that untrusted concurrent actors cannot write or
  namespace-mutate. POSIX temporary files use mode 0600; Windows uses the
  process default/inherited DACL. The path-based writer intentionally does not
  claim post-create race resistance or directory-entry crash durability.
- Full matrices passed in both configured trees:

  ```text
  cmake --build build/offline --parallel 4       # passed
  ctest --test-dir build/offline --output-on-failure --parallel 4       # 23/23 passed
  cmake --build build/offline-lz4 --parallel 4   # passed
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4   # 23/23 passed
  ```
- CLI process smoke accepted both `--private-reference-manifest` and legacy
  `--private-manifest` in each tree before rejecting a deliberately missing
  plugin; no private output was created. `git diff --check` passed.
- This hardening confirms file-delivery and serializer properties only under
  that directory-trust precondition. It does not establish native path,
  attachment, transform, MOPP/Havok, or scene/query semantics.

## 2026-08-20 - Collision authoring/local-geometry inventory

- Scope: project-authored synthetic inventory and CLI diagnostics only. No
  proprietary assets, runtime captures, Skyrim process, world transforms, or
  native scene/query claims were introduced.
- Standard tree:

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ctest --test-dir build/offline --output-on-failure                # 23/23 passed
  ```

- Focused inventory target:

  ```text
  build/offline/offline_collision_authoring_inventory_tests          # passed
  ```

- Pinned-LZ4 tree:

  ```text
  cmake --build build/offline-lz4 --parallel 4                      # passed
  ctest --test-dir build/offline-lz4 --output-on-failure             # 23/23 passed
  ```

- `git diff --check` passed. Focused JSON and private-output targets passed in
  both trees. Process smokes accepted both `--private-reference-manifest` and
  legacy `--private-manifest` before rejecting a deliberately missing plugin;
  neither path created output. The CLI schema-2 aggregate diagnostic and the
  opt-in private reference JSONL path were compiled in both trees; private
  inventory output is not produced by default.

## 2026-08-20 - CMSD-local compressed-mesh geometry decoder

- Scope: synthetic/project-authored only. This change adds a parser-neutral
  adapter from `NifCompressedMeshDataRecord` to normalized local triangles. It does
  not read Skyrim, NIF assets, Havok/MOPP data, runtime captures, Steam,
  Proton, or private game state, and is not wired to the CLI, providers, or
  generation.
- The decoder independently caps aggregate geometry-relevant input work before
  deep scans (8,388,608 elements and 64 MiB by default), rejects non-sentinel
  chunk transforms/references, and returns an allocation-failure status without
  constructing an error string if owned result allocation fails.
- Standard Release matrix:

  ```text
  cmake -S offline -B build/offline -DCMAKE_BUILD_TYPE=Release   # passed
  cmake --build build/offline --parallel 4                       # passed
  ctest --test-dir build/offline --output-on-failure --parallel 4 # 19/19 passed
  ```

- Pinned-LZ4 configured matrix (existing `build/offline-lz4` tree):

  ```text
  cmake --build build/offline-lz4 --parallel 4                    # passed
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4 # 19/19 passed
  ```

- Focused target:

  ```text
  ctest --test-dir build/offline -R '^offline_nif_compressed_mesh_geometry_tests$' \
    --output-on-failure --parallel 4                              # 1/1 passed
  ```

- Warning-as-error policy remained enabled for the offline core. `git diff
  --check` passed, and the tracked-sensitive-artifact audit found no proprietary
  or private capture material in tracked or newly added files.

## 2026-08-20 - Normalized NGIO scene-query adapter

- Scope: synthetic, runtime-independent `GrassSceneQuery` adapter over bounded
  provider facts. It is not wired as the production default and does not read
  Skyrim, NIF, Havok, MOPP, Steam, Proton, or private capture inputs.
- Implementation: owner/active CELL role separation, source-visible ordinary
  and cliff state transitions, strict deterministic hit reduction, owned
  settings, sorted bounded metadata, unknown-by-default policies, and explicit
  native/provider-equivalence boundaries. Source anchors are pinned in
  `docs/SOURCES.md` and `docs/research/ngio-offline-scene-query.md`.
- Validation commands and results:

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ./build/offline/offline_ngio_collision_scene_query_tests         # passed
  ctest --test-dir build/offline --parallel 4 --output-on-failure   # 18/18 passed
  git diff --check                                                  # passed
  ```

- Combined repository validation: ownership census (17), capture-window (9),
  decoder (8), collision summarizer (5), and PE checker (5) Python tests all
  passed; collision-mode, observer-lifecycle, and ownership-cleanup shell tests
  passed; the C++ collision-probe contract passed; `bash -n` passed for the
  changed/new shell scripts; `py_compile` passed for changed/new Python files;
  the existing private final6 exact-three summaries both passed
  (`agreement:true`, `runs:3`). A tracked-artifact audit found no proprietary
  executable, library, archive, capture, or game asset. Generated
  `tests/__pycache__` and `tools/__pycache__` directories were enumerated and
  removed after validation.

## 2026-08-20 - Normalized collision scene provider ray adapter

- Scope: synthetic normalized triangles and explicit body metadata only. The
  provider is not wired to the CLI, BaseLandCompiler, asset catalog, NIF,
  Havok, MOPP, Skyrim, Steam, Proton, or private captures. It owns all scene
  inputs, distinguishes unknown from explicit empty scenes, and exposes a
  deterministic ray-only `NgioCollisionSceneProvider` implementation.
- Standard offline validation:

  ```text
  cmake -S offline -B build/offline                         # passed
  cmake --build build/offline --parallel 4                  # passed
  ./build/offline/offline_normalized_collision_scene_provider_tests # passed
  ctest --test-dir build/offline --parallel 4 --output-on-failure # 20/20 passed
  git diff --check                                          # passed
  ```

- Existing pinned-LZ4 tree validation:

  ```text
  cmake -S offline -B build/offline-lz4                    # passed
  cmake --build build/offline-lz4 --parallel 4              # passed
  ctest --test-dir build/offline-lz4 --parallel 4 --output-on-failure # 20/20 passed
  ```

- Focused coverage includes all-or-nothing build rollback, deep ownership,
  canonical shuffled input, malformed and duplicate metadata, bounded query
  workspace/resource failures, exact hit/body/collector ordering, unknown
  versus explicit empty scenes, unsupported phantom/texture/visual operations,
  owner/active scene routing through the NGIO state machine, and 2,000 stable
  repeated queries. The normalized inclusive/two-sided policy is explicit
  project convention only; native primitive and engine equivalence remain
  Unknown. Source pins are NGIO-NG
  `cae68b63291b221dc79d36dc2751da35735c3ed6` and CommonLibSSE-NG
  `b93280e832f263dbef44e44cbe2936622a02f91a`.

## 2026-08-20 - Metadata-only isolated process ownership census

- Scope: one post-fix metadata-only ownership diagnostic for the exact scaled
  collision input, using the explicit runner mode:

  ```text
  scripts/run-oracle-collision-isolated.sh PRIVATE-MESH-PATH PRIVATE-CAPTURE-DIRECTORY --diagnose-process-ownership
  ```

  The private model path is intentionally omitted. This mode is mutually
  exclusive with `--capture-loaded-window`; it does not open process memory,
  read code bytes, disassemble, or invoke a second observer. It verifies the
  hashed overlay executable and device/inode identity, exact offset-zero image
  mapping, PE target containment, canonical Proton prefix variables, and
  launcher UID/start-time/pidfd identity. It samples bounded global process
  metadata and writes only normalized private ownership metadata.
- Two pre-fix disposable launches, `ownership-census-01` and
  `ownership-census-02`, reached the collision completion marker but failed
  before census metadata: the first treated an unrelated deleted map as fatal;
  the second rejected an unrelated map with an out-of-range (>uint32) offset
  outside the per-process churn boundary. They are retained as invalid implementation
  diagnostics, not process-ownership evidence. No memory read or code artifact
  occurred in either run.
- The one post-fix run, `ownership-census-03`, exited successfully and wrote
  `ProcessOwnership.json`. Its redacted aggregate was:

  ```json
  {"status":"no-exact-match","sample_count":173,"scan_capped":false,"exact_image_observations":0,"exact_prefix_observations":0,"candidate_observations":0,"churn_count":4157,"relations_stable":false}
  ```

  No exact overlay image/prefix process was observed, so no descendant,
  process-group, session, cgroup, or parent-chain relation was available.
  `ProcessOwnership.json` contains no raw paths, environment, command line, or
  process-memory bytes. The explicit runtime directory was cleaned by the
  runner; the three private capture children remain ignored evidence.
- The current implementation now bounds each sample's streamed PID/thread/
  child queue, map bytes/entries, metadata bytes, and deadline. This hardening
  was not used by the historical `ownership-census-03` run; that result remains
  the exact old-implementation evidence above and was not rewritten or rerun.
  A complete scan with no match remains `no-exact-match`; a sample/resource
  cap is explicitly inconclusive and does not publish a misleading no-match.
  The runner now separates observer-artifact readiness from final success:
  `ProcessOwnership.json` is removed on abnormal trap/exit until the final
  hashes and disposable-runtime cleanup complete. The runner-level synthetic
  trap/state test publishes metadata, marks the observer ready, sends TERM,
  reaps the observer, and verifies the metadata is removed.
- Focused commands and results:

  ```text
  python3 tests/test_diagnose_process_ownership.py       # 17 passed
  python3 tests/test_capture_process_window.py           # 9 passed
  bash tests/test_oracle_collision_modes.sh              # passed
  bash tests/test_observer_process_lifecycle.sh          # passed
  bash tests/test_oracle_ownership_cleanup.sh             # passed (runner-level abnormal trap/state)
  python3 tests/test_summarize_collision_capture.py     # 5 passed
  python3 tests/test_check_pe_runtime_functions.py       # 5 passed
  bash -n scripts/run-oracle-collision-isolated.sh scripts/observer-process-lifecycle.sh \
    tests/test_oracle_collision_modes.sh tests/test_oracle_ownership_cleanup.sh
  ```

## 2026-08-20 - Runner-contained loaded-window attempt

- Scope: external observer only; no GrassOracle source/version change and no
  plugin raw-code output capability. The target was the exact scaled
  `GetContainer` leaf RVA `0x0B21760`, with a fixed 4096-byte maximum window.
  Immediately after spawn the runner records and passes the launcher's expected
  UID/start-time. The observer retains a root pidfd where available and
  revalidates that root across every bounded process/thread traversal. It also
  requires both Proton prefix variables when a prefix is supplied, verifies
  candidate and executable device/inode plus SHA-256 identity before/after
  reading, uses a positive decoder allowlist, and publishes through held private
  directory FDs with fsync/rollback. Observer termination is bounded TERM,
  grace polling, KILL if needed, then wait.
- The opt-in command shape was:

  ```text
  scripts/run-oracle-collision-isolated.sh PRIVATE-MESH-PATH PRIVATE-CAPTURE-DIRECTORY --capture-loaded-window
  ```

  The private model path and capture roots are intentionally omitted from this
  public report. The controlled retry used one selected input; no second-input
  runtime claim was made. The historical pre-hardening runner supplied the
  observer only a launcher PID, canonical overlay image/root, fresh Proton
  prefix root, audited executable SHA-256, target RVA, and private capture
  child. The current runner additionally passes the launcher's expected UID and
  start-time immediately after spawn and retains a root pidfd where available;
  the three `final7-0-*` records below predate those protections.
- The three sequential `final7-0-01`, `final7-0-02`, and `final7-0-03`
  attempts predate the hardening above and are invalid/non-evidence. They
  reached the collision completion marker but failed closed before producing an
  artifact. Two retained the following observer error (the third error file
  was empty during runner teardown):

  ```text
  external loaded-window capture failed: expected one descendant image process, found 0
  ```

- Exit outcome for the historical attempts: collision probe completed, external
  capture failed; no `LoadedCodeWindow.json` or `loaded-window-00B21760.bin` was
  created. No process memory was read, so there is no window SHA-256, decoded
  instruction digest, or complete-leaf result to report.
- One fresh post-hardening retry (`final7-hardened-01`) reached the collision
  completion marker and exited with the same explicit observer diagnostic:

  ```text
  external loaded-window capture failed: expected one descendant image process, found 0
  ```

  It produced no artifact or metadata. The runner terminated and waited for the
  observer; the explicit disposable runtime/process target was cleaned after
  the run. It did not substitute a global name match for the runner-owned
  descendant/overlay identity gate.
- Focused synthetic commands and results:

  ```text
  g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc src/CollisionProbeContract.cpp tests/CollisionProbeContractTests.cpp -o /tmp/grass_oracle_collision_probe_contract_tests && /tmp/grass_oracle_collision_probe_contract_tests # passed
  python3 tests/test_capture_process_window.py       # 9 passed
  python3 tests/test_analyze_loaded_window.py       # 8 passed
  bash tests/test_observer_process_lifecycle.sh      # passed
  python3 tests/test_summarize_collision_capture.py # 5 passed
  python3 tests/test_check_pe_runtime_functions.py   # 5 passed
  python3 -m py_compile tools/capture_process_window.py tools/analyze_loaded_window.py tools/summarize_collision_capture.py tools/check_pe_runtime_functions.py
  find tools tests -type f -path '*/__pycache__/*' -print -delete
  bash -n scripts/run-oracle-collision-isolated.sh scripts/observer-process-lifecycle.sh scripts/build.sh tests/test_observer_process_lifecycle.sh
  git diff --check
  ```

  Result: host contract reported `All collision probe contract tests passed`;
  the observer/decoder/summarizer/PE Python suites passed (27 tests total), and
  the TERM-ignoring observer lifecycle regression passed; syntax, bytecode cleanup,
  and whitespace checks passed. No build was required because the
  plugin source and version were unchanged. The two new tools are private/raw-
  input consumers only and do not add proprietary files to the repository.

## GrassOracle 0.3.41 loaded-code boundary packet

- Date: 2026-08-20
- Build command: `./scripts/build-container.sh` (the project script configures
  the pinned container and builds with `--parallel 4`). Result: **passed**;
  package emitted as `dist/GrassOracle-0.3.41.zip`. The current artifact hashes
  are DLL
  `1577d5144ae2328bb3d6281cb52fdb05a43f456afeade66322ac803ce2e33e3a` and ZIP
  `2c1c1cdeb100120e428ce4b3ed021ae450df50a97a4aba08edc1fccaf89856da`.
  The cross-toolchain prints its existing unused `/Zc:preprocessor` argument
  warning; no project warning-as-error failure occurred.
- Focused checks:

  ```text
  g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc \
    src/CollisionProbeContract.cpp tests/CollisionProbeContractTests.cpp \
    -o /tmp/grass_oracle_collision_probe_contract_tests && \
    /tmp/grass_oracle_collision_probe_contract_tests
  python3 tests/test_summarize_collision_capture.py
  python3 tests/test_check_pe_runtime_functions.py
  python3 -m py_compile tools/summarize_collision_capture.py tools/check_pe_runtime_functions.py
  bash -n scripts/run-oracle-collision-isolated.sh scripts/build.sh
  git diff --check
  ```

  Result: **passed** — the C++ contract reports `All collision probe contract
  tests passed`; the summarizer reports 5 tests passed and the PE checker
  reports 5 tests passed; syntax and whitespace checks pass. The generated
  Python bytecode was removed after validation.
- The source/overlay plugin SHA-256 used by the selected final6 capture runs was
  independently recorded in each
  selected private capture manifest as
  `161cddee6ad07bd57087f8e0618204b91afbef0aa53cf105a4fa1d0896c66e57`; this is
  distinct from the historical 0.3.40 final5 capture-build hash recorded
  below. The audited Address Library source/overlay hash remained
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
- The bounded private capture commands were run sequentially with the existing
  hardened runner for the two already selected private inputs. Nine final6
  directory attempts are accounted for: `final6-0-01` is the one
  unselected/failed-diagnostic group-0 attempt from before range-failure
  preservation (no manifest); `final6-0-02/04/05` and
  `final6-1-01/03/04` are the six selected exact-three records; and
  `final6-0-03` plus `final6-1-02` are the two completed records excluded for
  divergent `collision_flags`. Thus eight attempts completed with manifests,
  six are used for exact-three comparison, and no excluded evidence is hidden:

  ```text
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-code-final6-0-02/GrassOracle.log \
    captures/private/20260820-nif-collision-code-final6-0-04/GrassOracle.log \
    captures/private/20260820-nif-collision-code-final6-0-05/GrassOracle.log \
    >/tmp/collision-final6-0-summary.json
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-code-final6-1-01/GrassOracle.log \
    captures/private/20260820-nif-collision-code-final6-1-03/GrassOracle.log \
    captures/private/20260820-nif-collision-code-final6-1-04/GrassOracle.log \
    >/tmp/collision-final6-1-summary.json
  jq -e '.agreement == true and .runs == 3' \
    /tmp/collision-final6-0-summary.json \
    /tmp/collision-final6-1-summary.json
  ```

  Result: **passed** for both groups. Both groups were `unsupported-type`,
  had an empty loaded-code range list, and retained no child/layout evidence.
  The normalized-summary SHA-256 values were
  `9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a` and
  `85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`.
  Other current attempts with a differing diagnostic `collision_flags` were
  excluded by the exact-three policy; no disagreement was hidden.
- Extracting each selected log's single capture object by stripping the
  timestamped logger prefix and running
  `jq -e 'select(.schema == 4 and .event == "collision-loader-capture" and
  .status == "unsupported-type")'` passed for all six selected records:

  ```text
  for f in captures/private/20260820-nif-collision-code-final6-0-02/GrassOracle.log \
           captures/private/20260820-nif-collision-code-final6-0-04/GrassOracle.log \
           captures/private/20260820-nif-collision-code-final6-0-05/GrassOracle.log \
           captures/private/20260820-nif-collision-code-final6-1-01/GrassOracle.log \
           captures/private/20260820-nif-collision-code-final6-1-03/GrassOracle.log \
           captures/private/20260820-nif-collision-code-final6-1-04/GrassOracle.log; do
    sed -n 's/^.* \({"schema":.*\)$/\1/p' "$f" |
      jq -e 'select(.schema == 4 and .event == "collision-loader-capture" and .status == "unsupported-type")' >/dev/null
  done
  ```
- The plugin has no raw-code output path: `raw_dump_written` is permanently
  `false`, the runner has no dump-directory/env/hash plumbing, and no loaded
  code bytes were written. The proven
  GetContainer target RVA `0x0B21760` had no `RtlLookupFunctionEntry` range;
  the audited PE `.pdata` parser also found no entry covering it. The exact
  bounded parser command was
  `python3 tools/check_pe_runtime_functions.py 'Skyrim Special Edition/SkyrimSE.exe' --target-rva 0xB21760`
  and reported `pdata_entries=120080`,
  `target_rva=0xb21760`, `covering_entries=0` (exception directory RVA
  `0x35F2000`, size `1440960`). The returned container vtable
  was not retained as an in-module identity in these final runs. This is an
  evidence boundary, not a layout/ownership result.
- Static/runtime checks used only the audited repository-local Skyrim image and
  the existing isolated runner. No Skyrim modlist scan, live profile, Steam or
  Fluorine prefix, raw code bytes, proprietary capture, or model path was
  added to the repository.

## GrassOracle 0.3.40 scaled-shape boundary and static evidence

- Date: 2026-08-20
- The reconciled 0.3.40 probe build was produced with
  `./scripts/build-container.sh` using the pinned container and `--parallel 4`.
  It completed successfully and emitted `build/GrassOracle-0.3.40.zip`.
  The reconciled artifact hashes are DLL
  `225f6f9479cc748efc45df26780826369b7d7cc43725c4a1d8d9980466e85083` and
  ZIP
  `3091e7fa6983008181c554f23116adc5a991f70c4f94b6b28a1e16829d1519f4`.
  The six final5 capture manifests independently bind the same capture-build
  source/overlay `GrassOracle.dll` SHA-256
  `7f6cd77a7d3a53b8b76608fc5c000f88dc4888bff48ac1ffa0ad9e744b2ae2d6`.
  This is the plugin hash used by those private captures and is distinct from
  the reconciled artifact hashes above.
  The pinned cross-toolchain prints its existing unused `/Zc:preprocessor`
  argument warning; no project warning-as-error failure occurred.
- Static verification commands:

  ```text
  sha256sum 'Skyrim Special Edition/SkyrimSE.exe'
  objdump -h 'Skyrim Special Edition/SkyrimSE.exe'
  objdump -s --start-address=0x1419f2438 --stop-address=0x1419f2538 \
    'Skyrim Special Edition/SkyrimSE.exe'
  ```

  Result: **passed**. The executable hash is
  `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
  RVA `0x19f2438` is in `.rdata`, and the 15 pointer entries map to the
  bounded target list recorded in the research log. The first 14 targets map
  to `.text`; the final `0x1bc85f8` maps to `.rdata` and is the observed
  non-executable prefix terminator.
- A bounded Python PE/RVA parser independently checked the COL at
  `0x1bc8550`, type descriptor at `0x20ca3d8`, class hierarchy at `0x1bc8578`,
  and all seven base names/PMD values. Read-only target inspection at the
  target RVAs yielded packed/invalid instruction streams, so no constructor,
  destructor, allocation-size, child-offset, or ownership claim is made.
  No executable bytes or private disassembly were added to the repository.
- Focused host checks, run after the source reconciliation:

  ```text
  g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc \
    src/CollisionProbeContract.cpp tests/CollisionProbeContractTests.cpp \
    -o /tmp/grass_oracle_collision_probe_contract_tests && \
    /tmp/grass_oracle_collision_probe_contract_tests
  python3 tests/test_summarize_collision_capture.py
  python3 -m py_compile tools/summarize_collision_capture.py
  bash -n scripts/run-oracle-collision-isolated.sh scripts/build.sh
  ```

  Result: **passed** — the C++ contract tests report
  `All collision probe contract tests passed`; Python reports 5 tests passed;
  shell syntax and Python syntax checks pass. The pinned cross-toolchain emits
  only its existing unused `/Zc:preprocessor` warning; no project
  warning-as-error failure occurred.
- The six existing final boundary captures were not rerun because the source
  reconciliation only removed an unexecuted child-read path; their emitted
  unmatched-container records remain schema-compatible. Exact-three
  summarizer commands were rerun for both groups and `jq -e
  '.agreement == true and .runs == 3'` passed for each. Both groups remained
  `unsupported-type`, with diagnostic/normalized-summary digests:

  | Group | Runs | Status | Diagnostic digest | Normalized summary digest |
  |---|---:|---|---|---|
  | Boundary input 0 | 3 | `unsupported-type` | `c0eb0da079623726864dc62305dafe93126a2707d284f489915b2d0f2b4b5d5a` | `05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` |
  | Boundary input 1 | 3 | `unsupported-type` | `a7995dada0119694709ee0f6b9585f4b7ddfc994e7620396047ef8f6337265e1` | `2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791` |

  The exact commands were:

  ```text
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-boundary-final5-0-08/GrassOracle.log \
    captures/private/20260820-nif-collision-boundary-final5-0-09/GrassOracle.log \
    captures/private/20260820-nif-collision-boundary-final5-0-10/GrassOracle.log \
    >/tmp/boundary-group0-summary.json
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-boundary-final5-1-01/GrassOracle.log \
    captures/private/20260820-nif-collision-boundary-final5-1-02/GrassOracle.log \
    captures/private/20260820-nif-collision-boundary-final5-1-03/GrassOracle.log \
    >/tmp/boundary-group1-summary.json
  jq -e '.agreement == true and .runs == 3' \
    /tmp/boundary-group0-summary.json /tmp/boundary-group1-summary.json
  ```

  `jq` returned `true` for both files. The private inputs remain ignored; no
  model paths or raw bytes were published.
- This checkpoint did not launch Skyrim or access any mod-manager/profile path.
  No offline matrix was rerun because only the GrassOracle source, focused
  tests, and research documentation changed; the pinned container build and
  host warning-as-error checks passed.

## GrassOracle 0.3.39 direct-Demand native MOPP identity capture

- Date: 2026-08-20
- Build command: `scripts/build-container.sh`
- Result: successful four-job pinned-container cross-build; package emitted as
  `dist/GrassOracle-0.3.39.zip`. The project warning-as-error build was clean;
  the pinned `clang-cl` toolchain still prints its existing non-project
  `/Zc:preprocessor` unused-argument warning. The rebuilt package SHA-256 is
  `b30ebf52429c0a0e75f07b8dd0f15e3b062ef781017569eae2e002872f66e4e8`, and
  the rebuilt `build/GrassOracle.dll` SHA-256 is
  `7c30228f739daf59305181227d59af0fab22ff600b27c34bd0e21adbaa8e3c62`.
- Focused project-authored checks:

  ```text
  g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc \
    src/CollisionProbeContract.cpp tests/CollisionProbeContractTests.cpp \
    -o /tmp/grass_oracle_collision_probe_contract_tests && \
    /tmp/grass_oracle_collision_probe_contract_tests
  python3 tests/test_summarize_collision_capture.py
  python3 -m py_compile tools/summarize_collision_capture.py
  bash -n scripts/run-oracle-collision-isolated.sh scripts/build.sh
  ```

  Result: **passed** — the C++ contract tests report `All collision probe
  contract tests passed`; Python reports 4 tests passed; syntax/bytecode checks
  pass. The cross-build's Windows test executable cannot run in the Linux
  container without Wine, so the identical test sources were executed with
  the host C++ command above.
- A fresh pinned-container `BUILD_TESTING=ON` configure and
  `cmake --build /work/build-test --target
  grass_oracle_collision_probe_contract_tests --parallel 4` also passed,
  compiling and linking `grass_oracle_collision_probe_contract_tests.exe`.
  Its CTest invocation was not used because the Linux container has no PE
  emulator; the host execution above is the passing test run.
- The final strict-RTTI private runtime groups were
  `captures/private/20260820-nif-collision-identity-final4-0-01..03` and
  `captures/private/20260820-nif-collision-identity-final4-1-01..03`. These six
  repetitions were sequential fresh isolated processes, three per operator-
  supplied private input; all runner invocations exited **0** and all captures
  were `unsupported-type`. Those final4 captures verified source/overlay
  plugin SHA-256
  `5d1babd0f1920eac892a9f9aaa9d8b354dca345bf3bddfa86da7b307f3a798d0`; the
  rebuild reported above is a later artifact-only validation. A prior
  post-hardening group-0 capture,
  `final2-0-03`, was retained as an invalid repeat because its diagnostic
  `collision_flags` differed; it was excluded from exact-three summarization
  and mapping claims. The verified Address Library source/overlay SHA-256 was
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
- Both input groups independently passed the exact-three summarizer. Every
  run repeated runtime shape type `10` (`kMOPP`), module-relative vtable RVA
  `0x19f2438`, exact `hkScaledMoppBvTreeShape` identity (AE ID `240701`),
  vtable-target digest
  `e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, RTTI
  type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI
  base descriptors. The group diagnostic/normalized-summary digests were:

  | Group | Runs | Status | Diagnostic digest | Normalized summary digest |
  |---|---:|---|---|---|
  | Private input 0 (01, 02, 03) | 3 | `unsupported-type` | `838e928ed6d688293766d830b7e8cbebaf59df44e2ccaa058c9eb28b6448a880` | `229895ac1b423dbdf6b940420868da891a39e49b45c975d0d38354a50432cb3b` |
  | Private input 1 (01, 02, 03) | 3 | `unsupported-type` | `8f4e0a417ace1b00ec77ebe86c20f17bd7479522343d90ba4bfc5d3a12020397` | `a1318e927fc99ebfacc00de70b2b5c467b7096fb2593da6e80b592713b3bf989` |

  The first digest in each row is the diagnostic digest and the second is the
  independent normalized-summary digest. Both groups retained an unattached
  one-owner partial graph. No scaled-shape fields, MOPP bytes, compressed mesh,
  triangles, queries, or loader conversion mapping were claimed. No offline
  matrix was rerun because only GrassOracle/plugin, runner, tests, and docs
  changed.
- Exact final summarizer commands were:

  ```text
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-identity-final4-0-01/GrassOracle.log \
    captures/private/20260820-nif-collision-identity-final4-0-02/GrassOracle.log \
    captures/private/20260820-nif-collision-identity-final4-0-03/GrassOracle.log \
    >/tmp/collision-identity-final4-0.json
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-identity-final4-1-01/GrassOracle.log \
    captures/private/20260820-nif-collision-identity-final4-1-02/GrassOracle.log \
    captures/private/20260820-nif-collision-identity-final4-1-03/GrassOracle.log \
    >/tmp/collision-identity-final4-1.json
  jq -e '.agreement == true and .runs == 3' \
    /tmp/collision-identity-final4-0.json \
    /tmp/collision-identity-final4-1.json
  ```

  Result: **passed** for both final groups. The earlier invalid repeat failed
  closed as `collision capture semantic digests disagree`; a separate private
  bounded comparison identified its changed `collision_flags`.
- `git diff --check` and sensitive-file audits passed after documentation
  finalization. Private captures remain ignored; no proprietary bytes, raw
  captures, or model paths are tracked.

## GrassOracle 0.3.38 direct-Demand collision-loader probe

- Date: 2026-08-20
- Build command: `scripts/build-container.sh`
- Result: successful four-job cross-build; package emitted as
  `dist/GrassOracle-0.3.38.zip`. No project warning or error occurred under
  the warning-as-error policy; the pinned `clang-cl` toolchain still prints its
  existing non-project `/Zc:preprocessor` unused-argument warning.
- Focused synthetic contract command:

  ```text
  g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc \
    src/CollisionProbeContract.cpp tests/CollisionProbeContractTests.cpp \
    -o /tmp/grass_oracle_collision_probe_contract_tests && \
    /tmp/grass_oracle_collision_probe_contract_tests
  ```

  Result: **passed** — `All collision probe contract tests passed`.
- Focused Python summarizer command:

  ```text
  python3 tests/test_summarize_collision_capture.py
  ```

  Result: **passed** — 4 tests covering successful three-run agreement,
  missing/malformed/truncated records, forged identical digests, and differing
  statuses/digests, including structurally empty partial arrays. The
  summarizer now requires exactly three logs, rejects statuses outside the
  experiment policy, compares normalized fields independently of plugin-
  supplied digests, and emits no model paths.
- The same pinned container was configured with `-DBUILD_TESTING=ON`; the
  dedicated `grass_oracle_collision_probe_contract_tests` target compiled and
  linked successfully with four-job limits. Its CTest launcher cannot execute
  the resulting Windows PE in the Linux build container because no Wine or
  cross-compiling emulator is configured. The host C++ command above is the
  passing execution of the identical project-authored test sources.
- Script/tool checks:

  ```text
  bash -n scripts/run-oracle-collision-isolated.sh scripts/build.sh
  python3 -m py_compile tools/summarize_collision_capture.py
  # Extract the one prefixed capture object from each private log, then jq-validate it.
  for log in \
      captures/private/20260820-nif-collision-loader-windhelm-deferred-*/GrassOracle.log \
      captures/private/20260820-nif-collision-loader-norsec-deferred-*/GrassOracle.log; do
      rg -o '\{"schema":1,"event":"collision-loader-capture".*\}' "$log" |
        jq -e 'select(.schema == 1 and .event == "collision-loader-capture")' >/dev/null
  done
  ```

  Result: **passed**; all six final records were accepted by `jq`.
- Controlled runtime procedure: the runner was invoked once per operator-
  supplied private manifest input for run IDs `01`, `02`, and `03`, sequentially,
  with a fresh dedicated prefix/overlay and capture directory each time. The
  current runner verifies source/overlay plugin and Address Library hashes,
  canonical prefix/Documents containment, and rejects `ready` evidence. The six
  recorded invocations used the earlier runner revision (which already verified
  executable/Address Library hashes); these safety-only gates do not change
  probe semantics. All six recorded invocations exited **0**. The
  path-to-manifest correspondence is an operator assertion; selected model
  paths and raw logs remain only under ignored `captures/private/` directories.
- Normalized capture results:

  ```text
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-loader-windhelm-deferred-01/GrassOracle.log \
    captures/private/20260820-nif-collision-loader-windhelm-deferred-02/GrassOracle.log \
    captures/private/20260820-nif-collision-loader-windhelm-deferred-03/GrassOracle.log \
    > /tmp/windhelm-summary-final.json
  python3 tools/summarize_collision_capture.py \
    captures/private/20260820-nif-collision-loader-norsec-deferred-01/GrassOracle.log \
    captures/private/20260820-nif-collision-loader-norsec-deferred-02/GrassOracle.log \
    captures/private/20260820-nif-collision-loader-norsec-deferred-03/GrassOracle.log \
    > /tmp/norsec-summary-final.json
  jq -e '.agreement == true and .runs == 3' /tmp/windhelm-summary-final.json \
    /tmp/norsec-summary-final.json
  ```

  Result: **passed**; both groups remained `unsupported-type` with three-run
  agreement and unchanged diagnostic/normalized-summary digests:
  `29bad40cdfeefafba9123101b219b3e1e16e71493836379a4e85cad37ebfbc25` /
  `58b866e24c4dcbcf983e6a31bf462b80b1ff3fe7f8df43aeeceb3cf8b46a5db7` and
  `09b8cf076da24a8d53b5c74199ba00c510b10e082c8d7597e2951f98f34c7031` /
  `aa6fe1acec289827b8f87df3c965da3de52594433acaf0899a2294540cb67368`.

  | Group | Runs | Status | Diagnostic digest | Summary digest |
  |---|---:|---|---|---|
  | Selected A | 3 | `unsupported-type` | `29bad40cdfeefafba9123101b219b3e1e16e71493836379a4e85cad37ebfbc25` | `58b866e24c4dcbcf983e6a31bf462b80b1ff3fe7f8df43aeeceb3cf8b46a5db7` |
  | Selected B | 3 | `unsupported-type` | `09b8cf076da24a8d53b5c74199ba00c510b10e082c8d7597e2951f98f34c7031` | `aa6fe1acec289827b8f87df3c965da3de52594433acaf0899a2294540cb67368` |

  Both groups reported one scene object/owner, an exact `hkpRigidBody`
  wrapper, null body-world evidence, runtime root shape type `10` (`kMOPP`),
  and no link-complete MOPP-child/compressed-mesh result. The probe therefore
  made no native conversion claim. No full offline matrix was rerun because
  `offline/` sources and tests were untouched; this milestone changed the
  root GrassOracle plugin, isolated runtime tooling, synthetic probe tests,
  and documentation only.
- `git diff --check` passed after documentation finalization. No proprietary
  bytes, raw captures, or model paths are tracked.

## Offline collision asset selector/catalog prerequisite

- Date: 2026-08-20
- Result: Successful selector build, synthetic target, full standard matrix,
  full pinned-LZ4 matrix, and read-only controlled stock diagnostic
- Standard commands:

  ```text
  ./scripts/build-offline.sh
  ```

  Release CTest result: **16/16 passed**. The dedicated
  `offline_nif_collision_asset_selector_tests` target passed 1/1.
- Pinned-LZ4 commands:

  ```text
  cmake --build build/offline-lz4 --parallel 4
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4
  ```

  Release CTest result: **16/16 passed**. The configured tree was reused with
  its existing pinned `lz4_DIR`; it was re-generated only to include the new
  target and then built with four jobs.
- Focused commands:

  ```text
  cmake --build build/offline --parallel 4 --target \
    offline_nif_collision_asset_selector_tests offline_nif_collision_asset_select
  ctest --test-dir build/offline --output-on-failure \
    -R offline_nif_collision_asset_selector_tests
  ```

  Result: target build succeeded and 1/1 focused test passed in both configured
  trees. `git diff --check` passed.
- Controlled stock selector command (private output only):

  ```text
  build/offline-lz4/offline_nif_collision_asset_select \
    --private-manifest captures/private/20260820-nif-collision-selector/selector-manifest.ndjson \
    --asset-source="bsa=$(pwd)/Skyrim Special Edition/Data/Skyrim - Meshes1.bsa" \
    --asset-source="bsa=$(pwd)/Skyrim Special Edition/Data/Skyrim - Meshes0.bsa" \
    "Skyrim Special Edition/Data/Skyrim.esm" \
    "Skyrim Special Edition/Data/Update.esm"
  ```

  Exit: **0**. The aggregate NDJSON was validated with `jq`. It reported
  880,125 winning records, 713,023 placed-reference entries, 15,970 base
  inventory entries, 12,185 decoded models/selected requests, 8,141 distinct
  assets, 8,135 decoded assets, six missing assets, zero read failures, 49,175
  reachable AV objects, 7,917 collision owners, 5,722 serialized-ready owner
  results, and 59,214,738 estimated retained catalog bytes. The private
  `20260820-nif-collision-selector` capture contains the full ignored manifest
  and a two-line selected-input summary; no raw asset bytes are present in the
  repository or public docs.
- Runtime/probe: not run. No exact native post-load/link-complete,
  pre-attachment loader seam was established, so no GrassOracle version or
  collision hook was changed. No Address Library file was read for this
  milestone, and no Skyrim/NGIO process was launched.

## GrassOracle 0.1.0

- Date: 2026-08-16
- Result: Successful cross-build
- Build command: `./scripts/build-container.sh`
- Compiler environment: pinned vcpkg baseline in the repository and
  `highcanfly/llvm4msvc:latest` container base
- Parallelism: exactly four project jobs; `VCPKG_MAX_CONCURRENCY=4`
- Package: `dist/GrassOracle-0.1.0.zip` (ignored build artifact)
- Package SHA-256:
  `522aa84a17639d8ba2a916d6c308b363d6fbf5cbaa36413cb6a54e4794b243b9`
- DLL SHA-256:
  `9704e9fd54f227de971114b9e184fda54d2cd60ed7a7c5749308af08155ad23a`
- DLL size: `488960` bytes

The archive contains only `SKSE/Plugins/GrassOracle.dll`. Generated SKSE metadata
declares plugin version `0.1.0`, minimum SKSE version `2.2.6`, and exact runtime
compatibility `1.6.1170.0`; it does not declare Address Library independence.

Verification performed:

- Shell syntax validation for both build scripts.
- CMake configuration and release compilation completed.
- Package generation and archive listing completed.
- PE export inspection confirmed `SKSEPlugin_Load`, `SKSEPlugin_Query`, and
  `SKSEPlugin_Version`.
- `git diff --check` completed without whitespace errors before documentation
  finalization.

Runtime behavior is explicitly not included in this result.

## GrassOracle 0.2.0

- Date: 2026-08-16
- Result: Successful four-job cross-build and isolated runtime capture
- Package: `dist/GrassOracle-0.2.0.zip` (ignored build artifact)
- Package SHA-256:
  `52f9157fb1085c8090e226159fed7a45523b47b8d4fee09e7694b257fc48b444`
- DLL SHA-256:
  `0051a58df36621c81233394c322f4d31b860190e10722961d6a8aba7dc7c131b`
- DLL size: `490496` bytes
- Runtime capture: private run `20260817T022530Z`
- Captured function SHA-256:
  `04da906915164c4c9b201cf378cb9b699e8e1fd3c695123291f6206dc0d90c33`

The archive integrity test and SKSE export inspection passed. The runtime harness
verified the Skyrim executable and modlist Address Library hashes, used the
project-private Proton prefix, preserved the 854x480 windowed INIs, recorded
module provenance, captured all `0xB40` bytes, and terminated that prefix after
the completion marker. No Fluorine process or Steam Skyrim prefix was used by the
harness.

## GrassOracle 0.3.17

- Date: 2026-08-16
- Result: Successful four-job cross-build and three repeatable NGIO-free captures
- Build command: `./scripts/build-container.sh`
- Parallelism: `cmake --build --parallel 4`; `VCPKG_MAX_CONCURRENCY=4`
- Package: `dist/GrassOracle-0.3.17.zip` (ignored build artifact)
- Package SHA-256:
  `eb89cc4af49aa430f36d93b1bf0e0f0b3980508ab837daa6a21b92dc44ccb80a`
- DLL SHA-256:
  `0f52edf850d01ad0f90a124e7fb9da6be9beeda29b51137c7ad93da4556d595c`
- DLL size: `607232` bytes
- Private captures: `20260817T032455Z`, `20260817T032538Z`, `20260817T033055Z`
- Latest raw log SHA-256:
  `33f28e7cc6b0f6031c190816dc43258b0e9386ab76f362d8aa3b7bdab9de8998`
- Canonical candidate/commit SHA-256 for all three captures:
  `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`

The package contains only `SKSE/Plugins/GrassOracle.dll`. The runtime overlay
contained that DLL and the pinned Address Library database; no NGIO DLL,
GrassControl configuration, or `PrecacheGrass.txt` was present. Each clean run
captured 128 candidates and 64 committed records for Tamriel CELL `00009732`,
then the harness terminated its own prefix and Gamescope session. The user's
separate Skyrim process remained running.

Verification performed:

- Clean release cross-build with exactly four project jobs.
- Package listing and SHA-256 verification.
- Exact `1.6.1170.0` runtime and Address Library input hashes checked by harness.
- Headless `854x480` Gamescope execution in project-private Proton 10 compatdata.
- No stale grass cache input and `bAllowLoadGrass=false`.
- Signature validation for all four runtime hooks.
- Three-run canonical semantic comparison with identical result.

## GrassOracle 0.3.18

- Date: 2026-08-16
- Result: Successful four-job cross-build and bounded NGIO-free capture
- Package: `dist/GrassOracle-0.3.18.zip` (ignored build artifact)
- Package SHA-256:
  `1f0f8ce5be3cb45a42bf528954465691eb63a14d226c3d8d2c90d61cb1263b73`
- DLL SHA-256:
  `ea2a6d1a573e19b79a8de2d5d8c283c2fe67df17349e72ce35a98987da46f651`
- Private capture: `20260817T033531Z`
- Raw log SHA-256:
  `3a120ea20bbe50cbf349bb95018789e3fb5508f679970c4254980b59822cc836`

The new capture contains 64 pre-pack float records, 64 orientation records, and
64 committed records. All 64 reproduce exactly through the standalone binary16
encoder; the candidate/commit canonical digest remains unchanged from `0.3.17`.

## GrassOracle 0.3.19

- Date: 2026-08-16
- Result: Successful four-job cross-build and bounded NGIO-free caller capture
- Package SHA-256:
  `a0229c49b7c4dc75ad59f0171b9d4cb88f47e8a60e9aa1b95f5acbcebca0a751`
- DLL SHA-256:
  `d726ef9266545bff14c8d4490c16a790b350a8304920d7e622d37a8911cb920e`
- Private capture: `20260817T041305Z`
- Raw log SHA-256:
  `5da8ce13317a0a6d86984d0b4823c5d5283a7e2d781f0f3766f28c5ac26ffb83`

The entry hook recorded return RVA `0x201B14`, mapping the immediate caller to
Address Library ID `15372`. The canonical candidate/commit digest was unchanged.

## GrassOracle 0.3.20

- Date: 2026-08-16
- Result: Successful four-job cross-build and bounded NGIO-free builder capture
- Package: `dist/GrassOracle-0.3.20.zip` (ignored build artifact)
- Package SHA-256:
  `711f90e23e57bfae6e20b82ca4e01249e44e1aa9168a2604f587a32a39102fe9`
- DLL SHA-256:
  `c96387bb82f50f2d5c10425f52f7039b227b181698c8bbfcb42c43718805e33b`
- DLL size: `617984` bytes
- Private capture: `20260817T041504Z`
- Raw log SHA-256:
  `b7b9d4f9b186325b7caa2f95a1771daf798a8f5b49cf0dbc8dfab3c359c8e4c4`
- Extracted ID `18758` range SHA-256:
  `03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`

The read-only capture contains IDs `18756` through `18758`, including the
GrassParam builder. Runtime isolation, exact executable/database checks, bounded
cleanup, and the unchanged canonical candidate/commit digest all passed.

## GrassOracle 0.3.21

- Date: 2026-08-16
- Result: Successful four-job cross-build and bounded NGIO-free helper capture
- Package: `dist/GrassOracle-0.3.21.zip` (ignored build artifact)
- Package SHA-256:
  `6131a7246f9651eb9882cce20d0ce3cc402d52b080434f3a8fb42ae6965fbe4e`
- DLL SHA-256:
  `c6803d9ad769065f7b3b382136a2d78fd58377415c282c560943b95b9ff04b93`
- DLL size: `617984` bytes
- Private capture: `20260817T043020Z`
- Raw log SHA-256:
  `76173404d3aa81c739ca98d242c542599743b5032ade633407449234ada2a1a9`
- ID `18723` range SHA-256:
  `b384a4b1e77157c97db9b75f42c8dae0bcf1290bfc9d575655b5b32ed6f89b33`

The new range is read-only and exactly `0xC0` bytes. The fixture again completed
64 commits, retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`,
and cleaned only its project-private process/prefix.

## GrassOracle 0.3.22

- Date: 2026-08-16
- Result: Successful four-job cross-build and bounded NGIO-free LAND capture
- Package: `dist/GrassOracle-0.3.22.zip` (ignored build artifact)
- Package SHA-256:
  `4af640e5381662745607f982cc5be2d231abcd0c6215a07f7b9ab666f08647d6`
- Package size: `235523` bytes
- DLL SHA-256:
  `cc940caa9aaed5b5dc1d20d119d0504063e867b3a586165189b532b4c435dd5a`
- DLL size: `620544` bytes
- Private capture: `20260817T043735Z`
- Raw log SHA-256:
  `51d9c5f7fa460088f2f30ca4f4ddbb99751b7ea469ba45f1bed77d49c34be6f2`
- LAND alpha-plane SHA-256:
  `84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`

The probe captured all 6,936 bytes of LAND `0000A772`'s four-quadrant,
six-channel runtime alpha plane. The decoded plugin contained 1,288 sparse VTXT
entries; direct layer placement, zero fill, and truncating `opacity*255`
conversion reproduced the entire plane with zero mismatches. The fixture retained
canonical candidate/commit digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`,
cleaned its own isolated session, and left the user's separate Skyrim process
running.

## GrassOracle 0.3.28

- Date: 2026-08-17
- Result: Successful four-job cross-build and accepted NGIO-free RNG capture
- Package: `dist/GrassOracle-0.3.28.zip` (ignored build artifact)
- Package SHA-256:
  `cc96f23370d30ab0ff5fba09d51ae64ff4fc3f397756f2ceac08679aff64862d`
- Package size: `237108` bytes
- DLL SHA-256:
  `e3f05d9e618e2215be95870040ad4bdc86d3ac9fadee79ac6365f83675794bfc`
- DLL size: `627200` bytes
- Private capture: `20260817T050802Z`
- Raw log SHA-256:
  `4a81f10c21d330a46329615d547ebb67a181f9eb73fc50b1ec94f4cc3990d2dc`
- Capture summary SHA-256:
  `90bbca39618ce2bd8e0646adc86172bbfcb0fcd4a2f1439f1a47702ec3b4e822`
- Random accessor range SHA-256:
  `d0acbc11c8757b12fb444231f91b68feddab67cb7e0457d748d28b0418647728`
- Constructor/seed range SHA-256:
  `366e5e1b557b6abcda27895037686300412848337c76279399954972bb1efd93`
- Bounded-draw range SHA-256:
  `e05d6c3ffacc9790f3c1696a351a739747199098861a1f26aadf704076218c3b`

The accepted run logged the signed coordinate context `(2,-14)`, its
coordinate-product grass seed `0xFFFFFFE4`, and the first accepted candidate's
XY, lighting/color, rotation, and height draws. It retained canonical candidate
and commit digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`
and cleaned its isolated session. The faulting `0.3.25` density hook and
sequence-perturbing `0.3.27` common-return hook are explicitly rejected as
placement evidence.

## GrassOracle 0.3.30

- Date: 2026-08-17
- Result: Successful four-job cross-build, live caller capture, and grid sweep
- Package: `dist/GrassOracle-0.3.30.zip` (ignored build artifact)
- Package SHA-256:
  `4f369e41831ce39d84b68c6ca3b0df9a6649425b24fa384577bfe82a34dac0b3`
- Package size: `237219` bytes
- DLL SHA-256:
  `95156ba78fa02649122bb564b15a4a126a1afdeaacb63dd87bef82a966332b49`
- DLL size: `627712` bytes
- Candidate-caller range SHA-256:
  `8c2c707f7674b522fcc625b21a46a2386a856faf281f29068ffa2c3038b9a0fc`
- Default private capture: `20260817T051719Z`
- Default raw log SHA-256:
  `b021bedc4c135207dc992b54e4e13c366fe2310b1fee24656e86f138a27e0c6d`
- Default capture summary SHA-256:
  `01fd4eda6b570b806eb32a1f536bd13536fbad36587deb508f71e0437b7faaef`
- `iMinGrassSize=50` private capture: `20260817T051814Z`
- Sweep raw log SHA-256:
  `0df59a0510a8da21fa5acd4f844be0381f354a6a318c549d98e9785319ae923c`
- Sweep capture summary SHA-256:
  `5725a514b02b82b67a0e09f3b4b52bc92393f804366a19c48cad86cf3bd2ffcb`

The default run logged half-extent 128, `iMinGrassSize=20`, and dimensions
`8/8/6` for GRAS position ranges `32/30/40`, retaining canonical placement
digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The single-variable sweep capped all three forms at dimension five and changed
the digest to
`5af889c99d32822f2681df8aa815e544b5a91a613e9edb356373d50d26b92529`,
as expected. The test INI was restored after the sweep, and both runs cleaned
their own isolated sessions.

## GrassOracle 0.3.31

- Date: 2026-08-17
- Result: Successful four-job cross-build and isolated patch-base validation
- Package: `dist/GrassOracle-0.3.31.zip` (ignored build artifact)
- Package SHA-256:
  `ff0f34d9d22f8e5be1ed5335cb4b43809f2ba1cf003b6fabd33e56abc1d7b3be`
- Package size: `237407` bytes
- DLL SHA-256:
  `b4a5fa550f597cb1362a77a6edc244a06a136f587df3a46141aad439e58cb288`
- DLL size: `628224` bytes
- Private capture: `20260817T053045Z`
- Raw log SHA-256:
  `4802b3818d53663bdf9c67049c08b2f74a7d96561a2b5258e414ab0d8eef9eec`
- Capture summary SHA-256:
  `b6babf1692024401b3c244e8f5b9ff679c82873cb51009570c59afd0f0465174`

The bounded loop-entry log confirmed `vertex-inset=1`, half-extent 128, and
the static helper/caller prediction for the first patch bases. Placement output
retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The isolated run cleaned its dedicated prefix without interacting with the
separate Fluorine Skyrim process.

The capture loaded the immediately preceding same-source DLL with SHA-256
`c4c1a480dfd3a20946dbfa19eead7d3b58aa4f18c254153c5d30964893a8ac9e`.
A byte comparison against the final rebuild differs only at PE/COFF timestamp
bytes 129-130; both files are 628,224 bytes. The hashes above identify the
final `0.3.31` artifacts recorded at that step.

## GrassOracle 0.3.32

- Date: 2026-08-17
- Result: Successful four-job cross-build and complete surface-helper capture
- Package: `dist/GrassOracle-0.3.32.zip` (ignored build artifact)
- Package SHA-256:
  `ac87b7f4f08e2dce9df47812aff369eae83d44d236d7b1e759f1d5cb5ff5f862`
- Package size: `237459` bytes
- DLL SHA-256:
  `def9f0bf8efb077aaec3de1dfcaa8dfb537f040de49aaa4e6a5cb8eef3886682`
- DLL size: `628224` bytes
- Private capture: `20260817T053916Z`
- Raw log SHA-256:
  `41c2e060e8423fe532576fd2f80310797168a00cf0d474b185a08c42dc7868d8`
- Capture summary SHA-256:
  `a207885548cef536af655d0f7b3e8f4108e64018201c7639dbc0bd42d4d0173c`

The same DLL hash appears in the isolated overlay used for the capture. All five
requested ranges were committed executable memory with their Address Library
sizes, 64 commits completed, and the canonical placement digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The dedicated harness session exited while the separate Fluorine Skyrim process
continued running.

## GrassOracle 0.3.33 - rejected diagnostic

- Date: 2026-08-17
- Result: Build and bounded diagnostic completed; runtime hook rejected
- Package: `dist/GrassOracle-0.3.33.zip` (ignored build artifact)
- Package SHA-256:
  `5716ddae44fdabc53080383f6c5dd0e8a35cc6b9a930ee0b9a2fd6dcf4bd3307`
- Package size: `238282` bytes
- DLL SHA-256:
  `9e668e29c80dce88d903f89b50c1fe281973f952e73d24d5f48d9edfa71306b6`
- DLL size: `631296` bytes
- Private capture: `20260817T054850Z`
- Raw log SHA-256:
  `40cbbedecddd39e66a77a370e406a2f9fb08f9f797de26636dc16c54922a5408`
- Capture summary SHA-256:
  `15bf263595eba62f9f1c2f75c542fc4f586f19fa9942ce6afe389c1255368a4f`

The post-surface diagnostic related both observed normal outputs to descriptor
index `+0x3C`, but changed the canonical placement digest to
`0246f53ecd5fca6794bdfe067ec77cf8c86a9207abe6ebaf1ddcf494afdd4cb0`.
It is rejected and no longer present in the source.

## GrassOracle 0.3.34

- Date: 2026-08-17
- Result: Successful four-job rebuild and isolated canonical restoration
- Package: `dist/GrassOracle-0.3.34.zip` (ignored build artifact)
- Package SHA-256:
  `e73ccd057f9e08311a5e187d3600414c22afac6645db50309e03a98eae6bfe00`
- Package size: `237460` bytes
- DLL SHA-256:
  `e4d12a01d7c9d4c96aeb087fdab119dda87ee39ba81203aa7d170c8925f386f6`
- DLL size: `628224` bytes
- Private capture: `20260817T055210Z`
- Raw log SHA-256:
  `9eb8e5b6db13f1f09b5398f6f7eb413a1deac22b7e6e0ca1fe078b464fe50f63`
- Capture summary SHA-256:
  `58ca72c7e6276dc4de2830e4d03fe23e17fc2c5c90408160158e5dadcaef1b66`

This version removes both the perturbing surface hook and the inaccurate
standalone normal approximation. The isolated run returned canonical placement
digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`,
cleaned its dedicated session, and left the user's separate Skyrim process
running.

## GrassOracle 0.3.35

- Date: 2026-08-17
- Result: Successful four-job cross-build and placement-neutral helper capture
- Package: `dist/GrassOracle-0.3.35.zip` (ignored build artifact)
- Package SHA-256:
  `556ac09e69be37d297fa6d2f8bf2ae6812ec25497b4210e9a9da09cc5441afad`
- Package size: `237453` bytes
- DLL SHA-256:
  `95b4f4f4f9d48f92cf7e25b5b1699ce42abbf0124a3a6556e4f6f9267efba710`
- DLL size: `628224` bytes
- Private capture: `20260817T060708Z`
- Raw log SHA-256:
  `933beeb7f2e7bf5366228c6af7de3134084129a2974eee959486a8ca8b7850fd`
- Capture summary SHA-256:
  `a78fd256c185848d282a9191e8cbda5652372a6900b79ed815077f134f0d7562`

The read-only `0x24A`-byte range for IDs `18793`-`18795` was executable and
complete. The run returned canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`,
cleaned its isolated session, and left the user's Skyrim process running.

## GrassOracle 0.3.36 - rejected diagnostic

- Date: 2026-08-17
- Result: Four-job build and bounded capture succeeded; instrumentation rejected
- Package SHA-256:
  `686cc5c231275a3f4772b120196cef7d47c5da4ef9979e5bbd0e9643448d8443`
- Package size: `237447` bytes
- DLL SHA-256:
  `f2ba2296550845c9203a9f3c0f9aaf073d04491cb868a6e494cade2310a335e9`
- DLL size: `628736` bytes
- Private capture: `20260817T061359Z`
- Raw log SHA-256:
  `1c332dd40c15604576b0a40a24a6d61cec3e2ed1c18b3a20f48508925139827b`
- Capture summary SHA-256:
  `9f9c4fdafe5e88f1ff1be197f8ae2f8e61ed64a991fc2187b9806cd467903708`

The complete 128-byte ID `18829` capture succeeded, but the added read-only
logging changed the canonical digest to
`da1df6d94de3fa6d0006e5efb70868ac1fd8c965f4117c2386edcdff6e0dbf0f`.
The range is not retained.

## GrassOracle 0.3.37

- Date: 2026-08-17
- Result: Successful four-job rebuild and canonical restoration
- Package: `dist/GrassOracle-0.3.37.zip` (ignored build artifact)
- Package SHA-256:
  `52fb2ddafffe32445338c8db7940ce53ef9256821d4322a19af06762615d0bf9`
- Package size: `237453` bytes
- DLL SHA-256:
  `aafb65dba9a8217bb7d5ef85f1d84bcf259289ad881439b9f86304905e1856f7`
- DLL size: `628224` bytes
- Private capture: `20260817T061531Z`
- Raw log SHA-256:
  `52581caccfcd7464755856a78a84591e430c1721ce0f3251fbb03598dab1b989`
- Capture summary SHA-256:
  `49ed10587712551520e50db6f3939d2cb74862041e28e48dbd21063ed1ea7591`

The rejected range is absent. The isolated run restored canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`
and left the user's separate Skyrim process running.

## OfflineGrassCore 0.1.3

- Date: 2026-08-17
- Result: Successful exact four-job build, CTest, and bit-exact normal validation
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs

The normal path now reproduces ID `18794`/`18829` operation order: signed-byte
`1/127` pre-scale, XYZ squared length, one reciprocal, and three multiplies.
All five stock LAND/captured normal comparisons report zero component delta.

## OfflineGrassCore 0.1.2

- Date: 2026-08-17
- Result: Successful exact four-job native build, CTest, and VCLR validation
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs

CTest confirms selected VCLR indexing, unsigned byte conversion, stored
`1/255` multiplication order, and opaque alpha. Four stock LAND `0000A772`
positions reproduce the captured RGBA buffers exactly; byte 254 yields float
bits `0x3F7EFF00` as observed by the engine.

## OfflineGrassCore 0.1.1

- Date: 2026-08-17
- Result: Successful exact four-job native build, CTest, and stock LAND check
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs
- Compiler: host C++20 compiler
- Production dependency: zlib 1.3.1 on this host

The release build adds the primary ID `18754` LAND triangle descriptor and
selected-VNML normal path. CTest covers the first captured descriptor
`[19,18,36]`, selected position 19, quadrant/global index mapping, even-diagonal
tie order, inclusive cell maximum, invalid domains, signed normalization, and
zero vectors.

`offline_plugin_scan Skyrim.esm` decoded 15,564 LAND records and compared five
stock LAND `0000A772` positions with captured engine normals. The first,
third, and fourth comparisons had zero component delta; the second and fifth
differed by at most `5.96046e-08`, one float ULP at those magnitudes. No Skyrim
launch or new runtime capture was required.

## OfflineGrassCore 0.1.0

- Date: 2026-08-16
- Result: Successful native release build and test
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs
- Compiler: host C++20 compiler
- Production dependency: zlib 1.3.1 on this host

Verification performed:

- Warnings enabled as errors on all library sources.
- CTest passed the binary16, packed-instance, plugin-boundary, compression,
  GRAS/LTEX/CELL/LAND, VHGT, checkerboard-triangle sampling, and 3x3 density-grid
  interpolation/construction tests, plus exact grass RNG seed, twist, temper,
  and bound behavior, LAND alpha-vertex coordinates, signed block origins, and
  ordered 256-patch cell traversal, plus signed exterior-CELL floor conversion.
- All finite binary16 encodings exhaustively round-trip.
- The stock master's 27 GRAS, 68 LTEX, and 15,564 LAND records decoded without
  error.
- Tamriel LAND `0000A772` returned five captured candidate heights exactly.
- Normalized and byte-coverage GrassParam builders reproduce the captured mask
  and pass threshold, alpha-prefilter, strict-comparison, and mean-gate tests.
- Default texture remainder from five alpha bytes matches captured ID `18723`.
- Sparse VTXT expansion matches all 1,288 entries and all 6,936 runtime bytes
  for LAND `0000A772`; invalid layer/position/opacity domains are tested.
- Full/light FormID, MAST, small-master, injected-record, payload-null, and
  later-wins/deleted-winner tests pass.
- `GrassRandom` reproduces the captured 14 density results and the following
  five accepted-candidate raw draws exactly from seed `0xFFFFFFE4`.
- `BuildGrassCandidateGrid` reproduces the captured default `8/8/6` dimensions,
  the setting-sweep `5/5/5` cap, and exact cell-width float rounding.
- Twelve-cell block-origin and candidate-rebase tests reproduce context
  `(2,-14)`, origin `(0,-49152)`, and packed-local XY `(8416,-8020)`.
- `Skyrim.esm` plus `Update.esm`: 886,074 source records, 880,125 winners, 5,949
  overridden records, 97 deleted winners, and 158,987 resolved non-null
  grass-relevant payload links. The link-checking pass took about 0.58 seconds
  and about 462 MiB peak RSS.
- Base game, Update, three DLC masters, and one official light plugin: 1,178,630
  source records, 1,168,750 winners, 279 deleted winners, and 257,630 resolved
  non-null links with zero target-type mismatches. The pass took about 0.90
  seconds and 634,128 KiB peak RSS. All 101 dangling links were vanilla LAND
  references to absent `skyrim.esm:000844`; they are reported explicitly.
- Release microbenchmark: 20 million varied instance decodes in `0.323696`
  seconds, approximately 61.79 million records/second on one thread.

## OfflineGrassCore 0.1.4

- Date: 2026-08-17
- Result: Successful exact four-job native build, CTest, missing-VCLR fallback,
  and CLI plan validation
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs

The missing-VCLR test reproduces the opaque-white plane captured from vanilla
LAND `00009FD1` and still rejects samples outside the LAND extent. The enhanced
plugin scanner reports VNML/VCLR and locally grass-linked missing-color counts.

`offline_compile_plan Skyrim.esm Update.esm` emitted valid NDJSON throughout,
resolved 15,648 exterior LAND jobs across 34 worldspaces, and reported zero
missing coordinate/context joins in about 0.50 seconds. Cache-size estimation
remains explicitly unavailable until placement supplies exact instance counts.

Temporary `GrassOracle 0.3.38` package SHA-256 was
`2637bba7488981309745e8d4f7ba78f58552e705aca3dc8eaebfe926690910c0`.
After removing the diagnostic, rebuilt `0.3.37` DLL SHA-256 was
`3a9737041e7c2ff2ac3e033b67d00b7480ebb8ee63a53c21664355420f3f911a`
and package SHA-256 was
`d494f5baa217afd5d8d6ef087819b6122108dc4ce05bd70d10ceb76f4e9ceb57`.

## OfflineGrassCore 0.1.5

- Date: 2026-08-17
- Result: Successful exact four-job native build and CTest
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs
- Floating point: contraction disabled (`-ffp-contract=off`; `/fp:strict` on
  MSVC) for captured operation-order stability

CTest now covers row-major numbered/base LAND 3x3 sampling, the first decoded
RockGrass candidate's density threshold and RNG draws, exact packed/world XY,
selected runtime slope-table bit patterns, degree indexing, inclusive normal-Z
bounds, and all eight public water states. The privately reconstructed complete
512-float slope table matched the runtime table bit-for-bit.

Temporary oracle diagnostics were removed. Restored `GrassOracle 0.3.37` run
`20260817T070154Z` retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The current rebuilt DLL SHA-256 is
`a3ee47d6303eda5d5787dd8b6fd2c0cf25487eaa47bf1dfb13a19fda48f6ee23`;
package SHA-256 is
`8a9910497a1d77a244947aa511761034793e97cb0b07e4dc2d526fc021bf5d31`.

### CELL XCLW parser follow-up

The 2026-08-17 `./scripts/build-offline.sh` run completed with exactly four
build jobs and CTest passed 1/1. Focused coverage now decodes coordinates and a
four-byte water level from the same CELL, retains a water-only CELL without
inventing coordinates, and rejects a three-byte `XCLW` payload.

## OfflineGrassCore 0.1.6

- Date: 2026-08-17
- Result: Successful exact four-job native build, CTest, and private CGID
  byte-round-trip validation
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs

The new `offline_cgid_inspect` decoded the private 250,410-byte stock fixture as
7 grass types, 29 patches, and 7,781 instances, consumed exact EOF, and reported
`roundtrip_bytes_exact:true`. Synthetic tests cover semantic byte round trip,
truncation, trailing-data rejection, and invalid halfword-stride divisibility.

The same strict CLI accepted 128 of 142 files from the pinned external corpus.
The 14 failures are confirmed concatenations of two complete CGID documents;
the strict production API intentionally rejects their trailing data.

### Restored GrassOracle 0.3.37

After the CGID-only fixture was removed, the normal four-job oracle build
produced DLL SHA-256
`918c4ef41b794a438f7db7f1fd64295d33968f18e9a0cc860c9ee4db4af825e0`
and package SHA-256
`c02080ea60425b9aad50cc7eef609b4296fa62762e393aacc69e29fcd9d8ca83`.
Private run `20260817T072845Z` completed and retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

### CGID triangle-total construction follow-up

Read-only inspection of loaded Skyrim 1.6.1170 code confirmed that the grass
conversion constructor leaves shape `+0x178` unwritten even though the ordinary
constructor zeros it. AddGroup multiplies that value by the instance count and
serializes the result in group `+0x48`; the visible-triangle virtual later sums
the group values. Instance-buffer allocation uses instance count and stride,
not this total. The inspected stock `RockGrass01` NIF contains 54 triangles and
does not contain its observed CGID factor `0x029D029C`, confirming the factor
is allocator-provided state rather than an asset requirement.

No source, oracle, private capture, build output, or version changed in this
follow-up. Writer policy remains pending a bounded native loader/rendering
comparison between canonical zero and the apparent intended
`NIF triangleCount * instanceCount`; reproducing uninitialized heap bytes is
not a supported byte-identity target.

## OfflineGrassCore 0.1.8

- Date: 2026-08-17
- Result: Successful exact four-job build and CTest
- Build command: `./scripts/build-offline.sh`
- Parallelism: exactly four build jobs

The final combined build includes full 16-word accepted-instance composition,
inverse full/light runtime FormID encoding, GRAS-to-CGID type metadata, effective
CELL/WRLD water resolution, safe cache naming, validated atomic delivery, and
schema-versioned planner events. CTest passed 1/1 after these features were
linked together.

The rebuilt `offline_compile_plan Skyrim.esm Update.esm` emitted valid schema-1
NDJSON with compiler version `0.1.8`, 34 worldspaces, and 15,648 cell jobs. Its
water aggregate remained 689 direct CELL, 14,955 WRLD/default, and 4 no-water,
with every unsupported status zero. Peak RSS was about 453 MiB and elapsed time
about 0.55 seconds on this machine.

The rebuilt inspector again consumed the private 250,410-byte fixture to exact
EOF and reported 7 types, 29 patches, 7,781 instances, exact measured size, and
`roundtrip_bytes_exact:true`.

The first accepted candidate now runs continuously from the matched density and
XY state through lighting, rotation/orientation, and height draws. Tests reproduce
the captured `0x3B4F` lighting word, all nine orientation words
`3032 3BED A912 285C BBEC 303F 2912 3BFD 29B2`, height word `0x30E5`, and the
invariant draw order. Default orientation and both lighting clamp ends are also
covered.

### WRLD water/default parser follow-up

The 2026-08-17 `./scripts/build-offline.sh` run completed with exactly four
build jobs and CTest passed 1/1. Synthetic tests cover EDID, paired WNAM/PNAM,
NAM2/NAM3 water links, NAM4 LOD-water height, DNAM land/water defaults,
optional absence, and malformed parent/default input.

The rebuilt `offline_plugin_scan` decoded all 37 WRLD records in the stock
`Skyrim.esm`: 34 contain parent data, 31 NAM2, 30 NAM3, 30 NAM4, and 30 DNAM.
No Skyrim process was launched; this was offline plugin parsing only.

### Effective exterior-cell water follow-up

The 2026-08-17 `./scripts/build-offline.sh` run completed with exactly four
build jobs and CTest passed 1/1. The pure resolver tests cover CommonLib's exact
CELL threshold and PNAM bit-0 parent loop, legacy CELL flags, no-water/interior,
maximum-float and NaN fallback, missing records/defaults, and cycles.

The stock `Skyrim.esm` plus `Update.esm` CLI plan completed all 15,648 cells:
689 resolved directly from XCLW, 14,955 from WRLD defaults/parents, and 4 as
no-water, with zero missing flags/worldspaces/defaults/parents, cycles, or
interiors. No Skyrim process or runtime fixture was used.

The five-base-master rerun resolved 52,183 jobs as 754 direct CELL, 51,425
WRLD/default, and 4 no-water, again with all unsupported status counts zero.

### Safe CGID filename follow-up

The 2026-08-17 `./scripts/build-offline.sh` run completed with exactly four
build jobs and CTest passed 1/1. Filename tests reproduce
`Tamrielx0002y-014.cgid`, signed minimum-width padding, untruncated int32
extremes, and all specified unsafe-EDID rejections. The implementation is in
new isolated files and does not alter CGID serialization or filesystem code.

### Grass texture-threshold identity follow-up

Read-only stock executable and Address Library inspection identified density-
builder global RVA `0x1FD88C0` as the data member of ordinary INI setting
`[Grass] fTexturePctThreshold`, compiled default `0.0f`. The standalone header
now exposes that exact key, section, and default; focused tests verify the names
and that normalization preserves the default. No INI file-precedence behavior
was implemented. That remaining question has a separate isolated three-file
sentinel experiment. The 2026-08-17 `./scripts/build-offline.sh` run used
exactly four build jobs and CTest passed 1/1.

### Read-only batching and neighboring-surface captures

Temporary `GrassOracle 0.3.43` captured the exact loaded batching family,
LTEX/LAND load functions, neighbor surface leaves, and renderer dispatch in the
project-owned headless prefix without NGIO. Run `20260817T080647Z` retained
canonical placement digest `bb12c239...8665`; raw log SHA-256 is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.

Temporary `0.3.44` captured exact neighbor-normal leaf ID `18774` and batch-
capacity ID `77298`. Run `20260817T080922Z` retained the same digest; raw log
SHA-256 is
`eca319534afebb303e982b8cbdd1f9924e43b725517658b621705c4ca3b15be5`.

Both temporary range sets were removed. Canonical `0.3.37` was rebuilt with
exactly four jobs and rerun without NGIO as `20260817T081009Z`; it retained the
same digest. Its DLL SHA-256 is
`d0d8ba086035b9314938cea96b0d49830b3bfa41a85d80aba08472ff3e265129`,
package SHA-256 is
`b04d8996b2b44491662bf4e0d2b6011bbc4600c1b4354c1540d745728894163a`,
and raw log SHA-256 is
`902db0d8c75f17c7a78ee5c106cac0ea516cdea5b3bd2b23242cba1e626a83dd`.

### Exact CGID aggregation follow-up

The loaded caller, batching family, BSMulti group builder, and exact renderer
capacity leaf establish first-shape type order, quadrant flushes, sequential
capacity chunks, restored block-origin bounds, universal 30-unit padding, and
empty-flush omission. ID `77298` computes group capacity as the minimum of the
16-bit triangle-index and vertex-index limits; the stock RockGrass mesh yields
404 and the fixture's first quadrant splits `923` instances as `404/404/115`.

The standalone core now exposes pure, result-returning capacity and flushed-
batch builders. Focused tests cover triangle- and vertex-limited capacities,
invalid zero counts, ordered multi-group word slices, exact restored centers and
extents, per-group wrapping auxiliary, empty input, malformed strides, and the
captured Rock split. `./scripts/build-offline.sh` configured and built with
exactly four parallel jobs; CTest passed 1/1. The project version was unchanged.

### Effective LAND grass-parameter selection follow-up

`./scripts/build-offline.sh` configured and built the standalone project with
exactly four parallel jobs; CTest passed 1/1. Focused tests cover fixed-slot
last-write behavior, malformed ATXT slots, strict alpha activation, duplicate
GNAM occurrence/provenance retention, inclusive local limits, and the shared
16-parameter stop.

The rebuilt `offline_compile_plan Skyrim.esm Update.esm` emitted 15,903 valid
schema-1 NDJSON lines: 34 worldspaces, 15,648 cell events, 5,794 `ready` and
9,854 `empty` selection statuses, and no `capped` cell. The complete event
reported 2,008,007 selected parameter occurrences, 2,548,025 inactive-alpha
link occurrences, zero overwritten stock texture declarations, and zero links
rejected by either cap. Target LAND `Skyrim.esm:00A772` reported 256 anchors,
900 selected occurrences, and seven distinct grass types. The run completed in
0.73 seconds with 452,652 KiB peak RSS. Skyrim was not launched; all validation
used stock plugin files offline. The project version was unchanged.

## OfflineGrassCore 0.1.9 logical placement validation

`./scripts/build-offline.sh` configured and built with exactly four parallel
jobs. CTest passed both `offline_grass_core_tests` and the new explicit settings
test target under the project's warning-as-error policy.

The opt-in Skyrim-plus-Update command:

```bash
./build/offline/offline_compile_plan --compile-base-land \
  "Skyrim Special Edition/Data/Skyrim.esm" \
  "Skyrim Special Edition/Data/Update.esm"
```

emitted valid schema-1 NDJSON for all 15,648 ready cells while retaining
diagnostics for 101 natively null-skipped effective slots across 37 cells. It tested
88,939,406 candidates, accepted 13,600,394 instances, and reported 435,212,608
exact logical payload bytes in about five seconds at roughly 453 MiB peak RSS.
The target Tamriel cell reported 7,781 accepted instances and seven ordered
types. Its runtime IDs, per-type totals, all quadrant totals, and defined
little-endian packed-word FNV-1a diagnostics exactly matched a fresh strict
decode of the private 250,410-byte CGID fixture.

The five-base-master command completed its full inventory in about 7.4 seconds
at roughly 607 MiB peak RSS. It reported 52,179 ready cells and four explicit
`missing-height-data` Soul Cairn cells out of 52,183. Those LAND records have
active density-passing candidates but no VHGT; the command emits the complete
summary and returns nonzero instead of publishing or treating them as flat.

An explicit `--min-grass-size 50` run also emitted valid NDJSON and exercised
typed setting provenance. It reduced the controlled cell from 42,452 to 22,500
candidates and from 7,781 to 3,737 accepted instances. No Skyrim process, NGIO,
Steam prefix, Fluorine profile, or user INI was launched or modified.

The new BSA-v105 source also passed a private read-only stock boundary check.
`Skyrim - Meshes0.bsa` indexed in 8.138 ms and did not contain the canonical
RockGrass path; `Skyrim - Meshes1.bsa` indexed in 4.474 ms and resolved it. The
current non-vcpkg build then returned the intended compressed-entry unsupported
status with zero bytes because reproducible LZ4 support was not enabled. No
archive extraction or game launch occurred.

The LZ4-enabled branch was then compiled in a temporary private harness using
signature-verified matching Fedora LZ4 1.10.0 development headers and runtime.
It decoded RockGrass from `Meshes1` wholly in memory to 2,501 bytes, SHA-256
`7a3c9f28107847aac4491299d6b28771944d5b8062bbeac9d907eab0c0a2af6c`,
which exactly matches the earlier independent asset record. All temporary and
decoded data was removed after the check.

## OfflineGrassCore 0.1.9 SSE NIF geometry parser

- Date: 2026-08-17
- Result: Successful warning-as-error build and synthetic validation
- Configure: `cmake -S offline -B build/offline -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON`
- Build: `cmake --build build/offline --parallel 4`
- Test: `ctest --test-dir build/offline --output-on-failure`
- Parallelism: exactly four build jobs

The new `offline_nif_geometry_tests` target passed alongside the existing core
and settings suites: three of three CTest targets passed. Fixtures are assembled
entirely from project-authored bytes and cover `NiNode`/`BSFadeNode` roots, four
inline BSTriShape-family types, exact child-zero selection, variable reference
prefixes, count limits, structural inconsistencies, truncation at every byte
boundary, and the ordered geometry-catalog seam.

The private read-only stock integration then resolved all 25 distinct winning
Skyrim-plus-Update model paths from `Meshes1`; all 25 parsed ready with
`BSFadeNode` roots and direct child-zero `BSTriShape` geometry. RockGrass
returned 54 triangles and 47 vertices. No NIF library is linked into the core,
no asset was extracted or retained, and no Steam/Proton prefix, Fluorine
profile, NGIO installation, or Skyrim process was accessed. The project version
was intentionally unchanged.

## OfflineGrassCore explicit asset-source configuration

- Date: 2026-08-17
- Focused result: Successful warning-as-error build and synthetic validation
- Build: `cmake --build build/offline --target offline_asset_source_config_tests --parallel 4`
- Test: `./build/offline/offline_asset_source_config_tests`
- Parallelism: exactly four build jobs

The focused source-config target passes. It validates exact repeated token
syntax, the 4,096-source and 32,768-byte path bounds, loose priority reversal,
stable provider provenance, full-list path preflight, existing provider error
propagation, and a mixed loose/BSA resolution using a project-authored
uncompressed SSE v105 archive.

The subsequent shared build completed with exactly four jobs, and all five
CTest targets passed. No stock/profile asset, Steam/Proton prefix, Fluorine
profile, mod-manager state, NGIO installation, or Skyrim process was accessed.
The project version was unchanged.

## OfflineGrassCore 0.2.0 full stock generation

- Date: 2026-08-17
- Result: 15,648/15,648 files published; full strict corpus validation passed
- Pinned dependencies: vcpkg baseline
  `ec62869cdd9f80413abb5e4c1d8b68688df932f4`, LZ4 1.10.0, zlib 1.3.2
- Build parallelism: exactly four jobs
- Test: five of five CTest targets passed

The generation command used explicit highest-to-lowest BSA sources
`Skyrim - Meshes1.bsa`, then `Skyrim - Meshes0.bsa`, and explicit plugins
Skyrim.esm plus Update.esm. It performed 88,939,406 candidate tests, accepted
13,600,394 instances, resolved all 27 encountered GRAS records across 25
distinct model paths, and published 15,648 CGIDs totaling exactly 438,678,257
bytes. The final audited 0.2.0 replacement run took 19.70 seconds at 462,128
KiB peak RSS. Its 31,649-line schema-1 NDJSON stream validates with `jq`;
files attempted/published were 15,648/15,648 with zero failures. Plugin and
resolved-NIF events include the exact snapshot byte counts and SHA-256 values.

A four-process strict inspection subsequently decoded and byte-round-tripped
every output file. Aggregate semantics were 21,465 types, 62,174 patches, and
13,600,394 instances; 9,854 files were valid four-byte zero-type documents
under the explicitly requested `--allow-unverified-empty-cgid` policy. Total
inspected bytes exactly matched the generator's preflight estimate.

Generated and native controlled Tamriel files are both 250,410 bytes with seven
types, 29 patches, and 7,781 instances. Their type metadata, all packed-word
digests, and every byte outside nine Rock `instanceAux` fields match. Exactly 36
bytes differ; zeroing those nine four-byte fields in both makes the entire files
equal. This is canonical zero versus the documented native uninitialized word.

A current no-clobber run against the same directory returned nonzero in 11.94
seconds, reported 15,648 destination failures in preflight, attempted zero
publications, and preserved the controlled output SHA-256
`782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`.
The default zero-type policy was also exercised against an absent destination:
it reported 9,854 direct policy failures, blocked the remaining 5,794 cells,
and did not create the `Grass` directory. An explicit replacement test with one
synthetic stale leaf returned a terminal stale-CGID error before output-run
preparation or any publication and preserved the sentinel SHA-256. No game
process, NGIO, user profile,
Steam/Proton prefix, or Fluorine configuration was read or launched.

## Scene-query core and output-inventory documentation audit

- Date: 2026-08-17
- Scope: landed core behavior; documentation-only follow-up
- Runtime launch: none
- Version change: none

The landed core decodes GRAS `OBND` as signed minima/maxima and exposes a
post-slope/pre-tail query with unchanged, rejected, relocated, unsupported, and
query-error statuses plus six independent counters. Relocation fails closed
unless height is finite and changed and the normal is finite and unit length
within the implemented squared-length tolerance. Successful relocation
intrinsically persists fit-to-slope.

Source citations are `offline/src/GrassRecords.cpp:58-72`,
`offline/include/ogc/GrassSceneQuery.h:13-62`, and
`offline/src/BaseLandCompiler.cpp:156-170,448-570`. Project-authored coverage is
in `offline/tests/PackedInstanceTests.cpp:635-659` and the scene-query cases
beginning at line 3063. CLI evidence is
`offline/tools/CompilePlan.cpp:648-656,1600-1661,2000-2011,2128-2139`: the
current mode is explicitly `primary-terrain-only`, emits all scene counters,
and rejects unsafe, stale, duplicate-case, or mismatched-case CGID inventories
in both write modes. No build result is newly claimed by this documentation-only
audit; it records the already-landed implementation and focused tests.

A disposable regression against the current LZ4-enabled CLI additionally
confirmed that plan and base-LAND runs emit
`scene_query_mode:"primary-terrain-only"` and six zero scene totals. Synthetic
stale and mismatched-case CGID inventories both returned nonzero, attempted and
published zero files, and retained the only fixture leaf with SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
The case conflict remained a per-cell failure followed by `complete`; the stale
leaf produced the documented terminal run-level `error`. Disposable logs and
fixtures were kept outside the repository; no game was launched.

## OfflineGrassCore 0.2.1 collision-prerequisite regression

- Date: 2026-08-17
- Standard build: `./scripts/build-offline.sh`, exactly four jobs, 5/5 tests
- Pinned-LZ4 build: `build/offline-lz4`, exactly four jobs, 5/5 tests
- Runtime launch: none

Skyrim.esm plus Update.esm produced a resolved inventory of 713,023 winning
REFR/ACHR records. Of those, 712,929 decoded, 93 were deleted tombstones, and
one official REFR-to-SPEL link remained an explicit invalid-base-type status.
All malformed, unresolved, missing-base, and deleted-base counters were zero.

The fresh 0.2.1 terrain-only generator run took 19.06 seconds at 462,268 KiB
peak RSS and published all 15,648 files totaling 438,678,257 bytes. Independent
four-process inspection reported 21,465 types, 62,174 patches, 13,600,394
instances, and zero strict round-trip failures. The sorted filename-plus-file-
SHA-256 manifest exactly matches the prior 0.2.0 corpus and hashes to
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`.
Scene-query totals are all zero under the declared
`scene_query_mode:"primary-terrain-only"`.

## Base-object definition inventory

- Date: 2026-08-17
- Build directory: `build/offline` (`Release`)
- Build command: `cmake --build build/offline --parallel 4`
- Result: successful, 6/6 CTest targets passed
- Runtime launch: none
- Implementation fixtures: project-authored only

The new dedicated target `offline_base_object_records_tests` passed synthetic
coverage for all 23 generic-model type gates, ARMO/no-model/NPC categories,
required signed `OBND`, strict optional `MODL`, explicit failure statuses,
later-winning override provenance, and first-reference-order deduplication.
The implementation was added to the existing core without scene, CompilePlan,
or generator integration.

A later read-only Skyrim.esm-plus-Update.esm diagnostic used the new inventory
without launching the game or reading BSA/NIF/profile/prefix data. It reported
713,023 requests, 93 skipped tombstones, 15,970 unique bases, 12,185 decoded
models, 822 absent generic models, 233 ARMO schemas, 262 no-model schemas, 2,467
NPC_ schemas, and one unsupported SPEL base; every malformed/missing/deleted
counter was zero. Reusing the existing winner/resolver snapshot, reserving only
placed winners, and releasing the wide winner vector before reference
materialization reduced the complete diagnostic from approximately 819 MiB to
725,080 KiB peak RSS (0.93 seconds) with unchanged placed-reference counts.
The final compact-index five-master extension completed in 1.32 seconds at
936,828 KiB and produced
19,684 unique bases, including the same SPEL exception and one explicit deleted
winning base (`skyrim.esm:000BD6A5`, first referenced by REFR `0010C5CD`).

## Compact winning-record index

- Date: 2026-08-17
- Build directory: `build/offline` (`Release`)
- Build command: `cmake --build build/offline --parallel 4`
- Result: successful, 8/8 CTest targets passed
- Runtime launch: none
- Inputs: project-authored synthetic fixtures only

The dedicated `offline_winning_record_index_tests` target validates immutable
live/deleted/missing and type lookup, source provenance, deterministic order,
one owned string per distinct plugin, the exact 20-byte row, empty input, and
failures for duplicate keys, invalid source indices, or inconsistent deletion
state. It also verifies the opaque dense ID returned by successful lookups,
reverse lookup through the owning index, and no ID for a missing record.

Its Release memory benchmark built 100,000 winners across ten plugins in 7 ms.
The completed index estimated 2,000,672 owned bytes and completed 100,000 live
lookups in 3 ms. Timings are informational and are not test thresholds. A later
integration shares that index across the diagnostic placed-reference and base-
object lookups and produces the memory/count results immediately above.
CompilePlan and scene construction remain unchanged; no game asset, profile, or
private capture was read for the index implementation.

## Read-only stock collision-NIF inventory

- Date: 2026-08-17
- Repository build: unchanged
- Runtime launch: none
- Asset extraction: none
- Explicit source order: Meshes1, then Meshes0
- LZ4-frame support: pinned 1.10.0 active

A disposable `/tmp` diagnostic reused the current plugin/inventory and BSA APIs
and scanned decoded NIF bytes only in memory. From 12,185 decoded generic bases,
8,141 distinct normalized model paths were requested. It found 8,135, retained
six misses, and reported zero normalization, spelling-collision, read,
decompression, or structural NIF-framing errors. Archive provenance was 925
paths from Meshes1 and 7,210 from Meshes0.

Of the found paths, 7,051 contain `bhk*` blocks. The scan counted 22 collision
block types and 86 exact co-occurrence signatures; 5,540 files contain the
compressed-mesh/data/MOPP trio. The two dominant standard collision-object
chains cover 5,372 files. Structural roots were 7,985 `BSFadeNode`, 114
`BSLeafAnimNode`, 35 `BSTreeNode`, and one `NiNode`.

Inventory construction took 466 ms, BSA indexing 4 ms plus 7 ms, and all asset
resolution/decode/structural scans 192 ms. Total internal time was 674 ms;
`/usr/bin/time -v` reported 0.71 seconds wall time and 730,316 KiB peak RSS.
The diagnostic and decoded bytes were deleted. No code/test build result or
collision-parser capability is claimed by this documentation-only audit.

## Canonical SSE NIF block directory

- Date: 2026-08-17
- Build directory: `build/offline` (`Release`)
- Build command: `cmake --build build/offline --parallel 4`
- Test command: `ctest --test-dir build/offline --output-on-failure -j4`
- Result: successful, 11/11 CTest targets passed
- Runtime launch: none
- Inputs: project-authored synthetic fixtures only

The dedicated `offline_nif_block_directory_tests` target validates canonical
SSE header and table framing, exact block offsets/spans including zero-size
blocks, owned type/string/group/root metadata, empty directories, zero/multiple/
repeated roots, every strict prefix truncation, bounded counts and checked
extents, invalid indices and declared string sizes, and exact-footer rejection
of invalid roots or trailing bytes.

The parser intentionally stops at the directory boundary. It does not decode
NiAVObject, transform, collision-object, body, shape, compressed-mesh, MOPP,
vertex, or index payloads and does not alter the existing grass-specific NIF
geometry parser. No stock asset, plugin, BSA, game profile, prefix, runtime, or
private capture was read.

A separate read-only private coverage run subsequently decoded all 8,135 found
NIFs from the exact F-077 stock snapshot with production
`DecodeSseNifBlockDirectory`: every status was `ready`, all 228,762 block views
were consistent, and root types exactly matched the earlier independent audit.
The run measured 0.71 seconds and 715,332 KiB peak RSS. This is a coverage
cross-check, not part of the committed synthetic acceptance suite.

## Immutable physical-reference authoring index

- Date: 2026-08-17
- Build directory: `build/offline`
- Build command: `cmake --build build/offline -j4`
- Test command: `ctest --test-dir build/offline --output-on-failure`
- Result: successful, 11/11 CTest targets passed
- Runtime launch: none
- Inputs: project-authored synthetic fixtures only

The dedicated `offline_physical_reference_index_tests` target validates the
exact 44-byte row, deterministic order under permuted inventory input, dense
WRLD/CELL/coordinate identity, CELL singleton and duplicate-coordinate
blockers, exact counters/storage accounting, local/global incomplete-inventory
policy, deleted tombstones, matching optional enable-graph provenance, complete
inventory enforcement, finite transforms, and the centralized allowed-base
predicate.

Every retained exterior identity carries the RNAM-merge blocker; no test or API
can clear it without a future typed proven-merge input. Group-8, group-10,
XESP, and initial-disable cases likewise remain status-bearing blockers rather
than scene decisions. This build read no stock plugin, archive, NIF, profile,
prefix, private capture, or runtime data and launched no game.

## Stock authoring-index diagnostic integration

- Date: 2026-08-17
- Build directory: `build/offline`
- Build command: `cmake --build build/offline -j4`
- Test command: `ctest --test-dir build/offline --output-on-failure`
- Test result: successful, 11/11 targets passed
- Stock command: `offline_load_order_scan Skyrim.esm Update.esm`
- Stock result: exit zero, 1.30 seconds, 972,644 KiB peak RSS
- Runtime launch: none

The diagnostic built 712,929 enable/physical authoring nodes/rows from 713,023
winning references. Ninety-three deleted winners remained tombstones and the
one official invalid-base entry became a CELL-local incomplete blocker; the
global physical blocker bitmask was zero. Its 17,682 live CELL buckets comprised
621 interior and 17,061 exterior cells, with zero malformed CELLs and 68 cells
participating in duplicate worldspace/coordinate identities. Every exterior
bucket retained the unknown-RNAM blocker.

The final per-CELL counter pass reported 17,644 effective blocked buckets:
one incomplete-direct, 618 persistent-attachment, zero visible-distant, 935
enable-state, and 17,061 RNAM-merge-unknown cells, with overlaps. The other 38
interior buckets remain only authoring-index-clean; collision bodies and scene
readiness are outside this result.

Physical persistent storage was 35,596,656 bytes: 707,280 bucket,
31,368,876 fixed 44-byte row, and 3,520,500 dense-lookup bytes. The enable graph
reported 23,268 relations, 23,266 decoded-node parents, two valid external
parents, and zero missing/deleted/invalid/unavailable parents or cycles.

Decoding every source WRLD definition in plugin/record order and then building
the compact occurrence index produced 50 definitions, 11,333 blocks, and
193,930 occurrences. All WRLD targets were live. Reference targets were 193,913
live and 17 deleted, with no missing, wrong-type, or invalid FormIDs. The index
retained 153,097 source-local duplicate FormID flags, 24,683 exact-duplicate
flags, and 152,282 outer/containing coordinate mismatches. Its exact logical
used storage was 7,301,010 bytes.

The stock masters were read in place and only disposable `/tmp` output/time
logs were written. No BSA, NIF, profile, prefix, private capture, Fluorine
state, or Skyrim process was accessed. The diagnostic printed authoring status;
it did not merge RNAM, attach references, create a collision scene, or invoke
CompilePlan/generation.

## Canonical SSE NIF relational scene graph

- Date: 2026-08-17
- Build directory: `build/offline`
- Build command: `cmake --build build/offline --parallel 4`
- Test command: `ctest --test-dir build/offline --output-on-failure -j4`
- Result: successful, 12/12 CTest targets passed
- Runtime launch: none
- Committed fixtures: project-authored synthetic bytes only

The new target validates the common canonical-SSE AV prefix for all 43
registered NiAVObject descendants, common child/effect arrays for all 19 nodes,
five exact node layouts, bounded references, finite/nonzero/invertible
transforms, child-only parent/reachability, roots, parents, cycles, leaf targets,
unsupported reachable suffixes, and orphan handling. The API names the result
`RelationallyComplete()` to prevent interpreting prefix/topology closure as
full payload, collision, asset, or scene readiness.

A separate authorized private run reused the exact F-077/F-079 input hashes,
explicit Meshes1-then-Meshes0 order, and pinned LZ4 1.10.0. It found the same
8,135/8,141 paths with zero read/directory error. All 8,135 sole roots decoded
exactly; 7,504 files were relationally complete and 631 reported explicit
incomplete traversal behind 1,189 reachable opaque node suffixes. There were
15,691 exact nodes, 32,295 common-prefix AV leaves, and 179,587 opaque blocks,
with no malformed graph status. The parse loop measured 269 ms and the process
1.12 seconds at 735,840 KiB peak RSS. No asset was extracted or retained; all
temporary harness files and decoded bytes were deleted.

## Canonical SSE compressed-MOPP serialized-layout audit

- Date: 2026-08-17
- Build/test: not run; documentation-only pinned-source audit
- Runtime launch: none
- Asset/profile/prefix access: none

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
established exact canonical-SSE serialized fields, reference roles, sizes, and
version gates for the dominant collision-object, rigid-body, MOPP,
compressed-shape, and compressed-shape-data chain. Pinned CommonLibSSE-NG
commit `b93280e832f263dbef44e44cbe2936622a02f91a` was used only to identify
loaded-layout mismatches and the loader-conversion boundary.

This pass added F-084, the focused serialized-layout note, and a bounded
loader-conversion experiment. It implemented no parser, read no stock or mod
asset, launched no process, and made no compressed-geometry, MOPP, filter,
body-transform, or scene-readiness claim.

## Dominant serialized collision-chain core

- Date: 2026-08-17
- Build directory: `build/offline`
- Build command: `cmake --build build/offline --parallel 4`
- Test command: `ctest --test-dir build/offline --output-on-failure -j4`
- Result: successful, 13/13 CTest targets passed
- Runtime launch: none
- Committed fixtures: project-authored synthetic bytes only

The dedicated target validates exact owned records for the F-084 five-block
chain, internal same-directory relational binding, local-owner handling with an
unrelated incomplete branch, pointer/child distinctions, both rigid names, all
raw MOPP/CMSD width traps, strict EOF/prefix handling, references, types,
cycles, finite scene-use floats, Boolean encoding, conservative independent and
aggregate allocation policy, and semantic-unsupported counts. No API returns
triangles, runtime filters/bodies, hits, or scene readiness.

The authorized private post-F-086 cross-check reused the exact F-077 hashes,
ordered archives, and pinned LZ4 1.10.0. All 8,135 found graph inputs were
ready. Root-owner results were 5,108 serialized-ready, 1,844 absent attachments,
and 1,183 explicit alternative-type chains, with zero malformed, cap,
constraint, named-material, or convex-piece status. Maximum MOPP size was
123,867 bytes and all observed vector counts cleared the conservative policies.
The process took 1.14 seconds at 735,680 KiB peak RSS. It extracted or retained
no asset; temporary sources, executables, and decoded bytes were deleted.

## Canonical SSE stock-reached node suffixes

- Date: 2026-08-17
- Build directory: `build/offline`
- Build command: `./scripts/build-offline.sh --parallel 4`
- Result: successful, 13/13 CTest targets passed
- Runtime launch: none
- Committed fixtures: project-authored synthetic bytes only

The scene-graph target validates all seven F-086 suffix field orders, raw
flags/selectors, every strict truncation prefix and trailing byte, all four
non-finite ordered-bound positions, nullable/in-range multibound reference
framing, and the non-topology roles of multibound and switch fields. The F-085
disposable read-only harness separately returned 8,135 graph-ready files with
zero incomplete or malformed result and retained no decoded asset bytes.

## Relational scene-graph allocation hardening

- Date: 2026-08-17
- Focused build: `cmake --build build/offline --target offline_nif_scene_graph_tests offline_nif_collision_chain_tests --parallel 4`
- Focused test: `ctest --test-dir build/offline --output-on-failure -R 'offline_nif_(scene_graph|collision_chain)_tests' --parallel 4`
- Result: successful, 2/2 focused targets passed
- Runtime launch and asset access: none

The added adversarial fixture uses three individually valid counted reference
arrays whose combined decoded metadata exceeds the new conservative eight-MiB
graph budget. It returns `decodedStorageLimit` before the aggregate allocation;
the collision-chain target confirms the same internally constructed graph path
remains valid for ordinary inputs. A requested ASan/UBSan configuration could
not link because this host lacks `/usr/lib64/libasan.so.8.0.0`; the two focused
targets separately passed with libstdc++ debug iterators and assertions. No
sanitizer success is claimed.

## Offline Grass Core 0.2.1 — bounded NIF collision-asset catalog

- Date: 2026-08-20
- Result: Successful Release build and focused/full synthetic validation
- Runtime launch: none
- Proprietary game/plugin/archive/NIF/profile/capture access: none

The standard Release helper completed against the existing Unix Makefiles tree;
Ninja is not installed on this host, so the helper selected Unix Makefiles:

```text
./scripts/build-offline.sh
```

The equivalent explicit commands used while preserving the configured tree
were:

```text
cmake -S offline -B build/offline -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/offline --parallel 4
ctest --test-dir build/offline --output-on-failure --parallel 4
```

All 14/14 CTest targets passed, including
`offline_nif_collision_asset_catalog_tests`. The dedicated target was also run
directly after the catalog edits and passed 1/1:

```text
cmake --build build/offline --parallel 4 --target offline_nif_collision_asset_catalog_tests
ctest --test-dir build/offline -R offline_nif_collision_asset_catalog_tests --output-on-failure
```

The configured pinned-LZ4 Release tree was usable without an explicit
reconfiguration from unrelated environment state and was validated with the
required commands:

```text
cmake --build build/offline-lz4 --parallel 4
ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4
```

That matrix also passed 14/14, including the catalog target after the existing
tree regenerated its test files. Both trees used at most four build/test jobs.
The tests use only project-authored synthetic bytes and do not establish native
loader conversion, triangles, Havok semantics, scene membership, attachment,
MOPP execution, collision queries, or query ordering.

## Offline Grass Core 0.2.1 — compile-plan CLI control boundary

- Date: 2026-08-20
- Result: Successful Release build, parser target, process probes, and full
  synthetic validation
- Runtime launch: none
- Proprietary game/plugin/archive/NIF/profile/capture access: none

The dedicated parser/control target was built and run with at most four jobs:

```text
cmake --build build/offline --parallel 4 --target offline_compile_plan_cli_tests offline_compile_plan
build/offline/offline_compile_plan_cli_tests
```

The focused target passed. Process probes were:

```text
build/offline/offline_compile_plan --help
build/offline/offline_compile_plan -h
build/offline/offline_compile_plan --version
build/offline/offline_compile_plan --unknown-option
```

The first three exited zero and printed human-readable control text, including
`OfflineGrassCore 0.2.1`; the unknown-option probe exited nonzero and emitted
exactly one schema-1 `error` object. Help/version probes used intentionally
nonexistent trailing paths and performed no plugin, settings, asset, or output
directory I/O.

The required standard matrix was run exactly as:

```text
./scripts/build-offline.sh
```

It completed successfully with 15/15 CTest targets passing, including
`offline_compile_plan_cli_tests`, under the repository's warning-as-error
policy. The configured pinned-LZ4 tree was also usable and was validated with:

```text
cmake --build build/offline-lz4 --parallel 4
ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4
```

That matrix completed successfully with 15/15 CTest targets passing. The direct
tests use only project-authored command-line values and assert strict numeric,
generation-policy, plugin-boundary, control-output, and alias-provenance
behavior. This validation establishes CLI control behavior only; it does not
establish automatic discovery, collision-aware generation, loader conversion,
triangles, scene membership, physical attachment, MOPP execution, query
behavior, or GUI integration.

## Offline Grass Core 0.2.1 — fail-closed exact resume policy

- Date: 2026-08-20
- Result: Successful Release build, focused resume/file/parser tests, and full
  synthetic validation
- Runtime launch: none
- Proprietary game/plugin/archive/NIF/profile/capture access: none

Focused synthetic checks were run with no more than four jobs:

```text
cmake --build build/offline --parallel 4 --target offline_cgid_output_run_tests offline_compile_plan_cli_tests offline_compile_plan
ctest --test-dir build/offline -R 'offline_(cgid_output_run|compile_plan_cli)_tests' --output-on-failure --parallel 4
```

Both focused targets passed (2/2). The output-run tests use temporary
project-authored files and cover missing, exact, same-size changed, malformed,
truncated, extended, nonregular, symlink, mixed reused/new, no-overwrite,
policy-misuse, and preflight-to-final disappearance cases. The parser target
covers generation-only resume and mutual exclusion with replacement. A safe
process probe also showed `--resume-identical` in help and one schema-1 error
object with nonzero status for the mutually exclusive resume/replace options.

The standard Release matrix was run exactly as:

```text
./scripts/build-offline.sh
```

It completed successfully with 15/15 CTest targets passing under the repository
warning-as-error policy. The configured pinned-LZ4 tree was validated with:

```text
cmake --build build/offline-lz4 --parallel 4
ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4
```

That matrix also completed successfully with 15/15 CTest targets passing. The
tests establish only the deliberate offline exact-byte resume policy. They do
not establish native Skyrim cache reuse, hash-only identity, overwrite-on-
mismatch, stale cleanup, rollback/journaling, hostile-race-proof handles,
collision behavior, or GUI integration.

## Controlled pinned-LZ4 exact-resume corpus

- Date: 2026-08-20
- Result: **Confirmed** controlled offline CLI validation; no runtime launch
- Inputs: explicit `Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`, and
  `Skyrim - Meshes0.bsa` from the documented stock installation
- Asset precedence: `Skyrim - Meshes1.bsa`, then `Skyrim - Meshes0.bsa`
- Plugin order: `Skyrim.esm`, then `Update.esm`
- Empty-cell policy: explicit `--allow-unverified-empty-cgid`
- Output/log root: disposable `/tmp/ogc-resume-validation.<nonce>/`, removed
  after validation

The exact command shape (with the disposable nonce redacted) was:

```bash
build/offline-lz4/offline_compile_plan \
  --generate-grass /tmp/ogc-resume-validation.<nonce>/Grass \
  [--resume-identical] \
  --allow-unverified-empty-cgid \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes1.bsa" \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes0.bsa" \
  "$PWD/Skyrim Special Edition/Data/Skyrim.esm" \
  "$PWD/Skyrim Special Edition/Data/Update.esm"
```

The create-new run exited 0 in 19.03 seconds and produced exactly 15,648
regular CGID leaves totaling 438,678,257 bytes. The deterministic manifest was
the SHA-256 of sorted `relative-leaf + leaf-SHA-256` lines and was
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`. Its
schema-1 complete event reported 15,648 attempted/published files, zero failed
files, and 438,678,257 published bytes.

The all-existing resume run exited 0 in 23.48 seconds. Its preflight reported
15,648 identical files, zero missing files, and 438,678,257 identical bytes;
the complete event reported zero attempted/published/failed files, 15,648
reused files, zero published bytes, and 438,678,257 reused bytes. `jq` accepted
the complete NDJSON stream and the manifest remained byte-for-byte unchanged.

For the mismatch case, `AlftandWorldx-001y-001.cgid` was replaced only inside
the disposable output with the bytes of `AlftandWorldx-001y-002.cgid`. The
original target SHA-256 was
`6caec43e6bc99c1dfc082d6c5c1a6e3d9ed58a1c59fbae7bbb7a31006adf7e04`; the
replacement/source SHA-256 was
`df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119`. Resume
exited 1 in 17.11 seconds with the target cell classified as
`resume-preflight-mismatch`, 15,647 exact candidates, one failed cell, and
zero attempted/published writes. A before/after manifest comparison confirmed
no file changed during the failed run, and the mismatched target hash was
preserved until restoration from the outside backup.

For the mixed case, `AlftandWorldx-001y0000.cgid` was moved outside `Grass` and
then restored by resume. The run exited 0 in 23.50 seconds with 15,647
preflight-identical files, one missing file, exactly one attempted/published
file, 45,679 published bytes, and 438,632,578 reused bytes. The regenerated
leaf SHA-256 was
`6b304746886dfc0a88a81f0563e080f10c5ed153ce39581ae02d72d89315ae94`, matching
the saved original, and the final manifest matched the create-new digest.

The existing strict inspector was run over every final leaf with four workers:

```bash
find /tmp/ogc-resume-validation.<nonce>/Grass -type f -name '*.cgid' -print0 \
  | xargs -0 -n1 -P4 build/offline-lz4/offline_cgid_inspect
```

It exited 0 in 2.52 seconds. `jq` validated its NDJSON: 15,648 complete
events, 438,678,257 bytes, 21,465 serialized types, 62,174 patches,
13,600,394 instances, and zero `roundtrip_bytes_exact:false` results. This
strict container validation does not establish collision semantics, scene
membership, Havok conversion, or native Skyrim cache behavior.

The disposable root was explicitly removed after the recorded checks. It
contained 438,678,257 bytes of generated CGID leaves plus 175,638,142 bytes of
NDJSON, manifests, timing logs, and recoverable test copies, for 614,316,399
bytes total (approximately 438 MB of cache bytes and 614 MB including logs).
The generated corpus is unrecoverable except by rerunning the command. No
Skyrim process, NGIO, mod-manager/profile state, reserved modded-game path, or
private capture was accessed.

## 2026-08-20 - Normalized REFR placement diagnostic validation

The bounded placement implementation now includes the separately opt-in
`--private-reference-placement-manifest` JSONL serializer and trusted atomic
delivery. It validates lexical/symlink/hardlink aliases across all three
private outputs before plugin reads, builds exact placement and owner-content
provenance only for placement mode, and prepares placement JSON before any
private writer is invoked. The serializer is capped at 512 MiB logical bytes,
emits all summary rows, and emits AABB/digest/triangle count only for
normalized-ready rows. CLI CTest covers help/version, missing/duplicate option,
alias, and missing-plugin no-output safety; focused index tests cover shared
assets, semantic failures, aggregate work, provenance joins, and transactional
caps. Existing public schema-2 and two older private outputs remain unchanged.
Validation completed with `cmake --build build/offline --parallel 4` and
`ctest --test-dir build/offline --output-on-failure --parallel 4`: 28/28
tests passed. The pinned-LZ4 configuration likewise completed
`cmake --build build/offline-lz4 --parallel 4` and CTest 28/28 passed. Safe
CLI smokes returned success for help/version and failure for missing or
duplicate placement paths and a missing plugin without creating an output.
The pure test deliberately avoids pinning libm-dependent half-pi residual bits;
the defensive binary64-overflow status is unreachable with validated finite
binary32 inputs, while reachable binary32 range overflow is covered. Failure
diagnostics also suppress error text when its capacity cannot fit the caller's
retained-byte limit; focused tests cover tiny-cap preflight and zero-scale
failures.
## 2026-08-21 — Primitive authoring-catalog propagation

**Result:** Confirmed by the focused authoring fixture; no game launch or
private/proprietary input was used. The immutable authoring join now carries
primitive raw chain status plus serialized status, chain presence, blocker bits,
bounded error text, and typed kind from catalog owner to asset and bound
reference without copying primitive payload arrays. The intentional constrained
chain retains its typed payload and counts as kind coverage but not
serialized-ready coverage; all other primitive failures are chainless, and
CMSD-only statuses are rejected. The join recomputes
owner/ready/kind/unsupported source catalog counters before retaining output
and rejects malformed counter, status, chain, or kind accounting
transactionally. Existing MOPP/CMSD results remain unchanged.

At that checkpoint the public `collision-asset-selection` event was diagnostic
schema 4 (superseded by schema 5 in the demand-filtered report below) with
explicit `primitive_serialized_*` aggregate asset/reference fields. The
aggregate-only `collision-asset-catalog` event remains schema 3. The private
reference manifest includes the bounded primitive metadata at reference,
asset, and owner level, including raw chain and aggregate serialized status;
this remains serialized coverage only and does not
claim conversion, units, transforms, scene membership, query, or generation
readiness.

Focused disposable build and test:

```text
cmake -S offline -B /tmp/offline-primitive-build -DBUILD_TESTING=ON \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/offline-primitive-build -j4 \
  --target offline_collision_authoring_inventory_tests \
          offline_nif_collision_asset_select
/tmp/offline-primitive-build/offline_collision_authoring_inventory_tests  # passed
ctest --test-dir /tmp/offline-primitive-build --output-on-failure \
  -R 'offline_collision_authoring_inventory_tests|offline_nif_collision_asset_select_cli_tests' # 2/2 passed
```

The focused authoring fixture covers all four primitive kinds, constrained
chain owner/asset/reference propagation, explicit MOPP-only and
unavailable/zero/multiple/missing-binding statuses, blockers/errors and
retained strings, deterministic repeat, malformed source counter/status/chain
cases, and production private-reference serialization of raw plus aggregate
status. CLI help and the existing catalog-only/private-output compatibility
checks pass; catalog-only help remains valid and incompatible private
destinations are not created.

## 2026-08-21 — Direct primitive collision catalog checkpoint

## Offline exact serialized primitive slice

- Result: **Confirmed** project-authored parser/catalog tests; no game launch.
- Build directory: disposable `/tmp/ogc-primitive-build-make` (Unix Makefiles,
  Debug, `BUILD_TESTING=ON`); no build artifacts were added to the repository.
- Focused build:

```text
cmake --build /tmp/ogc-primitive-build-make --parallel 4 \
  --target offline_nif_collision_chain_tests \
          offline_nif_collision_asset_catalog_tests \
          offline_nif_collision_asset_select
```

The direct chain and catalog executables passed. The complete synthetic CTest
matrix passed 28/28 with `ctest --test-dir /tmp/ogc-primitive-build-make
--output-on-failure --parallel 4`. Fixtures cover both rigid-body names, all
four direct leaves, non-adjacent indices, nullable pointers, truncation,
trailing bytes, non-finite values, invalid counts, caller caps, wrong/null/
wrapper references, deterministic typed variants, catalog joins, and retained
capacity accounting. Existing MOPP/CMSD and authoring tests remain green.

The controlled read-only stock census used the project `Skyrim Special
Edition/Data/Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`, and `Skyrim -
Meshes0.bsa` sources with the existing pinned-LZ4 tree and the new bounded
`--catalog-only` diagnostic (no authoring inventory, private manifest, asset
extraction, or runtime launch):

```text
build/offline-lz4/offline_nif_collision_asset_select --catalog-only \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes1.bsa" \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes0.bsa" \
  "$PWD/Skyrim Special Edition/Data/Skyrim.esm" \
  "$PWD/Skyrim Special Edition/Data/Update.esm"
```

The reproducible schema-3 aggregate was: 12,185 selected requests, 8,141
distinct assets, 8,135 decoded assets, 6 not found, 49,175 reachable AV
objects, 7,917 collision owners, 5,722 serialized MOPP-ready owners, and
1,896 parsed direct primitive owners. Primitive kinds were 362 box, 18 sphere,
214 capsule, and 1,302 convex-vertices; 1,719 direct primitive results were
serialized-ready and 177 retained exact payloads with semantic unsupported
status. The primitive slice therefore adds 1,719 exact direct serialized
owner results to this controlled stock catalog census; it does not claim native
collision/query or triangle coverage. Catalog retained bytes were 66,848,549.

The standard non-LZ4 build was not used for this census because compressed BSA
entries correctly fail closed without the optional decoder. No runtime process
was launched or touched.

The public collision-selection diagnostic is schema 4 and reports aggregate
primitive shape/status counters only for its authoring fields; the
`--catalog-only` collision-asset-catalog event remains schema 3. The opt-in
private manifest originally labeled each JSONL entry `manifest_schema:2`; the
current schema-3 checkpoint at the top of this report adds serialized rigid
transform bits. Neither schema emits raw NIF payloads. Native units,
transforms, wrappers, Havok overlap/ray behavior, scene membership, and CGID
promotion remain unsupported/Unknown.

## 2026-08-21 — Direct primitive recovery verification

- Corrected the parser boundary so `--catalog-only` rejects each private-output
  option immediately after argument parsing. The focused CLI test covers both
  separated and `=` forms for all three options, standalone catalog-only help,
  stable nonzero errors, empty stdout, and no private output creation.
- Expanded the direct-chain fixtures to exhaustive truncation prefixes,
  trailing-byte, and representative non-finite tests for box, sphere, capsule,
  and convex leaves. Malformed and resource-limit paths assert no partial
  primitive chain. Catalog fixtures dynamically cover all four kind counters,
  preserve MOPP `serializedReadyOwners` behavior, and verify deterministic
  retained storage.
- Validation (all with at most four build jobs):

  ```text
  cmake --build build/offline --parallel 4                         # passed
  ctest --test-dir build/offline --output-on-failure --parallel 4   # 28/28 passed
  cmake --build build/offline-lz4 --parallel 4                     # passed
  ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4 # 28/28 passed
  cmake --build build/offline --parallel 4 --target offline_nif_collision_chain_tests offline_nif_collision_asset_catalog_tests offline_nif_collision_asset_select # passed, Release/NDEBUG
  ctest --test-dir build/offline --output-on-failure -R 'offline_nif_collision_chain_tests|offline_nif_collision_asset_catalog_tests|offline_nif_collision_asset_select_cli_tests' # 3/3 passed
  python3 -m unittest discover -s tests -p 'test_*.py' -q          # 56/56 passed
  python3 -m compileall -q tools tests                              # passed
  bash -n scripts/build.sh scripts/build-container.sh               # passed
  git diff --check                                                   # passed
  ```

  No game process, profile, proprietary asset, runtime capture, upstream
  artifact, or private output was accessed or created.

## 2026-08-21 — Demand-filtered CMSD authoring materialization

**Result:** Confirmed by production inventory fixtures and the full validation
matrices. `BuildCollisionAuthoringInventory` now performs a deterministic
physical-reference demand prepass before any CMSD input measurement or local
decode. Only bound `directCellCandidate` rows demand geometry; valid
sole-owner serialized-ready assets without demand receive `notDemanded` and
consume zero CMSD input/triangle/retained-geometry work. Structural catalog and
owner statuses remain unchanged, and shared assets are decoded once.

At that checkpoint, the full `collision-asset-selection` event was diagnostic
schema 5 (superseded by schema 6 in the normalized-transform checkpoint) and reports
raw `authoring_assets_geometry_demanded` ordinals plus
`authoring_assets_geometry_decode_attempted`,
`authoring_assets_geometry_decode_skipped_not_demanded`,
`authoring_requested_input_elements`, and
`authoring_requested_input_bytes`. Catalog-only remains schema 3. Private
reference output includes independent reference demand and prefixed asset
demand/status fields. Existing limits were not raised; a demanded over-cap
chain still returns transactional `resourceLimit`, while the same undemanded
chain skips successfully. No units, native MOPP execution, transforms, native
membership, queries, or generation behavior were enabled.

Focused executable coverage now includes NPC, blocked, persistent, visible,
unsupported-group, missing-binding, no-reference, shared-demand, deterministic
repeat, and over-cap demanded/undemanded cases. Existing owner-attachment and
reference-placement tests remain green for eligible direct references.

The authorized pinned-LZ4 two-master full selection (`Skyrim.esm`, `Update.esm`,
`Meshes1.bsa`, and `Meshes0.bsa`) completed twice with byte-identical 2,986-byte
schema-5 output (SHA-256
`a3c7c50acbf72df610a2d7785cb191e5afd9b7232d6cbabe25ff8f8f1321a03e`). The
public result contained 8,141 distinct assets, 8,135 decoded assets, 7,917
collision owners, 5,722 serialized-ready MOPP owners, and 1,896 direct
primitive owners / 1,719 serialized-ready primitive owners (362 box, 18
sphere, 214 capsule, 1,302 convex-vertices). Demand filtering marked 311 raw-
demanded asset ordinals, attempted 205 otherwise-decodable sole-owner assets,
and skipped 5,085 as `notDemanded`, requesting 307,276 CMSD input elements /
669,268 bytes. Structurally failed bound direct candidates are raw-demanded
but not decode attempts, and reference demand is independently true only for
bound direct candidates. All 205 attempted assets retained the existing
`unsupportedTransform` blocker, yielding zero ready assets and zero
materialized triangles. Primitive serialized authoring asset statuses were
ready 1,161 / catalog-unavailable 6 / zero-owner 1,084 / multiple-owner 417 /
owner-not-ready 5,473; reference statuses were ready 155,850 /
catalog-unavailable 11 / zero-owner 152,305 / multiple-owner 23,273 /
owner-not-ready 331,581 / missing-binding 49,909. This is evidence of bounded
demand filtering only; it does not promote native collision, transforms,
queries, or generation.

## 2026-08-24 — Cmdline-shape refusal diagnostic

- `cmake --build build/offline --parallel 4` — passed.
- `ctest --test-dir build/offline --output-on-failure --parallel 4` — 30/30 passed.
- `cmake --build build/offline-lz4 --parallel 4` — passed.
- `ctest --test-dir build/offline-lz4 --output-on-failure --parallel 4` — 30/30 passed.
- `python3 -m unittest -v tests/test_large_ref_cmdline_shape_refusal.py
  tests/test_large_ref_root_census.py` — 27/27 passed.
- `python3 -m unittest discover -s tests -p 'test_*.py' -q` — 301 passed,
  one skipped.
- `python3 -m py_compile tools/*.py`, `python3 -m compileall -q tools tests`,
  `bash -n scripts/run-oracle-large-ref-merge-isolated.sh`, and `git diff
  --check` — passed.

The one post-gate direct-child Fixture A run returned status 3 with a strictly
validated private structural refusal artifact. Fixture B and all
acceptance/release/ACK paths were absent. Static fault injection also confirmed
that incomplete artifact/sidecar residue is retained fail-closed, replacement
bytes are preserved, and the external validator cannot promote partial output;
no live action was performed for this review repair.
# Synthetic mapped-image identity validation

## 2026-08-24

The pinned image `localhost/grass-oracle-builder:latest` (image ID
`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5`) built
the two project-owned PE targets in separate Windows Debug and Release trees
with `cmake --build ... --parallel 4`:

- Debug A, 172,032 bytes, SHA-256
  `a48a31847c2e97c1dc0e61b52640d0ff13252f21613376671364f45323abfdfc`.
- Debug B, 172,032 bytes, SHA-256
  `0aac93a2cf76fb7cc4c2e32a44b22849bba45fa8fb7beeb332438ccc43d6e146`.
- Release A, 28,160 bytes, SHA-256
  `32fef57db021da95aa9fce5822d3cdd52694bf3b19717a9f86d3333a8141afe6`.
- Release B, 27,648 bytes, SHA-256
  `3b9576c9fe30829818436fbbd6bf1b0d1b1d201a44b00c51d878f7111053105e`.

The exact selected Proton 10.0 inputs used by the one authorized run were:

- `proton`: `f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e`;
- `files/bin/wineserver`:
  `e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149`;
- `files/bin/wine64`:
  `0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35`;
- `files/lib/wine/x86_64-unix/ntdll.so`:
  `fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3`; and
- `files/lib/wine/x86_64-windows/ntdll.dll`:
  `99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f`.

The release fixture PEs were the only Windows executables launched in the one
authorized live experiment, through the selected Proton script. The applicable
mapped-image Python CTest `grass_oracle_mapped_image_identity_contract_tests`
passed 1/1 in each current validation tree; this is a source/contract test and
did not execute a PE. The five native PE launcher-level CTests were not run
under Windows or Wine by the cross-build check. The exact private run artifact
and cleanup result are recorded in
`docs/RESEARCH_LOG.md` and the mapped-image experiment; no proprietary bytes
or private artifacts are tracked.

The bounded build commands were:

```text
cmake -S /work -B /work/build/mapped-image-identity-validation -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON <pinned vcpkg/toolchain arguments>
cmake --build /work/build/mapped-image-identity-validation --target ogc_mapped_image_identity_probe_a ogc_mapped_image_identity_probe_b --parallel 4
cmake -S /work -B /work/build/mapped-image-identity-validation-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON <pinned vcpkg/toolchain arguments>
cmake --build /work/build/mapped-image-identity-validation-release --target ogc_mapped_image_identity_probe_a ogc_mapped_image_identity_probe_b --parallel 4
```

The same two targets also built with `BUILD_TESTING=OFF`, confirming they are
not hidden inside the test-only CMake branch. No generic Wine execution was
used; only the one authorized release PE pair went through the selected Proton
runner.

After the static protocol nonce-binding repair (which was not replayed live),
the final source rebuilt the same targets again with four-job limits. The
post-repair hashes are Debug A
`0617975d728edf83c0d3d446cd5f5870b7b7878a45c657c9181daf82727f2fe4`, Debug B
`11ebe219a2ce3473649065db576b2b37111334ea2b0fdf6199fe177646e593be`, Release A
`e4925cde7edaa1f612d67cee11ad12660e9bf077207bb4559063faf9d4106034`, and
Release B
`bea6cf1852bc78651b16cd84308611673d0f975ee1ce0d2ce0d7f6e5cc6c82f2`.
The controlled artifact remains bound to the explicitly recorded pre-repair
release hashes above; no second Proton run was made.
