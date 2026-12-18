# Experiment: mixed-coordinate multi-body capsule scenes

Date: 2026-09-12

## Question and method

Does the project-normalized provider return the exact set of overlapping body
IDs when a scene has several triangles, including two sharing one body? The
earlier independent mixed-coordinate reference built one body and one triangle
per query.

The bounded `--multi` probe reads 43 hexadecimal binary32 words per case:
seven capsule endpoint/radius words and four nine-word triangles. It builds a
fresh scene with triangle keys `(body, ordinal)` = `(1,1)`, `(1,2)`, `(2,1)`,
`(3,1)`. All three body metadata entries are present. The request uses the
same endpoint-authoritative capsule contract as the one-triangle probe. The
probe reports typed scene-build and query status, broad-phase candidate
count, and the ordered body IDs. Malformed, nonfinite, empty, and over-10,000-
line input is refused.

`tests/test_normalized_multi_body_scene_reference.py` selects every fifth
case from the existing 3,846-case fixed/mixed binary32 corpus, giving 770
cases. Triangle 1 is the selected case's triangle; triangle 2 is drawn from a
different pinned case; triangle 3 reverses the first triangle's winding and
belongs to another body; triangle 4 is drawn by a second deterministic index.
The resulting 43-word-line payload SHA-256 is
`69975ad27d7132b8c3e1197d130d465b7cf80dab3df35848a0ce915f7783c92f`.
The driver pins both count and digest before invoking the probe.

For each of four triangles, the independent `Fraction` feature-enumeration
oracle computes exact segment-triangle squared distance and compares it with
the exact squared binary32 radius. It unions those four classes by body, then
compares the provider's ordered body IDs and ready/no-hit status. The candidate
count is checked only for a possible range and that it is at least the number
of hit bodies; the oracle does not independently reproduce the provider's
floating-point AABB candidate set. The same input is repeated under nearest,
downward, upward, and toward-zero host rounding.

## Result and evidence boundary

**Confirmed (project-normalized synthetic scenes):** all 770 scenes build and
all exact body sets match in each rounding mode: **3,080 provider queries** and
zero mismatches or typed refusals. Every mode yields the same counts:

| Body IDs returned | Cases |
| --- | ---: |
| none | 337 |
| 1 | 44 |
| 1,2 | 129 |
| 1,2,3 | 205 |
| 1,3 | 22 |
| 3 | 33 |

The observed broad-phase candidate counts per mode are 100 zero, 72 one, 106
two, 86 three, and 406 four. These are diagnostic counts, not independently
certified AABB classes. The probe also refuses the tested empty, truncated,
and nonfinite multi-line payloads without result rows.
The fresh LZ4-enabled Release build passes **60/60 portable CTests** with
`-LE pinned-host`, including the prior one-triangle reference.

The source SHA-256 values are
`offline/tools/CollisionMixedSceneProbe.cpp` =
`5bf51c0145b475211c387221e2f49427a05bd7f5b6cb27445362f84ff3f2d08c`,
`tests/test_normalized_multi_body_scene_reference.py` =
`394249ee869277ce8bd6172f182f4d59dd2e99d3fa4b7204dcfd0dfa66fb0d8c`,
and the reused oracle/generator =
`691b94d73dd129d35a3f4308dee0bfc37fe4c23038e067d7a8fbad69db4e1af0`.
The observed JSON result SHA-256 is
`7a4da5dbba6fd99cad0627ce7d582f4b1829c839765ebe1965108c65b46dbbee`.
This working tree is based on commit
`af4543d997b5d1cf996e8ee5d3aa5c6adb3887a0`; these file hashes pin the
uncommitted experiment source. The provider groups and publishes at most one
hit per body in
`offline/src/NormalizedCollisionSceneProvider.cpp:784-843`.

Reproduce after building `offline_collision_mixed_scene_probe`:

```bash
python3 tests/test_normalized_multi_body_scene_reference.py \
  --probe build/offline-sep12/offline_collision_mixed_scene_probe
ctest --test-dir build/offline-sep12 -R \
  'offline_collision_(mixed|multi_body)_scene_reference' \
  --output-on-failure --no-tests=error
```

## Measured internal exact-fallback path

**Confirmed (test-only debugger trace):** the
[`normalized-multi-body-fallback.gdb`](normalized-multi-body-fallback.gdb)
script breaks at the provider's classifier call
(`offline/src/NormalizedCollisionSceneProvider.cpp:798-800`) and the exact
fallback call after the interval filter
(`offline/src/CollisionCapsule.cpp:318-329`). In `--multi` mode the probe does
not call the classifier outside the provider. On a RelWithDebInfo build, all
four 770-row debugger outputs exactly matched the same debug probe without
breakpoints. The script observed 1,899 provider classifier calls in every
rounding mode:

