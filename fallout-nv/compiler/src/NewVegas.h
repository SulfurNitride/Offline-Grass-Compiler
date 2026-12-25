#pragma once

#include "ogc/gamebryo/CacheFormat.h"
#include "ogc/gamebryo/Game.h"

// Fallout: New Vegas; Fallout 3 and Tale of Two Wastelands build with it too.
inline ogc::gamebryo::Game NewVegas()
{
    ogc::gamebryo::Game game;
    game.program = "fnv_grass_compiler";
    game.installed = ogc::InstalledNewVegas();
    game.archives = "fallout - ";
    game.extension = ".fnvgrass";
    game.magic = ogc::gamebryo::kNewVegasMagic;
    // Static, animated static, trees, terrain, ground. Not: clutter and props
    // that move, wire fences (3, transparent), triggers, water.
    game.collisionLayers = 1ull << 1 | 1ull << 2 | 1ull << 9 | 1ull << 13 | 1ull << 17;
    game.landLod = ogc::gamebryo::LandLod::nested;
    game.landTextureRepeat = 256;  // two land points: 4 / fLandTextureTilingMult
    game.defaultLandTexture = "landscape\\dirtwasteland01.dds";
    game.openArchive = ogc::CreateFalloutBsaAssetSource;
    game.collision = ogc::ExtractFalloutModelCollision;
    game.blocks = ogc::DecodeFalloutNifBlockDirectory;
    return game;
}
