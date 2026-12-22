# Project working instructions

An offline Skyrim grass-cache compiler that reproduces what the game writes.
Read `docs/START_HERE.md` before changing code.

## Every change

- Add a short entry to `docs/CHANGELOG.md`, and write a commit message that
  says why.
- Run the tests. If the compiler changed, run `scripts/hash-lock.sh` too: the
  output must be byte-identical unless the change is meant to alter it. Never
  run `--update` to make a surprise go away.
- Keep the output deterministic: the same bytes on Linux and Windows, with any
  number of threads.
- A new version replaces the old one. Do not add `ThingV8` beside `ThingV7`;
  git keeps the old one.

## New knowledge about the game or NGIO

- Put the evidence in `docs/RESEARCH_LOG.md`, and in `docs/FINDINGS.md` when it
  changes a conclusion.
- Unverified behaviour gets an experiment in `docs/experiments/`, with a status
  and what will close it. When it closes, write the result there and delete
  its switches, probes and tools.
- Write a decision in `docs/decisions/` only when it limits later work.
- Pin upstream evidence to a commit hash, with file and line.

Use these labels:

- **Confirmed:** directly established by source, captured runtime data, or a
  reproducible test.
- **Inference:** strongly implied by confirmed evidence but not directly
  observed.
- **Hypothesis:** plausible and awaiting a designed experiment.
- **Unknown:** not enough evidence yet.

Do not silently treat an approximation as accurate. Unsupported records,
assets, collision shapes or cache fields must be reported explicitly.

## Never commit

Game binaries, Address Library databases, private mod assets, or captures with
redistributed game content. Private captures go under `captures/private/`,
which is ignored.
