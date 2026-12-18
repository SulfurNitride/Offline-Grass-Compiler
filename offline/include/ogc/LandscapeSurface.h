#pragma once

#include "ogc/LandscapeRecords.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace ogc
{
    enum class PrimaryLandscapeSurfaceStatus
    {
        kReady,
        kInvalidPosition,
        kOutsideOwningLand,
        kNeighborLandscapeMissing,
        kMissingHeightData,
        kMissingNormalData,
    };

    struct LandscapeSurfaceCellView
    {
        std::array<std::int32_t, 2> coordinates{};
        const LandscapeRecord* landscape{};
    };

    struct PrimaryLandscapeSurface
    {
        LandscapeGrassDescriptor descriptor;
        float height{};
        std::array<float, 3> smoothNormal{};
        std::array<float, 3> faceNormal{};
        std::array<float, 4> color{};
        bool usedDefaultColor{};
        bool usedFaceNormalBranch{};
    };

    struct PrimaryLandscapeSurfaceResult
    {
        PrimaryLandscapeSurface value;
        PrimaryLandscapeSurfaceStatus status{
            PrimaryLandscapeSurfaceStatus::kInvalidPosition
        };
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == PrimaryLandscapeSurfaceStatus::kReady;
        }
    };

    struct LandscapeSurfaceNormalPair
    {
        LandscapeGrassDescriptor descriptor;
        std::array<float, 3> smoothNormal{};
        std::array<float, 3> faceNormal{};
        std::array<std::int32_t, 2> sourceCellCoordinates{};
        bool usedNeighbor{};
    };

    struct LandscapeSurfaceNormalResult
    {
        LandscapeSurfaceNormalPair value;
        PrimaryLandscapeSurfaceStatus status{
            PrimaryLandscapeSurfaceStatus::kInvalidPosition
        };
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == PrimaryLandscapeSurfaceStatus::kReady;
        }
    };

    [[nodiscard]] PrimaryLandscapeSurfaceResult
        ComposePrimaryLandscapeSurface(
            const LandscapeRecord& landscape,
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition);
    [[nodiscard]] PrimaryLandscapeSurfaceResult
        ComposePrimaryLandscapeSurface(
            const LandscapeRecord& landscape,
            const std::array<float, kLandscapeVertexCount>&
                reconstructedHeights,
            const std::array<std::int32_t, 2>& cellCoordinates,
            const std::array<float, 2>& worldPosition);
    [[nodiscard]] LandscapeSurfaceNormalResult ResolveFlags5LandscapeNormals(
        const LandscapeSurfaceCellView& owningCell,
        std::span<const LandscapeSurfaceCellView> neighboringCells,
        const std::array<float, 2>& worldPosition);
}
