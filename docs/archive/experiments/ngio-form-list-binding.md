# Experiment: strict NGIO FormID-list binding

Date: 2026-08-28

Status: bounded offline experiment; no native/runtime conclusion

## Question

Can a canonical mode-one `GrassControl.ini` form-list subset be resolved
deterministically against an explicit offline load order without guessing
plugin membership or silently dropping unresolved records?

## Method

Use the pinned NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` as source context. Its list
declarations are at `src/Config.cpp:64-70,147-152`, menu-time parsing at
`src/Hooks.cpp:82-116`, and `CachedFormList::TryParse` at
`src/Util.cpp:255-432`. Build a synthetic public plugin snapshot, resolve
headers and winning records, and bind semicolon entries using the project
resolver. Repeat the CLI fixture and parse every NDJSON line with Python's
standard-library JSON parser.

## Result

**Confirmed:** syntax/scalar resolution completes before load order; typed
binding then requires explicitly loaded plugins and live winning records.
Full-plugin IDs are masked to 24 bits, light-plugin IDs to 12 bits, and the
verified source-visible `fe` prefix is accepted for light plugins. The result
owns exact-sorted/deduplicated `FormKey` vectors and repairs settings spans
after moves. Base/grass/cliff lists bind to the typed settings, while an empty
texture list leaves nonzero width inert and a nonempty texture list refuses
`landscape-texture-sampling-unsupported`.

The repeated strict fixture binds one case-normalized live entry and reports
its source path/line, input count, and bound count. Placement remains
deterministic and no publication or output artifact is written.

Focused adversarial coverage confirms that binding reconstructs the supplied
header snapshot and compares its nonempty descriptor exactly with both the
resolver and winning-record index. Same-count reordered/altered headers and a
foreign same-count index fail before lookup and leave no value. The exact
4,096-entry input budget is admitted and exact-key deduplicated; 4,097 is
refused transactionally. A bound owner moved once still feeds the actual
scene-query ignored-grass, ignored-base, and cliff routing branches.

## Limits

This does not establish source/native list multiplicity/order, runtime-ID
collision behavior as a project policy, native filtering timing, type
coercion, landscape texture sampling, native scene membership, Havok
narrowphase equivalence, or collision-CGID publication. Those remain
**Unknown/refused**. No Skyrim, Wine/Proton/Steam, modlist, private capture,
or proprietary input was used.
