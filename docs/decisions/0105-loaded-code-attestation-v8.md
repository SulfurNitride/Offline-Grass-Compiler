# ADR 0105: separate schema-8 loaded-code attestation

Date: 2026-08-31

## Decision

Create a separate `loaded-code-attestation-v8` mode and contract for one
future loaded-byte observation. It accepts only role `loaded-code-01`,
repetition `1`, runtime `1.6.1170.0`, and the authenticated 349-byte target
(`RVA 0x1A0450`, disk SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`). The
native probe uses `GetModuleHandleW`, bounded PE64 header checks,
`VirtualQuery`, a checked fixed-size self-read, and in-process BCrypt SHA-256.
It emits no address, path, pointer, bytes, or selector fact. A digest mismatch
is valid attestation evidence, not a probe failure.

`VirtualQuery` must report committed, non-guard executable `MEM_IMAGE` pages
whose allocation base is the main module for both the header and target span.
The runner binds canonical stock-image and plugin identities before fresh-root
creation. Its helper subprocesses write to unlinked owner-only temporary files,
are polled under a ten-second bound, and are rejected above a 16 KiB output
cap.

The native artifact identity is a stable contract digest, not the plugin's
own file SHA-256. A file cannot safely embed its final digest without a
recursive fixed-point scheme. The runner therefore authenticates the exact
rebuilt DLL externally and adds that digest to the schema-8 envelope only;
the native terminal never claims to have verified its containing file.

The schema-8 parser, terminal/envelope names, runner contract, and fake
lifecycle are not accepted by v7 tooling. Normal production finalization
requires complete LF/CRLF spdlog framing with exact active/admitted lines;
JSON-only and schema-7 records fail closed. Fake children are allowed only for
process-free lifecycle tests: they emit a separate schema-1
`loaded-code-attestation-fake-v8` record with `native_execution=false` (or no
record for a missing-output mode), never call the production contract
validator, and never publish `GrassOracle.raw.log`, `LoadedCodeTerminal.json`,
or `LoadedCodeEnvelope.json`. A full-runner regression feeds every regular
fake capture artifact to production validation and publication; all are
refused. Fake artifacts therefore cannot be confused with native evidence.

## Rationale and boundary

The F-283 static audit established that ordinary PE mapping and base
relocations do not explain the invalid on-disk interval, while F-282A showed
the interval is not a contiguous x64 body. A loaded digest is therefore the
smallest useful correspondence measurement. It cannot establish that the
loaded module is the authenticated stock image unless a separately reviewed
runtime identity gate does so, and it cannot establish `GetLandTexture`
selection semantics.

The isolated runner preserves the reviewed owner-only fresh-root/shared-lock,
descriptor-rooted staging, exact `env -i` contract, terminal-first publication,
and no-retry boundaries for process-free admission/fake tests. Its Python
process-group draft is not an adequate Proton ownership boundary because
wineserver descendants may reparent. The nominal `--launch` action therefore
refuses before root creation. A real launch requires first integrating the
reviewed cgroup plus dedicated-prefix scanner/cleanup sequence used by the
LAND runners, then a new independent review. No real run was performed for
this decision.

## Evidence

**Confirmed:** strict native memory-gate tests, parser tests, and fake runner
tests are process-free and pass. **Unknown:** live page state, live digest,
module provenance, and all LAND selection behavior. CommonLibSSE-NG ABI evidence
is pinned to commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TES.h:67-76` and `src/RE/T/TES.cpp:118-123`.
