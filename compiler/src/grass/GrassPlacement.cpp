#include "ogc/grass/GrassPlacement.h"

#include "ogc/records/LandscapeRecords.h"
#include "ogc/grass/Half.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>

namespace ogc
{
    namespace
    {
        constexpr float kSlopeTableStep = 0.012271846644580364F;
        constexpr float kHalfPi = 1.5707963705062866F;
        constexpr float kSmallAngleLimit = 0.0001220703125F;
        constexpr float kHalf = 0.5F;
        constexpr float kInversePi = 0.31830987334251404F;
        constexpr float kPiHead = 3.140625F;
        constexpr float kPiMiddle = 0.00096750259399414062F;
        constexpr float kPiLow = 1.5099067240953445E-7F;
        constexpr float kPiTail = 5.1266881365141792E-12F;
        constexpr float kSinCoefficient0 = -0.16666658222675323F;
        constexpr float kSinCoefficient1 = 0.0083330748602747917F;
        constexpr float kSinCoefficient2 = -0.0001981069945031777F;
        constexpr float kSinCoefficient3 = 2.6079999315697933E-6F;
        constexpr float kGrassLightingRed = 0.31F;
        constexpr float kGrassLightingGreen = 0.37F;
        constexpr float kGrassLightingBlue = 0.32F;
        constexpr float kGrassLightingClamp = 0.99F;
        constexpr float kGrassLightingDrawScale = 0x1p-33F;
        constexpr float kGrassRotationDrawScale = 0x1p-31F;
        constexpr float kGrassBasisLengthEpsilon = 1.0E-6F;

        float SkyrimSinePolynomial(float value) noexcept
        {
            const auto quadrant = static_cast<std::int32_t>(
                std::nearbyint(value * kInversePi));
            const float quadrantFloat = static_cast<float>(quadrant);
            float reduced = value - kPiHead * quadrantFloat;
            reduced -= kPiMiddle * quadrantFloat;
            reduced -= kPiLow * quadrantFloat;
            const float finalReduced =
                reduced - kPiTail * quadrantFloat;
            const float square = reduced * reduced;

            float polynomial = kSinCoefficient3 * square;
            polynomial += kSinCoefficient2;
            polynomial *= square;
            polynomial += kSinCoefficient1;
            polynomial *= square;
            polynomial += kSinCoefficient0;
            polynomial *= square;
            polynomial *= finalReduced;
            polynomial += finalReduced;
            return (quadrant & 1) != 0 ? -polynomial : polynomial;
        }

        float SkyrimSlopeCosine(float angle) noexcept
        {
            const float absoluteAngle = std::fabs(angle);
            if (absoluteAngle < kSmallAngleLimit) {
                float correction = absoluteAngle * absoluteAngle;
                correction *= kHalf;
                return 1.0F - correction;
            }
            float sineArgument = absoluteAngle + kHalfPi;
            return SkyrimSinePolynomial(sineArgument);
        }

        void ApplyMeanGate(
            GrassDensityGrid& density,
            float threshold) noexcept
        {
            float sum = 0.0F;
            for (const float value : density) {
                sum += value;
            }
            if (sum * kGrassDensityMeanScale < threshold) {
                density.fill(0.0F);
            }
        }
    }

    GrassCandidateGrid BuildGrassCandidateGrid(
        std::uint32_t halfExtent,
        float positionRange,
        std::int32_t minGrassSize) noexcept
    {
        if (halfExtent == 0 || !std::isfinite(positionRange) ||
            positionRange <= 0.0F || minGrassSize <= 0) {
            return {};
        }

        float fullWidth = static_cast<float>(halfExtent);
        fullWidth += fullWidth;
        const float formDimensionValue = fullWidth / positionRange;
        const float settingDimensionValue =
            fullWidth / static_cast<float>(minGrassSize);
        constexpr double kExclusiveUint32Upper =
            static_cast<double>((std::numeric_limits<std::uint32_t>::max)()) +
            1.0;
        const auto hasRepresentableDimension = [](float value) noexcept {
            return std::isfinite(value) && value >= 0.0F &&
                static_cast<double>(value) < kExclusiveUint32Upper;
        };
        if (!hasRepresentableDimension(formDimensionValue) ||
            !hasRepresentableDimension(settingDimensionValue)) {
            return {};
        }
        const auto formDimension =
            static_cast<std::uint32_t>(formDimensionValue);
        const auto settingDimension =
            static_cast<std::uint32_t>(settingDimensionValue);
        const auto dimension = (std::min)(formDimension, settingDimension);
        if (dimension == 0) {
            return {};
        }

        const float inverseDimension =
            1.0F / static_cast<float>(dimension);
        const float halfCellWidth =
            fullWidth * inverseDimension * 0.5F;
        return GrassCandidateGrid{
            dimension,
            halfCellWidth,
            halfCellWidth + halfCellWidth,
        };
    }

