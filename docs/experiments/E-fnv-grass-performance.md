# Experiment: what New Vegas grass costs, and what could make it cheaper

- Status: Measured on one machine; no remedy built yet
- Priority: P1

## Question

Would 2D far grass or culling pay, and where does the cost lie?

## Method (2026-12-21, Viva New Vegas Extended, WastelandNV)

`fnv/oracle/steps/gpu.txt`: 3 places, 3 directions each, standing still,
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

## What follows

- 2D far grass and culling of far grass can save at most the 0.7 ms at 6 cells.
  They matter for a longer reach or more far plants.
- **Hypothesis:** drawing near grass front to back saves most, because the card
  can skip plants behind others. Next to test.
- A lower density close up is the certain remedy.
