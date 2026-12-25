// What the extension has to know about each game. The Mod Organizer windows
// have the same in mo2-plugin/offline_grass_compiler/new_vegas.py and oblivion.py.
'use strict';

module.exports = {
  skyrim: {
    vortexId: 'skyrimse',
    program: 'offline_compile_plan',
    // Its folders below AppData/Local and My Games, by store. vortexFolder: the
    // first as Vortex spells it, which matters on Linux.
    folder: 'Skyrim Special Edition',
    storeFolders: { gog: ' GOG', epic: ' EPIC', xbox: ' MS' },
    firstIni: 'Skyrim.ini',
    cacheExtension: '.cgid',
    modName: 'Offline Grass Cache',
    extender: { name: 'SKSE', file: 'skse64_loader.exe' },
  },
  'fallout-nv': {
    vortexId: 'falloutnv',
    program: 'fnv_grass_compiler',
    folder: 'FalloutNV',
    vortexFolder: 'falloutnv',
    firstIni: 'Fallout.ini',
    cacheExtension: '.fnvgrass',
    modName: "Ain't That a Blade in the Grass",
    extender: { name: 'xNVSE', file: 'nvse_loader.exe' },
    plugin: { folder: ['NVSE', 'Plugins'], name: 'GrassCacheFNV' },
    density: 4,
    reach: 2,
    needs: [{ part: 'objects', file: ['NVSE', 'Plugins', 'LOD Fixes.dll'], name: 'LOD Fixes and Improvements - NVSE' }],
    notes: { trees: 'Distant trees need bUseDistantTrees=1 and fTreeLoadDistance (40000, for example) in ' +
      '[TerrainManager] of the game\'s INI files, and are made only for trees that a plugin marks "Has Tree LOD", ' +
      'as LOD packs do.' },
    details: ['medium', 'high', 'low'],
    distanceArchive: 'Distance',
    textures: [1024, 512, 2048],
  },
  oblivion: {
    vortexId: 'oblivion',
    program: 'oblivion_grass_compiler',
    folder: 'Oblivion',
    vortexFolder: 'oblivion',
    firstIni: 'Oblivion.ini',
    cacheExtension: '.obgrass',
    modName: 'Then Pay With Your Sod',
    extender: { name: 'xOBSE', file: 'obse_loader.exe' },
    plugin: { folder: ['OBSE', 'Plugins'], name: 'GrassCacheOB' },
    density: 2,
    reach: 1,
    needs: [{ part: 'any', file: ['Unofficial Oblivion Patch.esp'], name: 'Unofficial Oblivion Patch' }],
    notes: {},
    treesAsObjects: true,
  },
};
