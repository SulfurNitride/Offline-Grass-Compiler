# Experiment: what New Vegas grass costs, and what could make it cheaper

- Status: Hiding grass behind land and drawing near plants first are built; one machine
- Priority: P1

## Question

Would 2D far grass or culling pay, and where does the cost lie?

## Method (2026-12-21, Viva New Vegas Extended, WastelandNV)

`fallout-nv/oracle/steps/gpu.txt`: 3 places, 3 directions each, standing still,
without a frame limit; one run each. The game's own grass, the cache at density
6 without distant grass, and with 6 cells of it. Hidden grass was worked out
offline from the land's heights at 1,500 random places on dense grass, eyes at
120 units; objects were left out.

## Results

Median frame in ms, mean of the 9 views (captures `gpu-*`):

| | 3840x2160 | 1280x720 |
|---|---|---|
| Game's own grass | 7.0 | 2.2 |
| Density 6, no distant grass | 10.0 | 2.7 |
| Density 6 and distant grass | 10.7 | not run |
| Density 4 and distant grass | 9.3 | not run |
| Density 2 and distant grass | 7.7 | not run |

- **Confirmed:** at 4K the dense grass near the player costs 3.0 ms on average
  (0.5 to 6.8), the distant grass 0.7 ms (0.3 to 1.1).
- **Confirmed:** the near grass costs about 0.45 ms at 720p. **Inference:** it is
  mostly paid by pixel, probably plants drawn over each other. (720p may be
  limited by the processor, which would hide a part.) Distant grass was found to
  cost by plant in [E-fnv-grass-injection](E-fnv-grass-injection.md); that does
  not hold for near grass.
- **Confirmed** (offline): land hides 72% of the distant plants checked by
  512-unit chunk, 53% checked by whole cell. Near: 37% in the first ring, 56% in
  the second.
- **Confirmed:** a plant has 63 triangles on average, up to 281.

## Remedies (same views, density 6, 6 cells of distant grass, 3840x2160)

The cache holds the lowest land of each 256-unit square. The plugin hides a
group of up to 228 plants when the land blocks the line to every fourth of them
(`HideBehindHills`), and sorts the plants of a group by distance
(`NearestFirst`), within 0.3 ms a frame.

| | mean of 9 views | heaviest view |
|---|---|---|
| neither (two runs) | 10.7, 10.7 | 16.7, 16.7 |
| behind hills | 9.9 | 14.3 |
| nearest first | 10.3 | 14.9 |
| both | 9.7 | 12.6 |
| both, as committed | 9.6 | 12.7 |
| both, density 4 | 8.7 | 11.3 |

- **Confirmed:** both help, most where grass is dense. Sorting the groups as well
  gave nothing (10.3 and 9.8) and was removed.
- **Confirmed:** on a walk over open plains the mean frame only fell from 7.62 to
  7.52 ms: little is hidden there (captures `w-on`, `w-off`).
- **Confirmed:** pictures of both walks and of the views show the same grass.
- A view from below the land hides nothing, so that holes in it are safe.

## Pauses while walking (2026-12-21)

`fallout-nv/oracle/steps/walk-plains.txt` at 4K, density 6, two runs each (captures
`s-*`). A jump is a frame over 4 ms longer than the median of the 11 around it.

| | jumps | longest grass update |
|---|---|---|
| Game's own grass | 2, 4 | 5.2, 5.1 ms |
| Cache, no distant grass | 3, 3 | 5.2, 5.3 ms |
| With distant grass, before | 7, 6 | 11.1, 10.3 ms |
| With distant grass, now | 3, 3 | 4.1, 4.1 ms |

- **Confirmed:** the plugin gave a distant cell back at the border and the game
  made the same plants again at once. A cell that is complete now stays.
- **Confirmed:** the jumps that remain lie outside the grass updates and near the
  same places as without the plugin.
- **Confirmed:** a grass was missing after that change until the plugin waited for
  its model: `GetOrCreateGrassGroup` returns nothing while the model loads, and
  the plants are lost. The game asks again; the plugin had not. The 4K costs above
  were measured again afterwards and stand (9.7 ms, density 4: 8.7 ms).

## Open

- 2D far grass can save at most the 0.7 ms of distant grass at 6 cells. It
  matters for a longer reach or more far plants.
- **Unknown:** whether re-sorting while walking shows as a flicker in the wind;
  only still pictures were compared.
- **Unknown:** distant land is simplified, so grass right behind a ridge might be
  hidden where the simplified land is lower.
