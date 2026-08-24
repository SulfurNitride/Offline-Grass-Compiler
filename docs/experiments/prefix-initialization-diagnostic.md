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

**Confirmed:** Three harmless live attempts were bounded and private. The
first exposed the diagnostic's unsafe `ulimit -f 16`; the two corrected
attempts created complete prefixes and reported Proton status 0 but were
refused by the tracked helper identity check before the final `exec` repair.
All units were collected and no survivor remained.

**Unknown:** Whether the final `exec`-replacement repair yields a stable live
identity/bootstrap result. The smallest next experiment is one fresh probe
run followed by an exact cgroup scan and unit absence/empty inventory check.
No A/B or game launch follows automatically.
