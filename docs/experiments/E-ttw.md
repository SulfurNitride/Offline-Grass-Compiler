# Experiment: Tale of Two Wastelands

- Status: Open. Grass and the distant view load and look right; not offered yet
- Priority: P2
- Closes when: trees are shown from afar, the cost is known in play, and the Mod Organizer window was tried in such an instance

## Question

Does what we make for New Vegas work with Fallout 3's lands in it?

## So far

2026-12-25, a large mod list for Tale of Two Wastelands, run hidden with `scripts/run-in-game.py` (game name `TTW`):

- **Confirmed:** the compiler builds grass for all 39 maps in 5 s, and the distant view of the `Wasteland` in 191 s: 2.3 GB in three archives.
- **Confirmed:** the New Vegas game plugin loads both as it is. Seen in game at three places, without holes, wrong colours or a crash.
- **Confirmed**, not yet good: 24,385 trees are not shown from afar, because no plugin marks them "Has Tree LOD". The list's own packs show them.
- **Confirmed**, 1920x1080, one run each, medians, with the list's own packs and with ours and grass to 12 cells: 3.1 and 6.7 ms south-east from
  cell -8 -4, 3.6 and 6.7 ms north from there, 2.5 and 2.8 ms over Washington. The game commits 786 and 1,100 MB.
- **Unknown:** how much of that is grass and how much objects; long play; the Mod Organizer window, which knows this game as `TTW`.

Reported and left out: three models of a kind we do not read, `landscape\burntground01.dds` (not found), and 18 collision shapes of `bhkSPCollisionObject`.
