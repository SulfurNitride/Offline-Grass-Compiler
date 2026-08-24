# Bounded Proton-prefix initialization diagnostic

Date: 2026-08-24

## Question

Can the isolated runner preserve the exact result of fresh Proton-prefix
bootstrap when it fails before the runner-installed Skyrim installed-path /
`reg.exe` stage, without launching Skyrim or weakening exact-prefix cleanup?

“No registry setup” in this experiment refers only to that runner-installed
stage. Proton prefix initialization did create normal Wine registry hives in
the corrected attempts (`system.reg`, `user.reg`, and `userdef.reg`).

## Boundary

The diagnostic is developer-only oracle infrastructure. The dedicated probe
enters the same authenticated transient user-systemd service/cgroup boundary
as the large-reference runner, creates a fresh root below ignored
`runtime/private`, and invokes only `Proton run cmd.exe /c exit`. It does not
read a modlist or launch Skyrim, Gamescope, SKSE, or a game executable.

The lifecycle opens fresh runtime output files through a held descriptor and
uses `tools/run_bounded_helper.py` to cap stdout/stderr pipes at 8192 bytes.
The cap is applied only to the streams; applying `ulimit -f` to Proton was
rejected after the first probe caused its prefix copy to fail with
`OSError: [Errno 27] File too large`. The output/identity data is preserved by
`tools/write_large_ref_prefix_initialization.py` as one exclusive 0600
`PrefixInitialization.json` under the held private capture directory. The
record has no environment dump or command-line serialization.

## Evidence status

**Confirmed:** Synthetic success, nonzero, timeout, identity, oversized
output, exclusive-artifact, descriptor, inherited-pipe, and runner-wiring
tests pass. The
production runner refuses helper nonzero/timeout/identity failures and any
diagnostic-preservation failure; existing exact-prefix cleanup and zero
process proof remain in force.

**Confirmed:** The latest prior retained root had a complete fresh Proton
prefix but no registry/Skyrim/capture artifact. Its final unit was absent or
empty after bounded cleanup and no Wine survivor remained. This established
the failure layer but not its cause while output was suppressed.

**Confirmed historical pre-final-repair record:** Three harmless live attempts
were bounded and private. The first exposed the diagnostic's unsafe
`ulimit -f 16`; the two corrected
attempts created complete prefixes and reported Proton status 0 but were
refused by the tracked helper identity check before the final `exec` repair.
All units were collected and no survivor remained.

**Confirmed:** Exactly one fresh post-repair probe succeeded under unit
`ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. The private
capture/runtime leaves are
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
`runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`; the
exclusive mode-`0600` artifact SHA-256 is
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116` and
strict validation reports `success`, helper `0`, `timed_out=false`, and
`verified` identity. The fresh prefix remained fully contained below the
runtime root, and the final unit was `not-found/inactive/dead` with an absent
cgroup and no matching process survivor. This is developer-oracle evidence
only; it does not authorize Skyrim, the runner registry stage, or a production
Wine dependency.

The single allowed follow-on Fixture A run did not pass its separate root
identity gate: census refused `proc cmdline contains an empty argument`, with
no accepted root or release ACK. Fixture B was not started. Further live
retries are not implied; diagnose the bounded census input with static or
synthetic evidence first. A synthetic `<staged-path>\0\0` proc payload now
reproduces that strict refusal; whether the runtime-generated empty argument is
expected remains **Unknown**.
