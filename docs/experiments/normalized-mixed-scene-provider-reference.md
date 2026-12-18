# Experiment: mixed-coordinate capsules through the normalized provider

Date: 2026-09-12

## Question and fixture

Does the complete normalized one-triangle provider preserve exact capsule
overlap classes across the retained boundary and mixed-coordinate corpus? The
earlier exact kernel reference did not by itself establish scene build,
broad-phase candidate selection, body identity, and provider result behavior.

`tests/test_normalized_mixed_scene_provider_reference.py` reuses the
project-authored binary32 `generate_cases(random_count=0, mixed_count=3000)`
fixture from `tests/test_normalized_capsule_exact_distance.py`. This yields
3,846 inputs: the retained fixed boundary families plus 3,000 seeded mixed
coordinate cases. The exact input SHA-256 is
`0f2df26b8d630403b00c02a1bddcf466499223eef34475a2f0d3695a93c83ab9`.
The driver pins both count and digest before running the probe. It uses the
independent `Fraction` feature-enumeration oracle to classify every capsule.

The probe's default mode accepts 16 hexadecimal binary32 words per input line,
up to 10,000 lines, and constructs one fresh
one-body, one-triangle normalized scene per input. Triangle bounds are the
exact componentwise extrema of its binary32 vertices. The request preserves
the supplied capsule endpoints and radius. The provider contract treats
endpoints as authoritative; the probe supplies a redundant positive
`verticalSpan=max(1,abs(start.z-end.z))` and matching half-height so horizontal
or subunit-span cases have a valid request representation. This field choice
does not change the geometric segment tested by the provider. The probe
reports direct classifier status, direct interval-filter certificate/ambiguity,
scene-build status, provider query status, candidate count, hit count, and body
ID. The Python driver checks every class and body ID against the rational
oracle and refuses any build/query status outside the expected ready/no-hit
cases. It repeats the pinned input under nearest, downward, upward, and
toward-zero host rounding, checking each mode independently. Unsupported
behavior would be explicit, never counted as a miss.

This is synthetic normalized geometry. It does not establish native Skyrim
scene membership, Havok shape behavior, collector order, or CGID equivalence.

## Result and limits

**Confirmed (local GCC 16.2.1 Release, CMake 4.4.3, strict arithmetic):** all
3,846 scenes build in each of four host rounding modes, for **15,384 provider
class comparisons** against the exact oracle. Every mode has 1,625 overlaps,
2,221 misses, zero mismatches, and zero typed refusals. Candidate and direct
filter counts are also identical in all four modes. The portable suite
including this new CTest passes **59/59** with `-LE pinned-host`.

| Diagnostic class | Queries |
| --- | ---: |
| No triangle candidate | 1,004 |
| One triangle candidate | 2,842 |
| Direct interval certificate among one-candidate queries | 1,215 |
| Direct interval ambiguity among one-candidate queries | 1,627 |
| Direct interval ambiguity with no provider candidate | 12 |

The direct filter result is a diagnostic invocation outside the provider.
**Inference (source plus direct check):** the 1,627 ambiguous one-candidate
queries use exact fallback when the provider classifies that triangle.
`offline/src/NormalizedCollisionSceneProvider.cpp:798-800` calls the same
classifier used by the probe, and
`offline/src/CollisionCapsule.cpp:318-329` calls its interval filter before
exact classification. These counts are not internal runtime counters and do
not measure native fallback frequency. A direct ambiguous result in any of
the 12 zero-candidate queries is never reached by the provider.

The probe source SHA-256 is
`af0c41a826d950693c31e888e5539ae6570ed0454564a416fcf1abcccb434225`;
the driver SHA-256 is
`40e0a2659bc63a4b371b1955a509fd67ea758edf73497eca9bf7c5ea79198545`;
the reused reference-generator SHA-256 is
`691b94d73dd129d35a3f4308dee0bfc37fe4c23038e067d7a8fbad69db4e1af0`.
The probe was subsequently extended with a separate `--multi` mode for the
[multi-body experiment](normalized-multi-body-scene-reference.md). Its current
source SHA-256 is
`5bf51c0145b475211c387221e2f49427a05bd7f5b6cb27445362f84ff3f2d08c`;
the default 16-word mode still passes this reference test unchanged.

Reproduce after a Release build with testing enabled:

```bash
python3 tests/test_normalized_mixed_scene_provider_reference.py \
  --probe build/offline-sep12/offline_collision_mixed_scene_probe
ctest --test-dir build/offline-sep12 -LE pinned-host \
  --output-on-failure --parallel 4 --no-tests=error
```

**Unknown:** representative native overlap/miss distribution, native scene
construction, collision transforms/margins, and source-equivalent cache
publication. The corpus is project-authored and has no measured frequency
weights. Production collision-modified cache publication remains disabled.
