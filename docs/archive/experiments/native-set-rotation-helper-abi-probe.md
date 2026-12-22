# Schema-19 SetRotation finite discriminator experiment

Date: 2026-08-23

## Question

Can a controlled finite binary32 quaternion corpus through the already verified
SetRotation call distinguish bounded aggregate output candidates without
guessing or directly invoking helper RVA 0xA89B70?

## Method

The isolated pine04 runner first establishes the exact SetRotation
call-site/range/helper closure from the existing schema-17 contract. The
development-only experiment then calls only that verified SetRotation target,
reapplying identity before each of 13 inputs. The corpus is:

- identity, fixed binary32 positive X/Y/Z quarter-turn inputs, captured pine04,
  and a finite mixed-sign norm-below-one input retained from schema 18;
- reviewed Z-negative, negative-W, sign/component-permutation, norm-below-one
  permutation, finite unit-scale permutation, W=0 mixed, and norm-above-one
  controls.

The ordered sample indices are 0 identity, 1 X+, 2 Y+, 3 Z+, 4 pine04,
5 mixed, 6 Z-, 7 G-, 8 Gsign, 9 N, 10 Funit, 11 W0, and 12 Mbig.

For each sample the observer records all four lanes of all three matrix
columns, separately records translation, and records complete original/restored
matrix snapshots. It restores the original quaternion even after an invalid
sample and rejects changed unattached-body, shape, user-data, translation, or
final-motion invariants. Public records contain only normalized bits, bounded
provenance, and existing range digests; helper byte windows and game assets
remain private and ignored.

## Evidence classification

- **Confirmed:** The exact SetRotation/helper identity remains bound by the
  schema-17 control-flow contract from commit dd3b172; schema 19 changes only
  the finite through-path corpus and its bounded arrays.
- **Confirmed:** C++ and Python contracts require the same 13 ordered inputs,
  complete 12-lane matrix output per sample, finite outputs, stable
  translation, and exact original/restored matrix bits.
- **Confirmed:** Three fresh final-source pine04 processes agree on semantic
  digest 6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0
  and normalized-summary SHA-256
  23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78.
  Accepted log SHA-256s are
  4f381990e5668d1f596b5640a2fc82c683a7ce0caba0dc97d91a5c93185ca19b,
  211485e02cc739296f3b4a45ee59cbd9de34a1e042f8dc91e94cd56ae2e6ff92,
  and 0b4977ffc533716561e650a0843956b9df97eefc2ed461cfeeea2eeb6a380cf3.
  The final-source DLL is 1,302,016 bytes with SHA-256
  022a76b11f113ff2190a288d36295b206ec7b14ff3f734407f459a9d0e4946ae;
  the package is 444,488 bytes with SHA-256
  90a5c1abca4fe43a2c5c2b98dcee2dd237da91de27cf064d6f912d0c1ae63fd3.
- **Confirmed:** A separate final-source pine05 process retains the
  experiment fields absent (present=false, sample count zero); its accepted
  log SHA-256 is
  7c88e176872960b1d4a6a87396cf2936b95aa34cc2ae38028c2a0333791f2c9c.
- **Confirmed bounded comparison:** Private clean-room output comparisons
  retain only normalized input/output bits. A separate-rounded conventional
  diagonal candidate matches 124/156 matrix lanes; its per-sample mismatch
  counts are [0,1,1,0,5,4,0,4,4,5,3,2,3]. A normalize-first variant
  matches 84/156, with per-sample mismatches
  [0,1,1,0,5,11,0,11,11,11,8,2,11]. A transpose variant matches
  72/156, and a normalize-first transpose matches 67/156. The reviewed
  controls therefore provide candidate-output separation for these named
  aggregate models. For example, separate-rounded diagonal predicts
  sample 1/lane 3 as 00000000 versus observed BF7FFFFF, and sample 4/lane 0
  as 37F40000 versus observed 37F3C000; normalize-first predicts sample 5/
  lane 0 as 3E2FD6A0 versus observed 3E3851EA; transpose predicts sample 1/
  lane 6 as BF7FFFFF versus observed 3F7FFFFF. These bit-level examples
  distinguish the named candidates, not native helper association.
- **Unknown:** The helper direct ABI, register ownership, SIMD lane
  association, hidden branches, normalization policy, operation ordering,
  FTZ/DAZ state, and general input domain remain unresolved. Through-path
  output cannot be attributed to the helper or promoted as a standalone
  quaternion routine.

## Promotion boundary

No standalone routine, provider, collision path, or CGID generator is added.
The named candidate comparisons are diagnostic only and are not exhaustive:
an arithmetic promotion would require independently proven helper
input/output ownership or a complete static proof plus exact agreement over a
declared safe domain, with competing associations rejected. That evidence is
not present.

## Smallest next experiment

A restorable, development-only helper observer must bind the exact call
instruction and prove helper entry/exit ownership before any helper-ABI claim.
If that mechanism cannot be made fail-closed without unsafe hooks or guessed
function-pointer calls, the through-path record remains the appropriate
boundary.

Implementation references are src/CollisionProbeContract.h:13-53,
src/CollisionProbe.cpp:2414-2517,
src/CollisionProbeContract.cpp:753-834,1517-1540,1820-1858,
tools/summarize_collision_capture.py:19-45,516-590,
scripts/run-oracle-collision-isolated.sh:526-565, and focused tests
tests/CollisionProbeContractTests.cpp:366-550 plus
tests/test_summarize_collision_capture.py:453-680.