    std::int32_t ComputeGrassBlockCell(std::int32_t coordinate) noexcept
    {
        return (coordinate / kGrassBlockCellSide) * kGrassBlockCellSide;
    }

    std::array<float, 2> ComputeGrassBlockOrigin(
        const std::array<std::int32_t, 2>& cellCoordinates) noexcept
    {
        return {
            static_cast<float>(ComputeGrassBlockCell(cellCoordinates[0])) *
                kWorldUnitsPerCell,
            static_cast<float>(ComputeGrassBlockCell(cellCoordinates[1])) *
                kWorldUnitsPerCell,
        };
    }

    std::array<float, 2> RebaseGrassCandidate(
        const std::array<float, 2>& worldPosition,
        const std::array<float, 2>& blockOrigin) noexcept
    {
        return {
            worldPosition[0] - blockOrigin[0],
            worldPosition[1] - blockOrigin[1],
        };
    }

    std::optional<std::vector<GrassPatchAnchor>> BuildGrassPatchAnchors(
        const std::array<std::int32_t, 2>& cellCoordinates,
        std::uint32_t vertexInset,
        std::uint32_t halfExtent)
    {
        constexpr std::uint32_t kQuadrantInteriorSide = 16;
        if (vertexInset == 0 || vertexInset >= kQuadrantInteriorSide) {
            return std::nullopt;
        }

        const auto step = vertexInset * 2;
        std::vector<GrassPatchAnchor> anchors;
        anchors.reserve(kLandscapeQuadrantCount * 64);
        for (std::uint8_t quadrant = 0;
             quadrant < kLandscapeQuadrantCount;
             ++quadrant) {
            for (std::uint32_t column = vertexInset;
                 column < kQuadrantInteriorSide;
                 column += step) {
                for (std::uint32_t row = vertexInset;
                     row < kQuadrantInteriorSide;
                     row += step) {
                    const auto position = static_cast<std::uint16_t>(
                        row * kLandscapeAlphaSide + column);
                    const auto vertex =
                        ComputeLandscapeAlphaVertexWorldPosition(
                            cellCoordinates,
                            quadrant,
                            position);
                    if (!vertex) {
                        return std::nullopt;
                    }
                    anchors.push_back(GrassPatchAnchor{
                        quadrant,
                        position,
                        {
                            (*vertex)[0] - static_cast<float>(halfExtent),
                            (*vertex)[1] - static_cast<float>(halfExtent),
                        },
                    });
                }
            }
        }
        return anchors;
    }

    float ComputeDefaultTextureCoverage(
        const AlphaLayerBytes& alphaLayers) noexcept
    {
        float sum = 0.0F;
        for (const auto alpha : alphaLayers) {
            sum += static_cast<float>(alpha);
        }
        return 1.0F - sum * kTextureByteScale;
    }

    std::optional<ByteTextureGrid> SampleLandscapeAlphaGrid(
        std::span<const std::uint8_t> alphaPlane,
        std::uint8_t quadrant,
        std::uint16_t centerPosition,
        std::uint16_t layerNumber) noexcept
    {
        if (alphaPlane.size() != kLandscapeAlphaPlaneSize ||
            quadrant >= kLandscapeQuadrantCount ||
            centerPosition >= kLandscapeAlphaCount ||
            layerNumber >= kLandscapeAlphaLayerCount) {
            return std::nullopt;
        }
        const auto centerColumn = centerPosition % kLandscapeAlphaSide;
        const auto centerRow = centerPosition / kLandscapeAlphaSide;
        if (centerColumn == 0 || centerColumn + 1 >= kLandscapeAlphaSide ||
            centerRow == 0 || centerRow + 1 >= kLandscapeAlphaSide) {
            return std::nullopt;
        }

        ByteTextureGrid result{};
        std::size_t output = 0;
        for (std::uint16_t row = centerRow - 1; row <= centerRow + 1; ++row) {
            for (std::uint16_t column = centerColumn - 1;
                 column <= centerColumn + 1;
                 ++column) {
                const auto position = static_cast<std::size_t>(
                    row * kLandscapeAlphaSide + column);
                const auto offset =
                    static_cast<std::size_t>(quadrant) *
                        kLandscapeAlphaCount * kLandscapeAlphaLayerCount +
                    position * kLandscapeAlphaLayerCount + layerNumber;
                result[output++] = alphaPlane[offset];
            }
        }
        return result;
    }

