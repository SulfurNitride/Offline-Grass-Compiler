# ADR-0060: Bounded dedicated-prefix initialization diagnostic

Date: 2026-08-24

## Status

Accepted for developer-only isolated Proton bootstrap diagnosis. This does
not authorize Skyrim, Gamescope, SKSE, the runner-installed Skyrim
installed-path / `reg.exe` registry stage, modlist access, or a Wine/Proton
dependency in the offline compiler.

## Decision

The large-reference runner must treat prefix initialization as an explicit
fail-closed stage. Its tagged helper is tracked by the existing lifecycle
identity boundary. When capture is enabled, a separate bounded pipe wrapper
captures at most 8192 bytes per stream without changing Proton's resource
limits. A held runtime directory descriptor authenticates the output objects;
a held capture descriptor authenticates one exclusive mode-0600
`PrefixInitialization.json` artifact.

The record contains only schema/event/label, allowlisted outcome, helper exit
status, timeout flag, identity result, and bounded stdout/stderr bytes (or an
oversized marker). Missing, malformed, replaced, oversized, or duplicate
artifacts refuse. Timeout cleanup remains owned by the existing exact-prefix
scanner and pidfd path; no numeric PID signal is introduced.

The harmless live harness uses the existing transient user-systemd service and
only `Proton run cmd.exe /c exit` under a fresh ignored runtime root. Its
result cannot promote a Skyrim/A/B run or change any offline compiler gate.
“No registry setup” means only that the runner-installed Skyrim installed-path /
`reg.exe` stage is absent; Proton prefix initialization itself creates normal
Wine registry hives.

## Evidence

**Confirmed:** Implementation and synthetic coverage are in
`scripts/observer-process-lifecycle.sh:766-958`,
`tools/run_bounded_helper.py:1-144`,
`tools/write_large_ref_prefix_initialization.py:1-348`, and
`tests/test_prefix_initialization_diagnostic.py:1-463`.

**Unknown:** The final tracked-helper `exec` identity repair was not live
proven after the three-attempt milestone limit. A future fresh harmless probe
is required before any A authorization.
