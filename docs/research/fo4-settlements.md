# Fallout 4: no grass in what players build

- Status: **Confirmed** in game with 1.11.240 (2026-12-23), with objects placed, moved and deleted by console
  commands, and with a floor built in the workshop.
- Source: the program's code and runs of `fallout4/plugin`.

## How it works

- The compiler writes `Grass/Settlement.ogcgrass`: which blocks of 16 units each item touches, for all
  that recipes (COBJ) make. In a 34-plugin load order 3,514 of 3,776 items have such a shape, 3.8 MB.
- An object the player makes has a FormID `FF......`. The plugin looks over the list of one loaded cell
  a frame (`cell + 0x70`, count `+0x80`, lock `+0xC0`). No workshop events are needed, and a loaded save works the same.
- When an item is new, moved or gone, and rests for two looks, the plugin removes the grass of the
  cells it can touch and lets the game read them again.
- The game reads each patch of plants with one call (`0x17D868C`). The plugin sets the rotation of a hidden
  plant to zero there, which leaves it without a size. The files stay as they are.
- A plant is hidden when it touches the item, or when the item is less than 128 units above its foot.
  A floor on uneven ground hangs above some of the grass, and nobody can stand there.

## Measured

- A floor (`000E0B88`) at five heights over a slope hides 17, 45, 31, 16 and 0 plants. A separate calculation from
  the files gives the same. Without the 128 units it would be 17, 39, 2, 0 and 0.
- One item in thick grass: 0.7 ms to read the cell again. 300 on one spot: 9.3 ms.
- Grass is gone in a placed deck, comes back when it is moved or deleted, and stays hidden after saving, going away and loading.

## Not covered

- **Grass that is an object.** The game also has clumps placed by hand, such as `GrassMoundHalves10` and
  `DriedGrassCluster01` (STAT). They are not in grass files, and stay under what players build. **Confirmed** in
  Sanctuary, cell -20 21: what was left under a shack floor were six of these (`00083D8C` to `00083D90`, `00056FC2`).
  They are in the cell's precombined meshes (`XCRI`), so disabling them changes nothing in sight; with
  `bUseCombinedObjects=0` it leaves bare ground.
- What the game put there itself: grass does not come back when a player scraps it, nor leaves
  when they move it.
- A settlement not yet visited in this session shows its grass from afar.
- Buildable items without a shape: 262, mostly without collision.