    std::optional<NormalizedTextureGrid> SampleLandscapeBaseGrid(
        std::span<const std::uint8_t> alphaPlane,
        std::uint8_t quadrant,
        std::uint16_t centerPosition) noexcept
    {
        if (alphaPlane.size() != kLandscapeAlphaPlaneSize ||
            quadrant >= kLandscapeQuadrantCount ||
            centerPosition >= kLandscapeAlphaCount) {
            return std::nullopt;
        }
        const auto centerColumn = centerPosition % kLandscapeAlphaSide;
        const auto centerRow = centerPosition / kLandscapeAlphaSide;
        if (centerColumn == 0 || centerColumn + 1 >= kLandscapeAlphaSide ||
            centerRow == 0 || centerRow + 1 >= kLandscapeAlphaSide) {
            return std::nullopt;
        }

        NormalizedTextureGrid result{};
        std::size_t output = 0;
        for (std::uint16_t row = centerRow - 1; row <= centerRow + 1; ++row) {
            for (std::uint16_t column = centerColumn - 1;
                 column <= centerColumn + 1;
                 ++column) {
                const auto position = static_cast<std::size_t>(
                    row * kLandscapeAlphaSide + column);
                const auto offset =
                    static_cast<std::size_t>(quadrant) *
                        kLandscapeAlphaCount * kLandscapeAlphaLayerCount +
                    position * kLandscapeAlphaLayerCount;
                AlphaLayerBytes layers{};
                std::copy_n(alphaPlane.begin() + offset, layers.size(), layers.begin());
                result[output++] = ComputeDefaultTextureCoverage(layers);
            }
        }
        return result;
    }

    float NormalizeGrassTextureThreshold(float threshold) noexcept
    {
        if (std::isnan(threshold)) {
            return 0.0F;
        }
        threshold = (std::max)(threshold, 0.0F);
        return threshold > 1.0F ? kMaximumGrassTextureThreshold : threshold;
    }

    GrassDensityGrid BuildGrassDensityGrid(
        const NormalizedTextureGrid& textureCoverage,
        std::uint8_t grassDensity,
        float textureThreshold) noexcept
    {
        const float threshold = NormalizeGrassTextureThreshold(textureThreshold);
        const float activeDensity =
            static_cast<float>(grassDensity) * kGrassDensityScale;
        GrassDensityGrid result{};
        for (std::size_t index = 0; index < result.size(); ++index) {
            result[index] = textureCoverage[index] > threshold ?
                activeDensity : 0.0F;
        }
        ApplyMeanGate(result, threshold);
        return result;
    }

    GrassDensityGrid BuildGrassDensityGrid(
        const ByteTextureGrid& textureCoverage,
        std::uint8_t grassDensity,
        float textureThreshold) noexcept
    {
        if (std::ranges::none_of(textureCoverage, [](std::uint8_t coverage) {
                return coverage > kMinimumAlphaLayerCoverage;
            })) {
            return {};
        }

        const float threshold = NormalizeGrassTextureThreshold(textureThreshold);
        const auto byteThreshold = static_cast<std::uint8_t>(
            threshold * 255.0F);
        const float activeDensity =
            static_cast<float>(grassDensity) * kGrassDensityScale;
        GrassDensityGrid result{};
        for (std::size_t index = 0; index < result.size(); ++index) {
            result[index] = textureCoverage[index] > byteThreshold ?
                activeDensity : 0.0F;
        }
        ApplyMeanGate(result, threshold);
        return result;
    }

