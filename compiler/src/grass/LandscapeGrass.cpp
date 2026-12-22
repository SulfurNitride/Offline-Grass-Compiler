#include "ogc/grass/LandscapeGrass.h"

#include "ogc/grass/GrassPlacement.h"

#include <algorithm>
#include <string>

namespace ogc
{
    DecodeResult<EffectiveLandscapeTextureLayout>
        BuildEffectiveLandscapeTextureLayout(const LandscapeRecord& landscape)
    {
        DecodeResult<EffectiveLandscapeTextureLayout> result{};
        for (const auto& layer : landscape.layers) {
            if (layer.quadrant >= kLandscapeQuadrantCount) {
                result.error = "LAND texture quadrant lies outside 0..3";
                return result;
            }
            if (!layer.alphaLayer) {
                auto& destination = result.value.baseTextures[layer.quadrant];
                result.value.overwrittenBaseLayers += destination.has_value();
                destination = layer;
                continue;
            }
            if (layer.layerNumber >= kLandscapeAlphaLayerCount) {
                result.error = "LAND alpha layer lies outside 0..5";
                return result;
            }
            auto& destination = result.value.alphaTextures[layer.quadrant]
                [layer.layerNumber];
            result.value.overwrittenAlphaLayers += destination.has_value();
            destination = layer;
        }
        return result;
    }

    DecodeResult<LandscapeGrassLinkSelection>
        SelectLandscapeGrassLinksForAnchor(
            const EffectiveLandscapeGrassLinks& layout,
            std::span<const std::uint8_t> alphaPlane,
            std::uint8_t quadrant,
            std::uint16_t centerPosition,
            std::int32_t maxGrassTypesPerTexture)
    {
        DecodeResult<LandscapeGrassLinkSelection> result{};
        if (alphaPlane.size() != kLandscapeAlphaPlaneSize) {
            result.error = "LAND alpha plane has the wrong size";
            return result;
        }
        if (quadrant >= kLandscapeQuadrantCount) {
            result.error = "LAND texture quadrant lies outside 0..3";
            return result;
        }

        auto append = [&]
            (const ResolvedGrassLinks& source,
             std::optional<std::uint8_t> alphaSlot) {
            ++result.value.activeTextureSlots;
            std::size_t localCount = 0;
            for (std::size_t position = 0; position < source.size(); ++position) {
                const auto remaining = source.size() - position;
                if (result.value.parameters.size() >=
                    kMaximumGrassParamsPerAnchor) {
                    result.value.totalCappedLinks += remaining;
                    break;
                }
                if (maxGrassTypesPerTexture < 0 ||
                    localCount > static_cast<std::size_t>(
                        maxGrassTypesPerTexture)) {
                    result.value.perTextureCappedLinks += remaining;
                    break;
                }
                result.value.parameters.push_back(LandscapeGrassParamLink{
                    source[position],
                    alphaSlot,
                    position,
                });
                ++localCount;
            }
        };

        if (const auto& base = layout.baseTextures[quadrant]) {
            append(*base, std::nullopt);
        }
        for (std::size_t slot = 0; slot < kLandscapeAlphaLayerCount; ++slot) {
            const auto& alpha = layout.alphaTextures[quadrant][slot];
            if (!alpha) {
                continue;
            }
            const auto coverage = SampleLandscapeAlphaGrid(
                alphaPlane,
                quadrant,
                centerPosition,
                static_cast<std::uint16_t>(slot));
            if (!coverage) {
                result.error = "LAND grass anchor cannot sample a 3x3 alpha grid";
                return result;
            }
            const bool active = std::ranges::any_of(
                *coverage,
                [](std::uint8_t value) {
                    return value > kMinimumAlphaLayerCoverage;
                });
            if (!active) {
                ++result.value.inactiveAlphaTextureSlots;
                result.value.inactiveAlphaLinks += alpha->size();
                continue;
            }
            append(*alpha, static_cast<std::uint8_t>(slot));
        }
        return result;
    }
}
