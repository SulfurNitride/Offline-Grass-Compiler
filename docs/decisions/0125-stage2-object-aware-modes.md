# ADR 0125: stage 2 modes — Match NGIO first, Improved variant last

Date: 2026-12-18. Status: accepted (user decision).

## Context

Stage 1 (`--mode engine-matching`) reproduces the engine's grass caches with
NGIO's ray cast off. Stage 2's goal, in the user's words, is grass that
"avoids objects and is placed accurately to what's there and what isn't
there". The closest engine reference is NGIO's ray cast (NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, `src/RaycastHelper.cpp:299-489,
521-640`, hooked at `src/Hooks.cpp:11-27,213-328`).

That reference has quirks that limit exact matching:

- **Confirmed (source):** one capsule is reused across checks and only resized
  when the radius changes by more than 1 unit, so its size depends on the
  previous grass type (`RaycastHelper.cpp:356-372`).
- **Confirmed (source):** cells not attached to the physics world are let
  through unchecked (`RaycastHelper.cpp:551-555`).
- **Confirmed (source, F-259):** `Ray-cast-mode` is read into another
  setting, so the effective mode is always the default capsule mode 1.

## Decision

The product has three behaviours:

| Label | CLI | Behaviour |
| --- | --- | --- |
| Match Vanilla | `--mode engine-matching` (existing) | Stage 1, unchanged. |
| Match NGIO | `--mode object-aware` | Reproduces NGIO's ray-cast result, quirks included. |
| Match NGIO, improved | `--mode object-aware --improved` (name provisional) | Faster, more accurate object avoidance; built last. |

- **Match NGIO target:** 95–99% agreement with engine caches made with NGIO's
  ray cast on, measured per grass instance against the engine's own
  run-to-run variation, with every remaining difference attributed to a
  cause. Byte-exact cells are reported but are not the gate.
- **Order:** the Match NGIO mode is verified against the engine before any
  improved behaviour is built. Each improvement is measured as a difference
  from the verified Match NGIO output.
- **Grass cliffs:** part of Match NGIO as a toggle that defaults to on, as in
  NGIO. NGIO moves grass that hits a listed cliff object up onto the
  object's surface and tilts it to the surface (`RaycastHelper.cpp:694-845`);
  it creates no new grass. Built after object removal is verified.
- **Improved mode's overhead rule (decided 2026-12-19):** grass under
  bridges, arches and canopies is kept when there is room for it under the
  object, i.e. the grass instance's own space near the ground is clear;
  no fixed height threshold. Match NGIO keeps NGIO's top-down ray behaviour.
- **Hardware:** a GPU may be used if profiling shows it is needed. Match NGIO
  stays on a deterministic CPU path.

## Consequences

- Engine reference runs with the ray cast on are required (Frostbound's own
  `No Grass In Objects` GrassControl.ini already enables it).
- Unsupported collision shapes or scene members must be reported per cell,
  never treated as empty.
- The existing preflight-only collision code (F-176…F-262) is the starting
  point; publication stays disabled until the Match NGIO gate passes.

## Amendment 2026-12-18: how Match NGIO is measured

Two engine runs with identical inputs and NGIO's ray cast on agree on only
68.8% of Frostbound's leaves; the same check can hit in one run and miss in
the other (see
[E-ngio-raycast-reference](../experiments/E-ngio-raycast-reference.md)).
A cache-level comparison with one NGIO run therefore cannot reach the 95–99%
target, whatever the compiler does. The target keeps its meaning, "against
the engine's own run-to-run variation", and is measured as:

- **Leaf agreement on engine-stable leaves:** leaves on which at least two
  engine runs agree. With each run's own rejections replayed, the compiler
  reaches 96.2–96.3% there today. This tests everything but the collision
  decision.
- **Per-check decision agreement:** each NGIO check (a logged point) is
  labelled by the runs that made it: rejected in all, accepted in all, or
  unstable. The collision model is scored on the checks that are stable.
  Unstable checks are reported, not counted.

The emulation keeps NGIO's register bug (Confirmed: a reject skips the
engine's register reload), because the engine's output depends on it.

## Amendment 2026-12-19: the capsule does not resize

The first Context bullet is superseded. NGIO's resize writes
`hkpCapsuleShape+0x28`, but the radius is at `+0x20` (constructor
`0x140B1EED0`), so the capsule keeps its first check's radius for the whole
process (Confirmed by disassembly and by a per-launch fit; see
[E-ngio-raycast-reference](../experiments/E-ngio-raycast-reference.md) and
[ADR-0126](0126-tolerant-match-ngio-scene.md)).