    float SampleGrassDensity(
        const GrassDensityGrid& density,
        float gridX,
        float gridY) noexcept
    {
        gridX = std::clamp(gridX, 0.0F, 2.0F);
        gridY = std::clamp(gridY, 0.0F, 2.0F);
        const auto x0 = static_cast<std::size_t>(std::floor(gridX));
        const auto y0 = static_cast<std::size_t>(std::floor(gridY));
        const auto x1 = (std::min)(x0 + 1, kGrassDensitySide - 1);
        const auto y1 = (std::min)(y0 + 1, kGrassDensitySide - 1);
        // 0x203A66-0x203B22: the engine weights each corner explicitly,
        // (1 - fx) * a + b * fx per row, then row0 * (1 - fy) + row1 * fy.
        // std::lerp rounds differently and flips borderline density draws.
        const float tx = gridX - static_cast<float>(x0);
        const float ty = gridY - static_cast<float>(y0);
        const float inverseX = 1.0F - tx;
        float firstRow = inverseX * density[y0 * kGrassDensitySide + x0];
        firstRow += density[y0 * kGrassDensitySide + x1] * tx;
        firstRow *= 1.0F - ty;
        float secondRow = inverseX * density[y1 * kGrassDensitySide + x0];
        secondRow += density[y1 * kGrassDensitySide + x1] * tx;
        secondRow *= ty;
        return firstRow + secondRow;
    }

    std::optional<GrassCandidate2D> EvaluateGrassCandidate2D(
        const GrassDensityGrid& density,
        const GrassCandidateGrid& grid,
        const std::array<float, 2>& patchBase,
        const std::array<float, 2>& blockOrigin,
        std::uint32_t column,
        std::uint32_t row,
        GrassRandom& random) noexcept
    {
        if (grid.dimension == 0 || column >= grid.dimension ||
            row >= grid.dimension || !std::isfinite(grid.cellWidth) ||
            grid.cellWidth <= 0.0F ||
            !std::ranges::all_of(patchBase, [](float value) {
                return std::isfinite(value);
            }) ||
            !std::ranges::all_of(blockOrigin, [](float value) {
                return std::isfinite(value);
            })) {
            return std::nullopt;
        }

        float normalizedStep = 2.0F / static_cast<float>(grid.dimension);
        const float sampleX =
            (static_cast<float>(column) + 0.5F) * normalizedStep;
        const float sampleY =
            (static_cast<float>(row) + 0.5F) * normalizedStep;
        const float sampledDensity = SampleGrassDensity(
            density,
            sampleX,
            sampleY);
        if (!std::isfinite(sampledDensity)) {
            return std::nullopt;
        }
        const auto threshold = static_cast<std::int32_t>(
            sampledDensity * kGrassDensityDrawScale);
        if (threshold == 0) {
            return std::nullopt;
        }
        const auto densityDraw = random.Draw(0x7FFFu);
        if (static_cast<std::int32_t>(densityDraw) >= threshold) {
            return std::nullopt;
        }

        GrassCandidate2D result{};
        result.column = column;
        result.row = row;
        result.density = sampledDensity;
        result.densityThreshold = threshold;
        result.densityDraw = densityDraw;
        for (std::size_t axis = 0; axis < 2; ++axis) {
            const auto index = axis == 0 ? column : row;
            const auto draw = random.Draw(0xFFFFFFFFu);
            result.positionDraws[axis] = draw;
            float jitter = static_cast<float>(draw);
            jitter *= kGrassUnsignedDrawScale;
            jitter -= 0.5F;
            jitter *= grid.cellWidth;
            // 0x203A46-0x203AB9: the sample centre is (index + 0.5) as an
            // accumulated float. X multiplies it by (h + h). Y multiplies by h
            // and then doubles. The patch base is added before the jitter.
            const float centre = static_cast<float>(index) + 0.5F;
            float packed{};
            if (axis == 0) {
                packed = grid.halfCellWidth + grid.halfCellWidth;
                packed *= centre;
            } else {
                packed = centre * grid.halfCellWidth;
                packed += packed;
            }
            packed += patchBase[axis];
            packed += jitter;
            packed -= blockOrigin[axis];
            packed = DecodeBinary16(EncodeBinary16(packed));
            result.packedPosition[axis] = packed;
            result.worldPosition[axis] = packed + blockOrigin[axis];
        }
        return result;
    }

