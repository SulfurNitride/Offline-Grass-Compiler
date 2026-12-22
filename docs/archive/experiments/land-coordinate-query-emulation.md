# Experiment: loaded-LAND coordinate query in isolated instruction emulation

Date: 2026-10-09. Scope: recovered instruction behavior with synthetic state;
not a game-runtime capture. Policy:
[ADR-0118](../decisions/0118-bounded-instruction-emulation-evidence.md).

## Question

Do the recovered flags-6 coordinate query's truncation bands, triangle-order
ties and recursive seam reassignment agree with an independently written
binary32 arithmetic reference over a bounded domain?

The [REA report](../../research/rea-land-coordinate-query.md) pins image identity,
RVA/ABI/layout, constructor-initialized quadrant tables and decisive Evidence
IDs. It distinguishes integer output indices from misleading float casts in
the decompiler. The static rules are established independently of this test.

## Method

Read the private derived PE as input to an isolated x86-64 emulator. Enter only
query `0x2A9390`, with real recovered loaded-data helpers `0x2A7610`,
`0x2A7670` and `0x2ADCF0`; permit its recursion. Set Win64 argument registers,
aligned stack and a sentinel return. Initialize synthetic LAND/loaded data,
explicit CELL coordinates and distinct quadrant/vertex heights. Initialize the
quadrant globals to the values established by both native initializer paths.
Record floating-point controls, mapped ranges, code whitelist and instruction
budget. Unlisted instruction starts, unmapped/protection-violating accesses,
and writes outside the query buffer/stack fail the case. Reads from other
mapped PE locations are permitted and recorded.

Do not emulate a game entrypoint, resolve OS imports or start a native process.
Do not replace helper calls with guessed answers. A missing-loaded-data control
also has a null parent CELL, so it must return before unmodeled CELL helpers.
Keep complete extracted instructions and traces private.

Write the arithmetic reference separately from the instruction harness. Round
each floating operation to binary32, preserve signed truncation and remainder
rules, triangle visit order, strict distance improvements and the flags-6 to
flags-4 recursion. Reject unsupported extremes rather than claim full x86 FP
equivalence from the ordinary finite domain. The reference and emulator must
agree on the input bits and synthetic-height definition before comparison.

## Controls and required observations

| Control | Discriminator |
| --- | --- |
| All 33×33 CELL grid vertices | Inclusive edges, quadrant seams and recursive index assignment. |
| Integer/fractional values around 128 and 2048 | Truncated-integer boundary bands versus exact-float tests. |
| Even/odd triangle diagonal and distance ties | Ordered tie winner and strict comparisons. |
| Negative CELL/world coordinates | Absolute-world shortcut bands below multiples. |
| `(2050,2050)` in CELL `(0,0)` | First `q3/v0`, then recursive `q0/v288` at `(2048,2048)`. |
| Different heights at shared seam vertices | Snapped Z retained from the first selection despite final quadrant change. |
| Outside CELL bounds / missing loaded data | Early false result without admitted selection. |
| Flags 4 paired with flags 6 | First selection versus recursive final selection; flags 4 leaves XYZ unwritten. |

Record input binary32 bits, AL result, raw/typed query buffer, first and recursive
entry state, each vertex helper's quadrant/index/position, instruction counts
and branch edges. Distinguish first-selection triangle from recursively
overwritten triangle. A selected final index alone cannot validate this rule.

## Acceptance and limits

Require agreement on return, all defined final fields and first-selection
state over the declared samples, plus individually inspectable traces for the
five predictions in the report. Preserve failures and investigation history.
Tool/package, image, input, harness, reference and output hashes belong in the
private manifest and public bounded-results record.

## Completed instruction run

**Confirmed (instruction emulation):** the retained Unicorn 2.1.4/Python 3.14.7
run completed **20,663 cases** in **17.98 seconds**, with zero execution errors.
There were 17,333 AL=1 and 3,330 AL=0 returns; no case exceeded 756 instructions
against the 10,000-instruction/one-second limit. Total executed instructions:
10,056,848. Each invocation starts with MXCSR `0x1F80` and FPCW `0x037F`.
The derived PE's full hash is unchanged after execution.

| Case family | Count |
| --- | ---: |
| All 33×33 vertices in four signed CELLs, flags 6 | 4,356 |
| All vertices in CELL `(0,0)`, flags 4 | 1,089 |
| Boundary cross-products in three signed CELLs, flags 4/6 | 11,094 |
| Every tile-center tie in two CELLs | 2,048 |
| Seeded fractional points | 2,048 |
| Named explicit controls, flags 4/6 | 22 |
| Null loaded data and null parent CELL | 6 |

The five previously derived examples all match. The seam control initially selects
`q3/v0`, then reports `q0/v288` after recursion while retaining first Z
`12250.75`; the final vertex would have synthetic Z `538.75`. Heights use
`q*4096 + vertex*2 + 0.25` with offset `-37.5`. Actual game terrain is not
assumed to have this deliberate seam discontinuity.

