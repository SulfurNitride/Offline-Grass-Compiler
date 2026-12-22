#pragma once

#include "ogc/records/LandscapeRecords.h"
#include "ogc/records/LoadOrder.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ogc
{
    inline constexpr std::int32_t kDefaultMaxGrassTypesPerTexture = 2;
    inline constexpr std::size_t kMaximumGrassParamsPerAnchor = 16;

    struct EffectiveLandscapeTextureLayout
    {
        std::array<std::optional<LandscapeLayer>, kLandscapeQuadrantCount>
            baseTextures;
        std::array<
            std::array<
                std::optional<LandscapeLayer>,
                kLandscapeAlphaLayerCount>,
            kLandscapeQuadrantCount> alphaTextures;
        std::size_t overwrittenBaseLayers{};
        std::size_t overwrittenAlphaLayers{};
    };

    using ResolvedGrassLinks = std::vector<FormKey>;

    struct EffectiveLandscapeGrassLinks
    {
        std::array<
            std::optional<ResolvedGrassLinks>,
            kLandscapeQuadrantCount> baseTextures;
        std::array<
            std::array<
                std::optional<ResolvedGrassLinks>,
                kLandscapeAlphaLayerCount>,
            kLandscapeQuadrantCount> alphaTextures;
    };

    struct LandscapeGrassParamLink
    {
        FormKey grass;
        std::optional<std::uint8_t> alphaSlot;
        std::size_t sourceLinkOrdinal{};

        [[nodiscard]] bool operator==(
            const LandscapeGrassParamLink&) const = default;
    };

    struct LandscapeGrassLinkSelection
    {
        std::vector<LandscapeGrassParamLink> parameters;
        std::size_t activeTextureSlots{};
        std::size_t inactiveAlphaTextureSlots{};
        std::size_t inactiveAlphaLinks{};
        std::size_t perTextureCappedLinks{};
        std::size_t totalCappedLinks{};
    };

    [[nodiscard]] DecodeResult<EffectiveLandscapeTextureLayout>
        BuildEffectiveLandscapeTextureLayout(const LandscapeRecord& landscape);

    [[nodiscard]] DecodeResult<LandscapeGrassLinkSelection>
        SelectLandscapeGrassLinksForAnchor(
            const EffectiveLandscapeGrassLinks& layout,
            std::span<const std::uint8_t> alphaPlane,
            std::uint8_t quadrant,
            std::uint16_t centerPosition,
            std::int32_t maxGrassTypesPerTexture =
                kDefaultMaxGrassTypesPerTexture);
}
