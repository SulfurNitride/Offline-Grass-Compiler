# Experiment: New Vegas' distant view in archives

- Status: Answered; built and seen in game, not released
- Priority: P2

## Question

The distant files of all maps take 3.9 GB as loose files. Can the game read them from compressed archives without an
`.esp`, with the same picture and without new hitches?

## Answer

Yes. `--lod-archive PATH` packs them into `PATH - Meshes.bsa` and `PATH - Textures.bsa`, and the game plugin opens every
`.bsa` in `Data\Grass`. Packing took 4 s of 99 here.

**Confirmed**, the Mojave at medium detail: 2,748 MB of loose files become 1,136 MB (meshes 793, textures 343).

**Confirmed** in game (1.4.0.525, five places at noon, the same build packed and loose, over an earlier LOD pack's archives):
0 to 0.08% of the pixels differ.

**Confirmed**, no cost in play: a flight of 35 s from Novac to New Vegas at 4K without a frame limit, two or three runs each, in turn.

| | mean of all frames | 99% | longest | memory at the end |
|---|---:|---:|---:|---:|
| loose, with distant grass | 8.05, 8.08 ms | 15.7, 15.9 | 22.7, 22.2 | 775, 773 MB |
| packed, with distant grass | 8.03, 8.18 ms | 15.6, 15.9 | 22.8, 25.8 | 779, 771 MB |
| loose, no far grass | 6.79, 6.78, 6.79 ms | 14.5, 14.4, 14.4 | 16.8, 17.5, 16.1 | 747, 735, 745 MB |
| packed, no far grass | 6.79 ms | 14.2 | 16.2 | 739 MB |

So all grass to 12 cells costs 1.3 ms a frame on this way.

## Textures need their path

At first our archive of textures had no path before each file (flag 0x100), though the game's own and those of LOD packs have it. The picture was
right and the flight above fast, but a run of 110 jumps across the Mojave (`cow`) stood still at every stop, for up to 18.7 s.

**Confirmed** in the running game: it takes a texture's name from that path. Ours had an empty one, its table of loaded textures keeps only one
texture for a name, and so ours were never found there. Every model loaded the sheet of buildings (45 MB) again.

**Confirmed**, six jumps, one run each, the Mojave's files, all compressed:

| | longest frame at each, s | loads of the sheet | unpacked |
|---|---|---:|---:|
| without the path | 3.5, 2.7, 1.8, 17.8, 2.1, 14.3 | 396 | 22.4 GB |
| with it | 3.1, 2.4, 1.4, 1.9, 1.8, 1.8 | 7 | 4.3 GB |

With the path, 110 jumps had no frame over 3.0 s, and half of them none over 2.0 s.

Compression was not the cause: not compressing also made the jumps short, but only because each needless load was faster, and it took twice the space.

## How the game does it

**Confirmed** in the running game's code:

- It opens only archives that begin with an active plugin's name. The function for that is 0x00AF4BE0: a path below `Data`,
  the kinds of files (0: as the archive says), and whether its files win over those of archives opened before it.
- The archives are a list (0x011F8160, lock 0x011F8170), and the first one with a file wins. The game puts a mod's archive
  **behind** those of earlier mods. In a first version an older LOD pack's archives won, so the plugin moves ours to the front.
- **Loose files win over ours**, seen in game with the loose files of an earlier build below. With archive invalidation, on in
  most games with mods (`bInvalidateOlderFiles`, 0x011ACDF9), the game strikes loose files from an archive as it opens it. Turning
  that off for ours changed nothing; in the running game the lookup goes on in code outside the program (call at 0x00AF69BF),
  so another mod has changed it. **Unknown:** which, and how it is without it.
- We open them at xNVSE's `DeferredInit` message, before the main menu.

The hash of names in archives of version 104 was compared with five real ones: every file name gave the stored value.

## Limits

- What another active mod has loose, the compiler leaves loose, so that the order of the mods decides, as before. This is
  common: the patch YUP has 203 such files, most for `Lucky38World`. A mod with loose distant files that is added after a build
  wins until the next build.
- The game plugin has to be installed. Without it the archives do nothing.
- An archive stays under 2 GB; more goes into `NAME - Textures 2.bsa` and so on.
