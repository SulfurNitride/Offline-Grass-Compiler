# Future LOD platform feasibility

## Status and scope

**Inference:** the offline grass compiler can become the first stage of a wider
offline LOD toolchain, provided the reusable world-resolution and asset layers
are kept separate from grass placement. This is a deferred direction, not a
current commitment to replace DynDOLOD. Accurate, Skyrim-free grass-cache
generation remains the product milestone.

The closest follow-on is grass LOD. DynDOLOD's official documentation says its
grass LOD consumes an existing current grass cache, represents grass with
billboards in object LOD, and generates it only for object LOD level 4. That
means a compiler that already owns the deterministic CGID result can feed a
grass-LOD exporter directly instead of asking users to install a prebuilt cache.

Reference: <https://dyndolod.info/Help/Grass-LOD>

## Reusable foundation

The grass compiler should expose these general-purpose boundaries without
making LOD generation a dependency of the grass milestone:

1. `ResolvedLoadOrder`: full/light FormKeys, overrides, deletions, injected
   records, and winning-record payload links.
2. `ResolvedWorld`: worldspaces, exterior cells, LAND, placed references,
   transforms, water, and persistent/temporary ownership.
3. `AssetResolver`: deterministic loose-file and archive overlay with provenance
   for meshes, textures, materials, and generated assets.
4. `SpatialScene`: terrain, static geometry, collision/query acceleration, and
   cell/worldspace coordinate transforms.
5. `ArtifactGraph`: content-addressed, deterministic jobs so unchanged cells and
   assets can be reused across grass or LOD builds.

**Inference:** these boundaries avoid duplicating the expensive work of
resolving a modlist and constructing its effective exterior world. They also
keep output-specific code—CGID, BTO, BTR, textures, or plugin records—outside the
record and asset truth layers.

## Staged expansion

### Tier 1: grass LOD exporter

- Consume the compiler's current CGID result and resolved grass models.
- Generate or accept deterministic grass billboards.
- Emit grass placements into object LOD level 4 using a separately verified
  writer.
- Compare placement counts, transforms, bounds, and rendered reference images
  against a pinned DynDOLOD/TexGen oracle.

**Inference:** this is the best first LOD experiment because it reuses the exact
grass result and has the narrowest output surface.

### Tier 2: static object and tree LOD

Object LOD combines optimized static models and textures into BTO meshes for
multiple LOD levels; the official documentation describes levels 4, 8, 16, and
32 and atlas-based textures. Tree LOD is a related but distinct billboard and
tree-LOD system.

References:

- <https://dyndolod.info/Help/Object-LOD>
- <https://dyndolod.info/Help/Tree-LOD>

This tier requires winning placed references and base records, NIF parsing and
geometry conversion, model/LOD matching rules, texture processing and atlasing,
bounds, material behavior, and BTO serialization. It is substantially larger
than grass LOD.

### Tier 3: terrain and water LOD

DynDOLOD's documentation explicitly assigns terrain and water LOD generation to
xLODGen rather than DynDOLOD. It describes terrain LOD meshes as BTR files and
terrain textures as DDS files, derived from LAND height and texture data, with
water additionally resolved from CELL and WRLD data.

Reference: <https://dyndolod.info/Help/Terrain-LOD-and-Water-LOD>

The current LAND/VHGT work is a real starting point, but an accurate replacement
would still need terrain normals/colors, texture-layer blending, distant meshes,
water, worldspace rules, texture baking, seams, and all required file writers.

### Tier 4: dynamic LOD and ecosystem compatibility

A broad DynDOLOD-class replacement would also need dynamic-reference selection,
generated plugin records, parent/master handling, rules and exclusions,
occlusion data, seasons, large-reference behavior, and compatibility with the
game-side LOD runtime. These remain **Unknown** until separately researched and
specified.

The high-level reason this is a separate tier is visible in the engine's LOD
model: nearby loaded cells transition into several distant systems rather than
one uniform output format.

Reference: <https://dyndolod.info/How-LOD-Works>

## Research gates

Expansion should happen only after each prior gate is reproducible:

1. Grass caches match the engine oracle across representative official and
   modded worlds without starting Skyrim.
2. The asset resolver reproduces the mod manager's effective loose/archive
   overlay and reports missing or unsupported inputs.
3. A grass-LOD prototype round-trips a small worldspace and passes structural
   and visual comparison against a pinned oracle.
4. Each new output format has an independent reader/validator and deterministic
   fixture tests before it is used on an arbitrary modlist.

## Present design consequence

**Confirmed project choice:** no current grass component may depend on DynDOLOD,
TexGen, xLODGen, Skyrim, SKSE, Proton, or Gamescope. Future LOD modules may
consume the same standalone core, but they remain optional output stages. This
preserves the immediate goal: a fast, clean cache generator usable with any
supported modlist.
