# WRLD RNAM runtime admission experiment

## 0.3.65 procedure

After all offline/native/package gates pass, run exactly one fresh stock
SolitudeWorld smoke through the validated Gamescope/INI/archive launcher. The
runner searches the exact fresh prefix for one `large-ref-merge-admission`
event, validates schema 1, runtime/hash/case/worldspace identity, and requires
`status=blocked`, `reason=map-stability-unproven`, no `maps` key, and the exact
Skyrim.esm/Update.esm order. It polls while the launcher is active and then
uses bounded exact-prefix pidfd cleanup; no natural Skyrim exit wait is used.
Candidate logs are read only from a held fresh-prefix descriptor through
component-by-component `O_DIRECTORY|O_NOFOLLOW` opens. Admission, summary, and
raw diagnostic outputs are exclusive bounded writes through the held capture
descriptor. The validator accepts only the exact project spdlog prefix and
requires zero loaded light mods in the runtime admission.

Only if that stock event and cleanup both succeed may the runner execute one
fresh fixture-order-a root and then one fresh reversed fixture-order-b root.
Each fixture event must prove five-plugin order and indices, WRLD `02000800`,
and the three sibling CELL runtime IDs/coordinates/worldspace pointers. The
events remain blocked admission evidence; they do not establish RNAM map
contents, merge order, attachment, collision membership, or generation.

## Failure boundary

Missing or duplicate events, a ready/map event, wrong hashes/order/worldspace,
missing fixture cells, unreadable pointers, or cleanup ambiguity are failures
or inconclusive launcher evidence. Preserve the exact private capture and stop
the sequence. Do not reinterpret a blocked admission event as runtime map
evidence. No stock or fixture launch is authorized before the static/build
gates are complete.

## 0.3.65 execution result

The static/build gates passed, then exactly one fresh stock attempt was made
with the approved runner command. It returned status 1. The preserved capture
contains no `admission.jsonl`, `Summary.json`, or `GrassOracle.log`; the
preserved root has an empty `skse64.log` and `skse64_loader.log` ending at
`launching`. Exact-prefix cleanup refused ambiguous process metadata, so the
root and capture were preserved. No admission event was observed and fixture
A/B was not attempted. A prior polling error-propagation defect had invoked
the non-executable validator and reported `Permission denied`, obscuring the
primary no-event result; the current runner uses `python3`, propagates
extraction/validation failure, rejects legacy ready/map events, and preserves
raw logs securely through held descriptors. Since the approved effective stock
attempt was consumed, the repair has only static/focused-test verification.
This is inconclusive launcher/plugin-start evidence, not Skyrim admission or
map evidence. An earlier direct `./scripts/run-oracle-large-ref-merge-isolated.sh`
invocation was rejected by the shell before script execution because the
tracked script is not executable; it is not counted as a runtime attempt.
Unrelated user Faugus/Proton processes were observed and left untouched.