    void BeginGrassEngineParameter(
        GrassEngineLoopState& state,
        const GrassCandidateGrid& grid,
        const std::array<float, 2>& blockOrigin) noexcept
    {
        state = {};
        state.halfCellWidth = grid.halfCellWidth;
        state.blockCellX = blockOrigin[0] / kWorldUnitsPerCell;
        state.blockOriginY = blockOrigin[1];
        state.dimension = grid.dimension;
        state.step = 2.0F / static_cast<float>(grid.dimension);
        state.xmm8 = state.blockCellX;
        state.xmm11 = state.halfCellWidth;
    }

    void BeginGrassEngineColumn(
        GrassEngineLoopState& state,
        std::uint32_t column) noexcept
    {
        // 0x140203A46-0x140203A8E. xmm11 is not reloaded here.
        const float centre = static_cast<float>(column) + 0.5F;
        state.columnCorrupted = state.stale;
        state.columnRows = state.ngioRowCounterCarry
            ? (std::min)(state.dimension, 1u)
            : state.dimension;
        state.columnCentreTerm = (state.xmm11 + state.xmm11) * centre;
        const float gridX = state.step * centre;
        const auto x0 = static_cast<std::int32_t>(gridX);
        state.densityColumn = static_cast<std::uint32_t>(x0);
        state.tx = gridX - static_cast<float>(x0);
        state.inverseTx = 1.0F - state.tx;
        state.xmm7 = state.inverseTx;
    }

    std::optional<GrassCandidate2D> EvaluateGrassEngineCandidate(
        GrassEngineLoopState& state,
        const GrassDensityGrid& density,
        const std::array<float, 2>& patchBase,
        std::uint32_t row,
        GrassRandom& random) noexcept
    {
        // Every path but NGIO's reject clears edx before the row advance.
        state.ngioRowCounterCarry = false;
        // 0x140203AA0-0x140203B51: density sample with xmm7 as the
        // first-column weight.
        const float centreY = static_cast<float>(row) + 0.5F;
        const float xCentre = state.columnCentreTerm + patchBase[0];
        float yCentre = centreY * state.xmm11;
        yCentre += yCentre;
        yCentre += patchBase[1];
        const float gridY = state.step * centreY;
        const auto y0 = static_cast<std::int32_t>(gridY);
        const float ty = gridY - static_cast<float>(y0);
        const std::size_t index = state.densityColumn +
            static_cast<std::size_t>(y0) * kGrassDensitySide;
        if (index + 4 >= density.size()) {
            return std::nullopt;
        }
        float firstRow = state.xmm7 * density[index];
        firstRow += density[index + 1] * state.tx;
        firstRow *= 1.0F - ty;
        float secondRow = state.xmm7 * density[index + kGrassDensitySide];
        secondRow += density[index + kGrassDensitySide + 1] * state.tx;
        secondRow *= ty;
        const float scaled = (firstRow + secondRow) * kGrassDensityDrawScale;
        // cvttss2si rdi, then the low 32 bits.
        std::int64_t truncated = (std::numeric_limits<std::int64_t>::min)();
        if (std::isfinite(scaled) && scaled > -9.2233720368547758e18F &&
            scaled < 9.2233720368547758e18F) {
            truncated = static_cast<std::int64_t>(scaled);
        }
        const auto threshold = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(
                static_cast<std::uint64_t>(truncated)));
        if (threshold == 0) {
            return std::nullopt;
        }
        const auto densityDraw = random.Draw(0x7FFFu);
        if (static_cast<std::int32_t>(densityDraw) >= threshold) {
            return std::nullopt;
        }

