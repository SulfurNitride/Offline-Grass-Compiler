#include "ogc/fallout4/Cell.h"

#include "ogc/records/WorldspaceRecords.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace ogc::fallout4
{
    namespace
    {
        // Twelve blend layers, twice Skyrim's six; in each vertex of a quadrant.
        constexpr std::size_t kLayers = 12;
        constexpr std::size_t kMostTypes = 16;  // of one patch: 0x33A690 has room for these

        struct Quadrant
        {
            std::uint32_t base{};
            std::array<std::uint32_t, kLayers> textures{};
            std::array<std::array<std::uint8_t, kLayers>, kLandscapeAlphaCount> alpha{};
        };

        std::array<Quadrant, kLandscapeQuadrantCount> ReadLayers(const LandscapeRecord& land)
        {
            std::array<Quadrant, kLandscapeQuadrantCount> result{};
            for (const auto& layer : land.layers) {
                if (layer.quadrant >= result.size()) {
                    throw std::runtime_error("texture quadrant outside 0..3");
                }
                auto& quadrant = result[layer.quadrant];
                if (!layer.alphaLayer) {
                    quadrant.base = layer.textureFormId;
                    continue;
                }
                const auto slot = std::min<std::size_t>(layer.layerNumber, kLayers - 1);  // 0x4B7C1B
                quadrant.textures[slot] = layer.textureFormId;
                for (const auto& alpha : layer.alpha) {
                    if (alpha.position >= kLandscapeAlphaCount || !(alpha.opacity >= 0.0F && alpha.opacity <= 1.0F)) {
                        throw std::runtime_error("texture opacity out of range");
                    }
                    quadrant.alpha[alpha.position][slot] = static_cast<std::uint8_t>(alpha.opacity * 255.0F);
                }
            }
            return result;
        }

        // 0x4B3960
        float BaseCoverage(const std::array<std::uint8_t, kLayers>& alpha)
        {
            float sum = 0.0F;
            for (const auto value : alpha) {
                sum += static_cast<float>(value);
            }
            return 1.0F - sum * (1.0F / 255.0F);
        }
    }

    std::vector<CellPatch> PatchesOfCell(const gamebryo::World& world, gamebryo::CellCoordinates cell,
        const Settings& settings)
    {
        constexpr std::uint32_t kVertexInset = 1, kHalfExtent = 128;
        const auto& land = world.lands.at(cell);
        constexpr std::uint8_t kNoLandscape = 0x10;  // 0x4CB980
        if ((world.flags & (kNoLandscape | kWorldspaceNoGrass)) != 0) {
            return {};
        }
        const std::array<std::int32_t, 2> coordinates{ cell.second, cell.first };
        const auto layers = ReadLayers(*land.record);
        // A cell has water only when some of its land lies below it.
        const bool wet = *std::ranges::min_element(land.heights) < land.water;
        const float water = wet ? land.water : -std::numeric_limits<float>::max();

        std::vector<CellPatch> result;
        const auto anchors = BuildGrassPatchAnchors(coordinates, kVertexInset, kHalfExtent).value();
        for (const auto& anchor : anchors) {
            if ((land.hiddenQuadrants >> anchor.quadrant & 1) != 0) {
                continue;
            }
            const auto& quadrant = layers[anchor.quadrant];
            const auto around = [&](const auto& read) {
                std::array<std::invoke_result_t<decltype(read), std::size_t>, 9> values{};
                for (std::size_t i = 0; i < values.size(); ++i) {
                    values[i] = read(anchor.landscapePosition + (i / 3) * kLandscapeAlphaSide + i % 3 -
                        kLandscapeAlphaSide - 1);
                }
                return values;
            };
            std::size_t types = 0;
            // The types of one texture (0x4B9700). The list ends the same way as Skyrim's.
            const auto add = [&](std::uint32_t texture, const auto& coverage) {
                const auto list = world.textureGrasses.find(texture);
                if (list == world.textureGrasses.end()) {
                    return;
                }
                std::int32_t ofTexture = 0;
                for (const auto id : list->second) {
                    if (types >= kMostTypes || ofTexture > settings.grassesPerTexture) {
                        return;
                    }
                    const auto found = world.grasses.find(id);
                    if (found == world.grasses.end()) {
                        continue;
                    }
                    ++types;
                    ++ofTexture;
                    const auto& data = found->second.record.data;
                    CellPatch patch{ id, anchor.quadrant, {} };
                    auto& input = patch.input;
                    input.density = BuildGrassDensityGrid(coverage, data.density, settings.textureThreshold);
                    input.cell = coordinates;
                    input.corner = anchor.worldBase;
                    input.counter = static_cast<std::uint32_t>(coordinates[0]) * static_cast<std::uint32_t>(coordinates[1]);
                    input.positionRange = data.positionRange;
                    input.heightRange = data.heightRange;
                    input.colorRange = data.colorRange;
                    input.fitsToSlope = (data.flags & kGrassFitToSlope) != 0;
                    input.waterDistance = data.unitsFromWater;
                    input.waterState = data.waterState;
                    input.waterLevel = water;
                    input.minimumSlope = data.minimumSlopeDegrees;
                    input.maximumSlope = data.maximumSlopeDegrees;
                    input.minimumGrassSize = settings.minimumGrassSize;
                    result.push_back(patch);
                }
            };
            add(quadrant.base, around([&](std::size_t at) { return BaseCoverage(quadrant.alpha[at]); }));
            for (std::size_t slot = 0; slot < kLayers; ++slot) {
                const ByteTextureGrid coverage = around([&](std::size_t at) { return quadrant.alpha[at][slot]; });
                if (std::ranges::any_of(coverage, [](std::uint8_t value) { return value > kMinimumAlphaLayerCoverage; })) {
                    add(quadrant.textures[slot], coverage);
                }
            }
        }
        return result;
    }
}
