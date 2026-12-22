# Fallout: New Vegas

Work in progress: a grass cache for New Vegas. Nothing here is for players yet.
What is known so far: [E-fnv-grass-injection](../docs/experiments/E-fnv-grass-injection.md).

`oracle/` is a research plugin (xNVSE, game version 1.4.0.525). It plays a list
of steps in the real game with nobody at the keyboard, records all grass the
game creates and what that costs, and can put grass of its own in the game.

    oracle/scripts/build.sh        # needs the fnv-display-tweaks-builder image
    oracle/scripts/run.py --instance DIR --from PROFILE --steps oracle/steps/far.txt --out DIR

`run.py` works on a copy of the Mod Organizer profile and undoes everything
afterwards. The game needs the 4 GB patch. Steps are one per line: `cmd` (a
console command), `frames`, `ms`, `label`, `replace 1`, `far CELLS SPACING`, `dump`, `exit`.
`dump` writes the game's code: keep it and all captures under
`captures/private/`.
