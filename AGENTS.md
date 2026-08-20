# Project working instructions

This repository is a research-led effort to build an accurate offline Skyrim
grass-cache compiler.

For every material research or implementation change:

1. Update `docs/CHANGELOG.md` with the date and a concise description.
2. Update `docs/RESEARCH_LOG.md` when new evidence is collected.
3. Update `docs/FINDINGS.md` when evidence changes a conclusion.
4. Add or update an experiment in `docs/experiments/` for unverified behavior.
5. Record architectural choices in `docs/decisions/` when they constrain later work.
6. Pin upstream evidence to a commit hash and cite file/line locations.

Use these evidence labels consistently:

- **Confirmed:** directly established by source, captured runtime data, or a reproducible test.
- **Inference:** strongly implied by confirmed evidence but not directly observed.
- **Hypothesis:** plausible and awaiting a designed experiment.
- **Unknown:** not enough evidence yet.

Do not silently treat an approximation as accurate. Unsupported records, assets,
collision shapes, or cache fields must be reported explicitly.

Do not commit proprietary game binaries, Address Library databases, private mod
assets, or runtime captures containing redistributed game content. Store private
captures under `captures/private/`, which is ignored.

