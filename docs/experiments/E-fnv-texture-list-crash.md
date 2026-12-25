# Experiment: New Vegas crashes in its list of loaded textures

- Status: Answered; repaired by our game plugin, not released
- Priority: P1

## Question

Why does the game (1.4.0.525) crash at 0x00A61A74 when it jumps across the Mojave (`cow`), and is it our doing?

## Answer

It is the game's. **Confirmed**, 11 jumps, one mod list, in turn: 2 of 5 runs crashed with none of our files, 3 of 5 with them.

The game keeps its loaded textures in a table by path (0x011F4464) and in a list by their file in an archive (0x011F4468, 1001 buckets).

- **Confirmed** (code): before it frees an entry (0x00A61890) it takes it out of the list by its file (0x00A61670), which removes the first entry
  with that file. If that is another entry, the freed one stays in the list, and the next search in that bucket reads freed memory.
- **Confirmed** in the running game: that happens. Our plugin found the freed entry still in the list 3 or more times in every run.
- **Unknown:** why two entries have the same file.
- **Confirmed** (code): the search (0x0043C4F0) does not take the list's lock (0x011F4480), while adding and removing do. With only this repaired
  the game still crashed, in 1 of 6 short runs and after 19 jumps of the long one.

`fallout-nv/plugin/src/TextureList.h` repairs both: it takes the lock, and takes the right entry out before it is freed.

**Confirmed**, with both repairs: no crash in two runs of 110 jumps and ten of 11. In one of the long runs 3 or more were taken out, in the other
at least 300. **Inference:** textures without a name, as ours had in the second one, make it far more common, see [archives](E-fnv-lod-archives.md#textures-need-their-path).

An older crash at 0x00CBF76C was not seen again and is still unexplained.