        // 0x140203B57-0x140203C16.
        GrassCandidate2D result{};
        result.column = 0;
        result.row = row;
        result.density = firstRow + secondRow;
        result.densityThreshold = threshold;
        result.densityDraw = densityDraw;
        const auto drawX = random.Draw(0xFFFFFFFFu);
        const auto drawY = random.Draw(0xFFFFFFFFu);
        result.positionDraws = { drawX, drawY };
        const auto unit = [](std::uint32_t draw) {
            float value = static_cast<float>(draw) * kGrassUnsignedDrawScale;
            value -= 0.5F;
            return value + value;
        };
        const float blockOriginX = state.xmm8 * kWorldUnitsPerCell;
        float packedX = unit(drawX) * state.xmm11;
        packedX += xCentre;
        packedX -= blockOriginX;
        float packedY = unit(drawY) * state.xmm11;
        packedY += yCentre;
        packedY -= state.blockOriginY;
        packedX = DecodeBinary16(EncodeBinary16(packedX));
        packedY = DecodeBinary16(EncodeBinary16(packedY));
        result.packedPosition = { packedX, packedY };
        result.worldPosition = {
            blockOriginX + packedX,
            packedY + state.blockOriginY,
        };
        state.xmm8 = result.worldPosition[0];
        state.xmm11 = packedY;
        return result;
    }

    void RestoreGrassEngineRegisters(GrassEngineLoopState& state) noexcept
    {
        state.xmm7 = state.inverseTx;
        state.xmm8 = state.blockCellX;
        state.xmm11 = state.halfCellWidth;
        state.stale = false;
    }

    void LeaveGrassEngineRegistersAfterNgioReject(
        GrassEngineLoopState& state,
        const GrassCandidate2D& candidate,
        float height) noexcept
    {
        state.xmm7 = height;
        state.xmm8 = candidate.worldPosition[0];
        state.xmm11 = candidate.packedPosition[1];
        state.stale = true;
        state.ngioRowCounterCarry = true;
    }

    GrassSlopeTable BuildGrassSlopeTable() noexcept
    {
        GrassSlopeTable result{};
        float angle = 0.0F;
        for (float& value : result) {
            value = SkyrimSlopeCosine(angle);
            angle += kSlopeTableStep;
        }
        return result;
    }

    float LookupGrassSlopeCosine(
        const GrassSlopeTable& table,
        std::int32_t slopeDegrees) noexcept
    {
        const float scaled =
            static_cast<float>(slopeDegrees) * kGrassSlopeIndexScale;
        const auto index = static_cast<std::uint32_t>(
            static_cast<std::int32_t>(scaled)) &
            static_cast<std::uint32_t>(kGrassSlopeTableSize - 1);
        return table[index];
    }

    bool EvaluateGrassSlopeConstraint(
        float normalZ,
        float minimumSlopeCosine,
        float maximumSlopeCosine) noexcept
    {
        return normalZ >= minimumSlopeCosine &&
               normalZ <= maximumSlopeCosine;
    }

    bool EvaluateGrassRuntimeHeightConstraint(
        GrassRuntimeHeightMode mode,
        float surfaceZ,
        float waterLevel,
        float distance) noexcept
    {
        const float lower = waterLevel - distance;
        const float upper = waterLevel + distance;
        switch (mode) {
        case GrassRuntimeHeightMode::aboveOnlyAtLeast:
            return surfaceZ >= lower;
        case GrassRuntimeHeightMode::aboveOnlyAtMost:
            return surfaceZ >= waterLevel && surfaceZ <= upper;
        case GrassRuntimeHeightMode::belowOnlyAtLeast:
            return surfaceZ <= lower;
        case GrassRuntimeHeightMode::belowOnlyAtMost:
            return surfaceZ >= lower && surfaceZ <= waterLevel;
        case GrassRuntimeHeightMode::bothAtLeast:
            return surfaceZ <= lower || surfaceZ >= upper;
        case GrassRuntimeHeightMode::bothAtMost:
            return surfaceZ >= lower && surfaceZ <= upper;
        case GrassRuntimeHeightMode::bothAtMostAbove:
        case GrassRuntimeHeightMode::bothAtMostBelow:
            return true;
        }
        return false;
    }

    float ComputeGrassInstanceLighting(
        const std::array<float, 3>& color,
        float colorRange,
        std::uint32_t draw) noexcept
    {
        float lighting = color[0] * kGrassLightingRed;
        lighting += color[1] * kGrassLightingGreen;
        lighting += color[2] * kGrassLightingBlue;

        float factor = static_cast<float>(static_cast<std::uint64_t>(draw));
        factor *= kGrassLightingDrawScale;
        factor -= 0.25F;
        factor *= colorRange;
        factor += 1.0F - colorRange;
        lighting *= factor;
        if (lighting >= 1.0F) {
            return kGrassLightingClamp;
        }
        return (std::max)(lighting, 0.0F);
    }

    std::array<float, 9> ComputeGrassInstanceOrientation(
        const std::array<float, 3>& normal,
        bool fitToSlope,
        std::uint32_t draw) noexcept
    {
        float sine = static_cast<float>(static_cast<std::uint64_t>(draw));
        sine *= kGrassRotationDrawScale;
        sine -= 1.0F;
        const float sineSquare = sine * sine;
        const float cosine = std::sqrt(1.0F - sineSquare);
        if (!fitToSlope) {
            return {
                sine, -cosine, 0.0F,
                0.0F, cosine, sine,
                0.0F, 1.0F, 0.0F,
            };
        }

        const float absoluteX = std::fabs(normal[0]);
        const float absoluteY = std::fabs(normal[1]);
        const float absoluteZ = std::fabs(normal[2]);
        std::array<float, 3> firstBasis{};
        if (absoluteX <= absoluteY && absoluteX <= absoluteZ) {
            firstBasis = { 0.0F, -normal[2], normal[1] };
        } else if (absoluteY <= absoluteX && absoluteY <= absoluteZ) {
            firstBasis = { -normal[2], 0.0F, normal[0] };
        } else {
            firstBasis = { -normal[1], normal[0], 0.0F };
        }

        float lengthSquare = firstBasis[0] * firstBasis[0];
        lengthSquare += firstBasis[1] * firstBasis[1];
        lengthSquare += firstBasis[2] * firstBasis[2];
        const float length = std::sqrt(lengthSquare);
        if (length > kGrassBasisLengthEpsilon) {
            const float inverseLength = 1.0F / length;
            firstBasis[0] *= inverseLength;
            firstBasis[1] *= inverseLength;
            firstBasis[2] *= inverseLength;
        } else {
            firstBasis = {};
        }

        const std::array<float, 3> secondBasis{
            normal[2] * firstBasis[1] - normal[1] * firstBasis[2],
            normal[0] * firstBasis[2] - normal[2] * firstBasis[0],
            normal[1] * firstBasis[0] - normal[0] * firstBasis[1],
        };
        std::array<float, 3> tangent1{};
        std::array<float, 3> tangent2{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            tangent1[axis] = cosine * firstBasis[axis];
            tangent1[axis] += sine * secondBasis[axis];
            tangent2[axis] = sine * firstBasis[axis];
            tangent2[axis] -= cosine * secondBasis[axis];
        }
        return {
            tangent1[0], tangent2[0], normal[0],
            tangent2[2], tangent1[1], tangent2[1],
            normal[1], normal[2], tangent1[2],
        };
    }

    float ComputeGrassInstanceHeightVariation(
        float heightRange,
        std::uint32_t draw) noexcept
    {
        float variation = static_cast<float>(static_cast<std::uint64_t>(draw));
        variation *= kGrassRotationDrawScale;
        variation -= 1.0F;
        variation *= heightRange;
        return variation;
    }

    GrassAcceptedInstanceTail BuildGrassAcceptedInstanceTail(
        const std::array<float, 3>& color,
        const std::array<float, 3>& normal,
        float colorRange,
        float heightRange,
        bool fitToSlope,
        GrassRandom& random) noexcept
    {
        GrassAcceptedInstanceTail result;
        result.lightingDraw = random.Draw(0xFFFFFFFFu);
        result.lighting = ComputeGrassInstanceLighting(
            color, colorRange, result.lightingDraw);
        result.rotationDraw = random.Draw(0xFFFFFFFFu);
        result.orientation = ComputeGrassInstanceOrientation(
            normal, fitToSlope, result.rotationDraw);
        result.heightDraw = random.Draw(0xFFFFFFFFu);
        result.heightVariation = ComputeGrassInstanceHeightVariation(
            heightRange, result.heightDraw);
        return result;
    }

    PackedInstance BuildGrassPackedInstance(
        const GrassCandidate2D& candidate,
        float surfaceZ,
        const std::array<float, 3>& color,
        const std::array<float, 3>& normal,
        float colorRange,
        float heightRange,
        bool fitToSlope,
        GrassRandom& random) noexcept
    {
        const auto tail = BuildGrassAcceptedInstanceTail(
            color,
            normal,
            colorRange,
            heightRange,
            fitToSlope,
            random);
        return EncodeInstance(DecodedInstance{
            {
                candidate.packedPosition[0],
                candidate.packedPosition[1],
                surfaceZ,
            },
            tail.lighting,
            tail.orientation,
            tail.heightVariation,
            {},
        });
    }
}
