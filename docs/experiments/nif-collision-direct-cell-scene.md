# Experiment: normalized direct-CELL collision slice

Status: synthetic and controlled offline diagnostic; native equivalence
unverified.

## Implemented checks

Synthetic exterior CELL fixtures exercise two references sharing one decoded
NIF owner. The experiment verifies distinct stable reference body IDs,
preserved triangle ordinals, independent transforms, canonical merge order,
serialized collision-layer retention, and construction of one normalized BVH
scene. It also verifies that the successful result retains
`largeReferenceMergeUnknown` and reports `nativeSceneComplete=false`.

Default inventory mode keeps native-merge-blocked geometry undemanded. The
explicit direct-slice mode demands it without clearing membership/blocker
facts. Unrelated owner-content provenance, collision layers outside 0..63, and
a narrowed aggregate triangle cap fail transactionally with empty geometry.

## Controlled corpus check

Run `offline_nif_collision_asset_select --cell-scene-census` with explicit
ordered plugin and asset-source inputs. Repeat the same command and compare the
complete schema-7 stdout bytes. Record ready/incomplete status classes and
confirm `direct_slice_native_complete_cells` remains zero.

## Promotion gate

This experiment cannot promote native scene completeness. Promotion requires
decisive evidence for WRLD RNAM merge, actual CELL/neighborhood attachment,
missing shape conversion, serialized-filter runtime mapping, and NGIO query
semantics. Until then, compiler generation must reject these slices as an exact
scene source or expose their use as explicitly incomplete diagnostic behavior.