Separate capture validation checks every input, retained poison bytes, selected
field bounds and final selected-height consistency. Its negative control removes
the query entry from the instruction
whitelist and confirms refusal before any target instruction executes. This
checks the harness and capture; arithmetic-model comparison is separate.

Private base: `captures/private/20261009-rea-land-query/`.

| Artifact | SHA-256 |
| --- | --- |
| Unicorn 2.1.4 Linux x86-64 wheel | `9d6e6dea140560de4ebd8446661f7ef84a357d428c14a3ef09dacd306ec8c239` |
| `emulator/query_harness.py` | `82a6d596ddddd0e8b19e1f7cacbd0701ec5c30bdf6b05ac31fd92c1573a6791b` |
| `emulator/synthetic-input-spec.json` | `e494d01783b3dbfc8f48c737384f7a2f4fd90111ad349449d0b3abc9b945162f` |
| `emulator/sample-inputs.jsonl` | `35f3fdace8dd3ed2d7d8cc44a42ec6722b5641e1f9e04ac27679cbb102e275bf` |
| `emulator/results/manifest.json` | `f25ce9932d810a795a339c7be6c8c5510dab9e1780eee0ca7168a94d7e39b377` |
| `emulator/results/samples.jsonl` | `e7b0d02181a73ca291c41c9e71bb690aa5ffc5a5662b2633ae866129501a9d85` |
| `emulator/results/execution-coverage.json` | `58c6ca167e944ba3b9c2447ee18cae4c75e8fc7b2ed2b2bb2b8ac1a92b2d7fca` |

The retained wheel is pinned with `--require-hashes`; official package metadata
is in `emulator/package-provenance.json`, and `bootstrap.sh` retains the
installation recipe. Reproduce
from the private emulator directory with `./bootstrap.sh --output reproduction`
or `venv/bin/python query_harness.py --output reproduction`, then validate the
retained checkpoint with `venv/bin/python validate_results.py`. All outputs
must remain private. REA bundle/snapshot pins are in the research report.

## Independent arithmetic comparison

**Confirmed (bounded differential test):** all **20,663** independently
predicted cases agree with the recorded machine-code emulation, with **zero
mismatches**. The reference uses exact rational intermediate arithmetic rounded
to binary32 after each specified operation, including round-to-nearest ties to
even and signed-zero handling. It does not load the PE or execute/decode its
instructions. Thirteen focused reference tests pass.

Comparison covers AL and every final query byte (1,653,040 bytes), all 33,010
query entry/return pairs (5,281,600 snapshot bytes), all 12,347 first selections
at recursive entry, all 44,927 vertex-helper quadrant/index/XYZ returns, and
the corresponding synthetic height reads. Typed field sets, float bits and
actual written-byte sets also agree; flags-4 unwritten XYZ and padding remain
part of the exact-buffer comparison.

The model, tests, inputs and complete predictions were hash-frozen before
the author opened per-sample emulator outputs. Aggregate return counts and
the five prederived-example successes had been disclosed by the parent before
that formal freeze; the retained manifest records this explicitly. The
comparison is an independently written semantic reference, not a claim of
complete blinding or an independent CPU emulator. No predictions or model
behavior were changed after comparing the outputs.

| Private reference artifact | SHA-256 |
| --- | --- |
| `reference/land_query_reference.py` | `2d140505699181f981153b17144bf9d190f0514c0c183012f5dcc4c31d88b7d5` |
| `reference/reference-freeze-manifest.json` | `6b7145a71506a3e957a2cff0d804acf2ab4c482968973186816ced6fccb8a90e` |
| `reference/reference-predictions.jsonl` | `ff071f6fdbd0d2acbdf8e9ddde0c17d294522f7a63b9f6354f1ad30512989c52` |
| `reference/compare_emulator.py` | `b4822d82899c89d842f7af579b9e2aa9da12f255b54d9f7fe9034c3678c65dd5` |
| `reference/comparison-report.json` | `6bfdd18788f6250cc62c00f0d3bc1219e6f95812498c97afbaac39129b9f6bde` |

`reference/reference-commands.txt` reproduces the unit tests, prediction build
and freeze. `reference/comparison-command.txt` reproduces the comparison of
the retained artifacts. Use a new private output directory for a new prediction
set; do not replace this checkpoint's frozen evidence.

## Remaining runtime and processor limits

**Unknown:** real-game loaded state and patches; hardware/emulator equivalence
outside the exercised instruction/domain; alternate MXCSR modes, unmasked FP
exceptions, extreme signed conversions and absent-data parent-CELL paths.
The query is downstream of GetLandTexture's cache and CELL lookup. Successful
emulation cannot retroactively identify those branches or the texture pointers
in historical captures. Runtime validation still needs the observations in
the [texture experiment](rea-derived-texture-and-publication.md).