| Host rounding | Exact fallback calls | Normalized `EXACT` trace SHA-256 |
| --- | ---: | --- |
| nearest | 1,175 | `05963016eafd0d623ced78acba48e114e8ef85d7a6a48272f5b55cc1d8b87205` |
| downward | 1,175 | `05963016eafd0d623ced78acba48e114e8ef85d7a6a48272f5b55cc1d8b87205` |
| upward | 1,176 | `96ea7fce8a3105160c5c646a673d7444c1bd494abf720a67bd1c0ac3796b3a38` |
| toward-zero | 1,176 | `96ea7fce8a3105160c5c646a673d7444c1bd494abf720a67bd1c0ac3796b3a38` |

The traces differ at exactly one `(case, body, triangle)` tuple: `(99,3,1)`
falls back only under upward and toward-zero rounding. A separate direct
one-triangle check on that pinned input returns an interval overlap
certificate under nearest/downward and ambiguity under upward/toward-zero;
the independent rational oracle says overlap, and all four provider modes
return the same body IDs. Thus filter certainty may vary by host rounding
without changing the verified result class. The observed fallback fraction is
a property of this selected synthetic corpus, not a native scene estimate or
a timed performance result.

The debug probe SHA-256 is
`08734be135ca693ef013a6397777cc1b5ade5bd76165b9295d3e7d1f9d9f53a2`;
the committed GDB script SHA-256 is
`2e3f690526b38f7727196090f7c0ce82b80072f6299bb2e84108676cdd56deca`.
The provider source SHA-256 is
`621ff0df77c8d268c67766f94f640224bdbafb88ac83b0966c44253494f8feba`
and capsule classifier source SHA-256 is
`559418b05262f1e02cc5ede1f0238f0d32d138c9aa62b226c03db9cfe478bbb3`.
All are local working-tree artifacts based on commit
`af4543d997b5d1cf996e8ee5d3aa5c6adb3887a0`.

To reproduce, build the same source with `CMAKE_BUILD_TYPE=RelWithDebInfo`,
write the pinned 43-word payload generated by `make_cases()` in the test
driver to an ignored file, and run one mode at a time:

```bash
cmake -S offline -B build/offline-sep12-debug -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=OFF \
  -DCMAKE_PREFIX_PATH="$PWD/build/offline-vcpkg/vcpkg_installed/x64-linux"
cmake --build build/offline-sep12-debug \
  --target offline_collision_mixed_scene_probe --parallel 4
python3 - <<'PY'
import hashlib
from pathlib import Path
import struct
import sys
sys.path.insert(0, 'tests')
from test_normalized_multi_body_scene_reference import make_cases, EXPECTED_INPUT_SHA256
rows = [' '.join(f'{struct.unpack("<I", struct.pack("<f", value))[0]:08x}'
                 for value in values) for _, values, _ in make_cases()]
payload = '\n'.join(rows) + '\n'
assert hashlib.sha256(payload.encode('ascii')).hexdigest() == EXPECTED_INPUT_SHA256
path = Path('.cache/session-2026-09-12/multi-body-input.txt')
path.parent.mkdir(parents=True, exist_ok=True)
path.write_text(payload)
PY
gdb -q -batch -x docs/experiments/normalized-multi-body-fallback.gdb \
  --args build/offline-sep12-debug/offline_collision_mixed_scene_probe \
  --multi --rounding nearest < .cache/session-2026-09-12/multi-body-input.txt
```

The trace digest hashes only the ordered `EXACT ...` lines followed by one
newline; debugger banners, addresses, PIDs, and the probe's ordinary rows are
excluded. GDB stack-frame assumptions are test-only and should be rechecked
if the probe or compiler changes.

**Unknown:** whether native Skyrim attaches those bodies to the same queried
scene, uses the same collision shapes and margins, or reduces phantom contacts
to the same body set. No native cache equivalence or publication follows from
this project-normalized result.

## 2026-09-12 sanitizer control

**Confirmed (synthetic tested paths):** the separate GCC 16.2.1 Debug
configuration compiled with AddressSanitizer and UndefinedBehaviorSanitizer;
the complete portable CTest set, including this multi-body reference, passed
60/60 with leak detection and halt-on-error enabled. The run took 22.39
seconds. The ignored build/test log SHA-256 values are
`27b69a75faf5f59598604b6450fd7b680f22cb321a990cd4fe9c1cafb5fe0b82`
and `b7b47c058523e10daa0331d3ac8df89ef5852412ff5f51f0f4c4db134b9bd9bc`;
the sanitized `offline_compile_plan` ELF SHA-256 is
`da60e474e76cdf1a19c926ea4640106380f15e815674476c9629f48f45afad46`.

```bash
cmake -S offline -B build/offline-sep12-asan -G 'Unix Makefiles' \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' \
  -DCMAKE_PREFIX_PATH="$PWD/build/native-zydis/x64-linux;$PWD/build/offline-vcpkg/vcpkg_installed/x64-linux"
cmake --build build/offline-sep12-asan --parallel 4
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/offline-sep12-asan -LE pinned-host \
  --output-on-failure --parallel 4 --no-tests=error
```

This test run is evidence only for the exercised synthetic paths; sanitizers
do not establish native shape, query, or cache semantics.
