// What the shared loader has to know about Fallout 4.
#pragma once

#include "ogc/gamebryo/Game.h"
#include "ogc/gamebryo/World.h"
#include "ogc/records/WorldspaceRecords.h"

namespace ogc::fallout4
{
    [[nodiscard]] inline gamebryo::Game Fallout4()
    {
        gamebryo::Game game;
        game.program = "fo4_grass_compiler";
        game.extension = ".gid";
        game.textureThreshold = 0.005F;
        game.rules.keepLandRecord = true;
        game.rules.textureLayers = gamebryo::kLayers;
        game.defaultLandTexture = "landscape\\ground\\commonwealthdefault01_d.dds";  // sDefaultLandDiffuseTexture
        game.landTextureRepeat = 4096.0f / 12;  // measured in tiles xLODGen made
        game.rules.settlements = true;
        game.rules.armorModelIsForm = true;
        game.rules.worldWaterFrom = kCellWaterDefaultThreshold;
        // Static, animated static, trees, terrain, ground. Not: clutter and props that
        // move, wire fences (3, transparent), triggers, water, stairs' ramps (31).
        game.collisionLayers = 1ull << 1 | 1ull << 2 | 1ull << 9 | 1ull << 13 | 1ull << 17;
        game.openArchive = CreateBa2AssetSource;
        game.collision = ExtractFallout4ModelCollision;
        game.blocks = DecodeFallout4NifBlockDirectory;
        return game;
    }
}
