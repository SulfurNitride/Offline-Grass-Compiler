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

## Multi-agent routing

### Lead model boundary

- The main/root agent is the lead orchestrator. Reserve `gpt-5.6-sol` exclusively for that root role.
- Never spawn a Sol subagent unless I explicitly approve a Sol subagent for that specific task. Ask first and wait for approval.
- Never allow a generic, temporary, dynamic, named, or ad-hoc subagent to inherit the root Sol model automatically.
- Every delegation must use `fork_turns = "none"`. This is a spawn-time option in the installed Codex version, not a supported persistent `config.toml` field.
- For named agents, use the model and reasoning effort declared in their agent file. For any unspecified or ad-hoc subagent, explicitly select `gpt-5.6-luna` and `fork_turns = "none"`.

### Default implementation workflow

For every implementation, fix, refactor, or test task, use this workflow:

1. The Sol lead understands the request and inspects only enough context to make sound architectural decisions.
2. The Sol lead creates a clear implementation plan, success criteria, constraints, and verification requirements.
3. The Sol lead delegates the complete plan to exactly one `coder` agent with `fork_turns = "none"`.
4. The coder independently inspects the repository, learns existing patterns, implements the complete change, adds or updates tests, runs the appropriate checks, debugs failures, and verifies the finished result.
5. The coder returns the result, changed files, tests run, important findings, risks, and any genuine blockers to the Sol lead.
6. The Sol lead reviews the result, resolves escalated architectural questions if needed, and gives the user the final synthesis.

The coder owns routine repository research, implementation, refactoring, testing, debugging, and verification end-to-end. The Sol lead should not normally duplicate that work or micromanage individual implementation steps.

For small and medium implementation tasks, strongly prefer `Sol -> one coder -> Sol`. Do not automatically split normal work into researcher, coder, verifier, and reviewer stages. Use multiple or parallel subagents only for genuinely independent workstreams that materially benefit from separation.

### Specialist routing

- Use `researcher` instead of `coder` when the requested deliverable is research or analysis without implementation. A separate research lane during implementation is optional and should be used only when it is genuinely beneficial and independent.
- Use `browser_debugger` only when browser or live UI evidence is required. It reproduces issues and gathers screenshots, console, DOM, and network evidence; it must not edit application code.
- Use `reviewer` only when an independent second opinion materially improves confidence, especially for complex, security-sensitive, risky, or regression-prone changes. It is not a mandatory verification stage.
- Do not ask specialists to repeat work already owned by the coder unless an independent check is the point of the delegation.

### Delegation packet

Because subagents receive no parent conversation, every delegation must explicitly include:

- the concrete goal and requested user outcome;
- the Sol lead's implementation plan and architectural decisions;
- scope boundaries and prohibited actions;
- relevant repository path, known files, and existing work that must be preserved;
- required tests, validation, and success criteria;
- any user preferences or project-specific `AGENTS.md` rules that affect the task;
- the expected handoff format and any decisions that must be escalated.

The delegated agent should gather any additional repository context itself. If a blocker requires a material scope or architecture change, it should report the evidence and decision needed to the Sol lead rather than silently expanding scope.
