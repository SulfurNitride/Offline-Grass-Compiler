#pragma once

#include "ogc/gamebryo/CacheFormat.h"
#include "ogc/gamebryo/Game.h"

// Oblivion 1.2.0.416. The evidence is in docs/research/oblivion-grass.md.
inline ogc::gamebryo::Game Oblivion()
{
    ogc::gamebryo::Game game;
    game.program = "oblivion_grass_compiler";
    game.installed = ogc::InstalledOblivion();
    game.archives = "oblivion - ";
    game.extension = ".obgrass";
    game.magic = ogc::gamebryo::kOblivionMagic;
    game.rules.textureLayers = 8;
    game.rules.clampTextureLayers = true;
    game.rules.keepDensityWhenCapped = true;
    game.rules.normalOfFixedCorner = true;
    game.rules.fitToSlope = true;
    game.rules.waterOnlyOverLand = true;
    game.rules.landOfParent = true;
    game.landLod = ogc::gamebryo::LandLod::one;
    game.textureThreshold = 0.3f;
    // Static, animated static, trees, terrain, ground, stairs. Not: clutter and
    // props that move, fences (3, transparent), triggers, water.
    game.collisionLayers =
        1ull << 1 | 1ull << 2 | 1ull << 9 | 1ull << 13 | 1ull << 17 | 1ull << 19;
    game.plugins = ogc::PluginFormat::tes4;
    game.openArchive = ogc::CreateOblivionBsaAssetSource;
    game.collision = ogc::ExtractOblivionModelCollision;
    game.blocks = ogc::DecodeOblivionNifBlockDirectory;
    return game;
}
