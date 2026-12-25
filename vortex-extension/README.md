# Offline Grass Compiler for Vortex

One extension for each game: Skyrim Special Edition, Fallout: New Vegas and
Oblivion. Each adds **Build grass** to Vortex' Mods page, builds the grass for
your mods without starting the game, and installs it as a mod.

## Install

1. Download `OfflineGrassCompiler-<game>-<version>-Vortex.zip`. Do not unpack it.
2. In Vortex, open **Extensions** and drop the zip on the field for files at the
   bottom of that page.
3. Restart Vortex when it asks.

It is an extension, not a mod: *Install From File* on the Mods page is the wrong place.

## Use

1. Manage the game, install your mods and sort the plugins as usual.
2. On the **Mods** page, press **Build grass** in the toolbar. It may be behind the
   **…** button.
3. Choose the settings and press **Build**. It takes seconds.

Vortex deploys the other mods, and the result appears as a mod, enabled and deployed:
*Offline Grass Cache* (Skyrim), *Ain't That a Blade in the Grass* (New Vegas) or
*Then Pay With Your Sod* (Oblivion). For the last two it contains the game plugin that
shows the grass. Build again after changing mods or their order; that replaces the
earlier grass. When a build fails, the earlier grass stays.

The settings are those of the [Mod Organizer windows](../mo2-plugin/README.md). In
Skyrim they follow NGIO's `GrassControl.ini` until you change them here. A grass cache
of another mod should be turned off; the extension says when it finds one.

**Not in the Vortex version:** packing Skyrim's cache into a BSA, the list of
worldspaces to choose from (their names are typed instead), and the settings of the
Improved mode.

What the compiler said is behind **Log** in the result, and in
`offline-grass-<game>.log` in Vortex' data folder (`%APPDATA%\Vortex`).

## Tested

In Vortex 2.12.0, built from its source, on Linux, with one mod list for each game: the
grass was byte for byte that of the command line, also when building again, and a build
that fails leaves the earlier one in place. **Not tested:** Vortex on Windows, and the
result in a game started from Vortex.

## Code

Plain JavaScript without a build step.

| File | What it is |
|---|---|
| `games.js` | what differs between the games |
| `build.js` | everything that does not need Vortex: NGIO's settings, the command line, the compiler's output, the mod's files |
| `index.js` | the button, the windows, deploying |

    OGC_BIN=build/linux node --test vortex-extension/tests/build.test.js
    scripts/package-vortex-extension.sh skyrim     # or fallout-nv, oblivion

The compiler gets the game's folder with [`--game`](../docs/COMMAND_LINE.md). The
script writes `info.json` and `game.json`, which make the package that of one game.
