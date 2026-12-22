# Experiment: Native existing-CGID resume behavior

- Status: Unrun; **Unknown**
- Date designed: 2026-08-20
- Scope: native Skyrim cache handling only; not part of offline validation

## Question

Does native Skyrim generation or cache loading treat an already existing
byte-identical CGID as satisfied, and what does it do for a same-name mismatch,
malformed file, truncated file, or stale unplanned leaf?

## Current boundary

**Confirmed:** the offline compiler's `--resume-identical` policy is a deliberate
safety rule. It requires exact canonical bytes for existing regular
non-symlink planned leaves, publishes only missing leaves with create-new
semantics, and revalidates reused leaves after deterministic repeat assembly.
Project-authored temporary-directory tests establish those offline outcomes.

**Unknown:** no native behavior is inferred from this policy. The repository has
not launched Skyrim or read game/mod assets for this experiment.

## Future distinguishing procedure

The user has authorized controlled isolated runtime experiments, including
disposable copies and concurrent native instances. When run, use a disposable
controlled cache fixture and fresh native processes with one planned leaf in
each condition: absent, exact, same-size byte-changed, malformed, truncated,
extended, and stale extra leaf. Capture whether the process reads, rewrites,
ignores, rejects, or deletes each leaf, plus before/after bytes and process
status. Repeat each condition in a fresh output directory and separate native
loading from generation so a loader acceptance result is not mistaken for
generation publication policy.

No result, native write rule, cache-loader semantics, or race guarantee is
claimed because this experiment remains unrun; any eventual capture must be
independently hashed.
