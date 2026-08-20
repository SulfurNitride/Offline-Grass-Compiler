# Skyrim 1.6.1170 grass research targets

## Runtime identity

The locally installed executable and the existing runtime-validation copy are
byte-identical.

- Runtime: Skyrim SE/AE `1.6.1170.0`
- SHA-256: `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`
- PE image base: `0x140000000`
- Address Library source used locally: `versionlib-1-6-1170-0.bin`

The executable and Address Library database are not stored in this repository.

## Resolved NGIO targets

Resolved with `tools/addresslib_lookup.py` and the pinned NGIO offsets:

| Purpose | Address Library calculation | RVA | Preferred VA |
|---|---:|---:|---:|
| Candidate acceptance/cliff injection | `15381 + 0x664` | `0x203E74` | `0x140203E74` |
| Save filename interception | `15372 + 0x6A3` | `0x201CB3` | `0x140201CB3` |
| Load filename interception | `15374 + 0xE5` | `0x202B35` | `0x140202B35` |
| Grass queue increment | `13335 + 0xD0` | `0x19F380` | `0x14019F380` |
| Completion hook | `13278` | `0x1999C0` | `0x1401999C0` |
| Grid-radius patch | `15370 + 0x17D` | `0x20123D` | `0x14020123D` |
| Dense-mode patch | `15370 + 0x258` | `0x201318` | `0x140201318` |
| Shape-count patch | `15383 + 0x129` | `0x204549` | `0x140204549` |
| Shape-capacity patch | `15385 + 0x68` | `0x204DB8` | `0x140204DB8` |

Preferred VAs assume the standard image base. Runtime instrumentation should use
module base plus RVA and must not assume ASLR chooses the preferred base.

## Static-analysis limitation

Disassembling the on-disk bytes at the candidate RVA produces invalid/gibberish
x86-64 rather than the instruction pattern NGIO expects to patch. The inspected
Steam executable's relevant code region is therefore not directly usable as a
plain static-analysis image.

This does not block the oracle-first plan. NGIO already demonstrates that the
expected instructions exist in the loaded process image. The next safe target is
a diagnostic SKSE plugin that logs a small runtime byte window and candidate data
from the loaded module. No executable bytes should be committed.

## Reproduction commands

```text
python3 tools/addresslib_lookup.py <versionlib-1-6-1170-0.bin> \
  15381 15372 15374 15370 15383 15385 13335 13278
```

The output is stable for the pinned Address Library database and should be
regenerated for every supported runtime.

