# Native REFR transform experiment

Status: bounded opt-in runtime experiment; native evidence is not yet
promoted.

The experiment uses the project-authored controlled Riverwood cell-load path
and no final modlist or user profile. Each fresh process validates Skyrim
1.6.1170 and the private Address Library hash, resolves ID 19753, obtains its
exact unwind range, and records native `GetTransform` outputs for loaded REFR
static REFR records in the controlled fixture CELL. Dynamic ACHR records are excluded so
the repeated set is not changed by runtime actor movement. The bounded set is selected
by lowest FormID, and reports whether the visited-reference bound was reached.
The records retain only raw float bit patterns, stable FormIDs, parent CELL
IDs, code-range RVAs, and SHA-256 values in the public summary; raw code and
logs remain ignored private artifacts.

The analyzer consumes exactly three fresh captures. It rejects malformed,
truncated, wrong-runtime, wrong-bounds, duplicate, missing, inconsistent, and
raw-code-bearing records. It explicitly handles partial status as
inconclusive. Candidate comparison covers six Euler orders, sign variants, and
transpose variants, with exact bit comparison where the native output permits
it and a declared bounded numeric fallback otherwise. The runtime scanner
marks unresolved direct calls and unsafe/truncated relative or indirect/far
control transfers (`E9`/`EB`, `FF /2`, `FF /3`, `FF /4`, and `FF /5`) partial,
and emits range-level `complete` from that same conservative classifier, so
this mode cannot silently treat incomplete data flow as complete.

The default analyzer rejects schema 1. For the archived runs only, the
explicit `--legacy-schema-1-partial` command accepts their bounded old shape,
projects approved fields in memory, forces `control_flow_complete:false` and
`partial-code`, and produces no promotion result. The command and digest are
recorded in the research log.

The decisive gate requires an identity case, all three individual axis cases,
one genuinely noncommuting finite XYZ case, stable repeated corrected-schema
results, complete direct-callee/control-flow coverage, one unique candidate
equivalence class, and exact matrix-bit coverage. Runs 7-9 are archived
schema-1 records; conservative migration sets control-flow completeness
false. They have no X-only sample, produce one admissible class with two
aliases, and have no exact candidate. Until that gate passes,
`normalized-reference-space-v1-rz-ry-rx` stays a project diagnostic and no
REFR-to-NiAV or collision-body semantics are inferred.

The private runner's cleanup first renames the fresh child to a randomized
quarantine name under the held root descriptor, revalidates device/inode and
owner-only state, and then removes only the verified quarantine tree. A
detected basename/quarantine replacement is left as residue and fails closed.
Portable Python filesystem APIs do not guarantee safety against an adversarial
same-UID process racing the namespace; that threat is explicitly Unknown.
