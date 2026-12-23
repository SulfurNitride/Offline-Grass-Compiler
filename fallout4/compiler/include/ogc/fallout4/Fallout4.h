// What the shared loader has to know about Fallout 4.
#pragma once

#include "ogc/gamebryo/Game.h"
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
        game.rules.worldWaterFrom = kCellWaterDefaultThreshold;
        return game;
    }
}
