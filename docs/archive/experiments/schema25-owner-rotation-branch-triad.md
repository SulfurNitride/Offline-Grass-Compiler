# Experiment: schema-25 owner-rotation branch triad

Date: 2026-08-26

## Purpose

Select one robust public matrix for each strict trace-nonpositive
largest-diagonal `m00`, `m11`, and `m22` branch before any native experiment.
This is a prerequisite diagnostic; it does not promote matrix conversion or
production behavior.

## Offline method

`tools/owner_rotation_branch_triad_search.py` authenticates its specification
and independent `owner_rotation_branch_triad_math.py` dependency with held
owner/no-follow descriptors, hash-before-parse, and race revalidation. The
math source uses `Fraction`, integer nearest-even rounding, and integer square
root only. It constructs row-major matrices from normalized binary32
quaternions, and gates finite values, scale-one norms, orthogonality,
determinant one, strict branch ordering, positive normal radicands, and safe
finite-normal outputs. The branch association is exactly
`1 + ((largest-other_a)-other_b)`.

The complete seven-member public candidate family is reciprocal-largest,
inverse-scale-largest, standard-divide, standard-final-only,
transposed-reciprocal, global-negation, and reassociated-term. The first two
are the same output class under the authenticated schema-24 certificate
domain; all others remain explicit competitors.

## Results

**Confirmed:** seed `2959855665`, attempt bound `65536`, candidate bound
`2048`: 12,636 attempts; 10,402 valid rotations; branch candidates
`m00=2204`, `m11=2048`, `m22=2160`; domain refusals `8198/8354/8242`.
Exactly one distinct matrix was selected per branch. Each selected matrix has
six semantic output classes and minimum competing separation one ULP. The
selector result digest is
`a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b`.

The selected matrices are pinned in
`tools/schema25_owner_rotation_branch_contract_spec.json`, along with the
exact branch markers and role order: three `m00` runs, three `m11` runs,
three `m22` runs, then one stock pine05 control.

## Runtime boundary

### Review repair evidence

**Confirmed (offline):** the aggregate analyzer now compares the complete
three-run quaternion tuple set per branch and requires quaternion and motion
repetition agreement before reporting uniqueness. Adversarial run-02/run-03
quaternion and motion drift are deterministic candidate refusals.

**Confirmed (held validation):** compact normalized records are an explicit
offline replay representation. The held validator enables
`require_native_envelope=True` for both branch and control records, rejecting
absent, partial, or mixed native-envelope substitutions. Historical schema
readers remain unchanged.

**Confirmed (offline implementation):** the schema-25 native envelope is now
emitted by the collision probe and validated by a separately versioned held
reader. Experimental records carry the exact role, branch marker, matrix
words, and existing quaternion/motion observations; the final stock control
requires those observations to be absent. The isolated runner has a single
mutually exclusive branch-triad mode with exact role/order checks, private
derivative staging, environment scrubbing, and descriptor-bound schema-25
validation. The fail-closed derivative writer authenticates the retained
57,395-byte base source and writes only the selected nine public words.
Focused source-chain tests pass 18/18 and the C++ contract executable passes
1/1; no private or proprietary bytes are tracked.

**Unknown:** native branch selection, repeated quaternion/motion lane
agreement, exact semantic class uniqueness, internal operation order,
ownership/composition, provider/collision/CGID behavior, and production
integration. The next phase is the sequential runtime protocol, conditional on
all offline/build/staging/process-ownership gates; no native result is labeled
Confirmed here.

## Reproduction

```text
python3 tools/owner_rotation_branch_triad_search.py
python3 tools/schema25_owner_rotation_branch_contract.py
python3 -m unittest -v tests/test_owner_rotation_branch_triad_search.py tests/test_schema25_owner_rotation_branch_contract.py tests/test_schema25_branch_evidence_tools.py tests/test_collision_capture_validation.py
```

Focused tests pass 18/18. The selector source, math source, specifications,
and tests are pinned in [SOURCES](../SOURCES.md).
