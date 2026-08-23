# Schema-18 SetRotation through-path helper experiment

Date: 2026-08-23

## Question

Can a controlled set of exact binary32 quaternion inputs and complete native
motion output distinguish the quaternion helper's numeric behavior without
guessing or directly invoking its ABI?

## Method

The isolated pine04 runner first establishes the existing exact SetRotation
call-site/range/helper closure. The development-only experiment then uses the
same verified SetRotation target and ABI already used by the reset contract. It
executes six fixed inputs in order: identity, binary32 representations of the
positive X/Y/Z axis quarter-turn inputs, the captured pine04 quaternion, and a
finite mixed-sign input whose norm squared is 0.99. Identity is reapplied before
each corpus input. For every sample the observer records all four lanes of all
three matrix columns, separately records translation, and records complete
original/restored matrix snapshots. It restores the original quaternion even
after an invalid sample and rejects any changed unattached body, shape,
user-data, translation, or final motion bits.

Only normalized input/output bits, bounded provenance, and existing range
digests are public. No helper byte window or game asset is retained in Git.

## Evidence classification

- **Confirmed:** the SetRotation target and helper call identity are bound by
  the schema-17 control-flow contract from commit `dd3b172`.
- **Confirmed:** the implementation and C++/Python contracts require six
  ordered inputs, complete 12-lane matrix columns, per-sample translation
  equality, and exact restoration when experiment data is present.
- **Unknown:** the helper's direct ABI, register ownership, SIMD lane
  association, normalization policy, operation ordering, and general input
  domain. Through-path SetRotation I/O does not prove those properties.
- **Hypothesis:** exact-three isolated runs may identify stable native output
  bits for this declared corpus, but stability alone cannot promote a general
  quaternion implementation.
- **Confirmed bounded comparison:** A private clean-room candidate fits
  `216/216` complete output lanes across the six inputs and three final
  processes. Conventional diagonal ordering misses 9 lanes and normalize-first
  misses 96; W/padded lanes are nonzero. This is only an output fit
  (**Inference** about a possible formula), not helper attribution. The
  candidate is not tracked or wired into production.

## Smallest decisive next experiment

A private, controlled helper-ABI observer must capture helper entry/exit
arguments and return/output ownership while binding the exact call site and
restoring all process state. It must use at least the same six inputs and three
fresh isolated processes. If that mechanism cannot be made restorable and
fail-closed, no direct helper arithmetic claim should be made.
