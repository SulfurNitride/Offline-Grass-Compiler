#include "ogc/LandscapeSurface.h"

#include <bit>
#include <cstddef>
#include <cmath>
#include <utility>

namespace ogc
{
    namespace
    {
        PrimaryLandscapeSurfaceResult Failure(
            PrimaryLandscapeSurfaceStatus status,
            std::string error)
        {
            PrimaryLandscapeSurfaceResult result;
            result.status = status;
            result.error = std::move(error);
            return result;
        }

        std::array<float, 3> SampleSelectedNormal(
            const std::array<std::uint8_t, kLandscapeVertexCount * 3>& normals,
            std::size_t vertexIndex) noexcept
        {
            const auto offset = vertexIndex * 3;
            const float x = static_cast<float>(
                std::bit_cast<std::int8_t>(normals[offset])) *
                kLandscapeNormalScale;
            const float y = static_cast<float>(
                std::bit_cast<std::int8_t>(normals[offset + 1])) *
                kLandscapeNormalScale;
            const float z = static_cast<float>(
                std::bit_cast<std::int8_t>(normals[offset + 2])) *
                kLandscapeNormalScale;
            float squaredLength = x * x;
            squaredLength += y * y;
            squaredLength += z * z;
            if (squaredLength <= 0.0F) {
                return {};
            }
            const float inverseLength = 1.0F / std::sqrt(squaredLength);
            return {
                x * inverseLength,
                y * inverseLength,
                z * inverseLength,
            };
        }

        std::array<float, 4> SampleSelectedColor(
            const std::array<std::uint8_t, kLandscapeVertexCount * 3>& colors,
            std::size_t vertexIndex) noexcept
        {
            const auto offset = vertexIndex * 3;
            return {
                static_cast<float>(colors[offset]) * kLandscapeColorScale,
                static_cast<float>(colors[offset + 1]) * kLandscapeColorScale,
                static_cast<float>(colors[offset + 2]) * kLandscapeColorScale,
                1.0F,
            };
        }

        float ComposeTriangleHeight(
            const std::array<float, 3>& heights,
            const LandscapeGrassDescriptor& descriptor) noexcept
        {
            constexpr float kInverseSpacing = 1.0F / kLandscapeVertexSpacing;
            const float x = descriptor.triangleLocalPosition[0];
            const float y = descriptor.triangleLocalPosition[1];
            const float first = heights[0];
            const float second = heights[1];
            const float third = heights[2];

            if (!descriptor.oddSquare) {
                float thirdFromFirst = third - first;
                float firstFromSecond = first - second;
                thirdFromFirst *= kInverseSpacing;
                firstFromSecond *= kInverseSpacing;
                if (descriptor.alternateTriangle) {
                    firstFromSecond *= y;
                    thirdFromFirst *= x;
                } else {
                    firstFromSecond *= x;
                    thirdFromFirst *= y;
                }
                firstFromSecond += second;
                return firstFromSecond + thirdFromFirst;
            }

            if (!descriptor.alternateTriangle) {
                float secondFromFirst = second - first;
                float thirdFromFirst = third - first;
                secondFromFirst *= kInverseSpacing;
                thirdFromFirst *= kInverseSpacing;
                secondFromFirst *= x;
                thirdFromFirst *= y;
                secondFromFirst += first;
                return secondFromFirst + thirdFromFirst;
            }

            float firstFromSecond = first - second;
            float firstFromThird = first - third;
            firstFromSecond *= kLandscapeVertexSpacing - y;
            firstFromThird *= kLandscapeVertexSpacing - x;
            firstFromSecond += firstFromThird;
            firstFromSecond *= kInverseSpacing;
            return first - firstFromSecond;
        }
    }

    PrimaryLandscapeSurfaceResult ComposePrimaryLandscapeSurface(
        const LandscapeRecord& landscape,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition)
    {
        const auto reconstructedHeights =
            ReconstructLandscapeHeights(landscape);
        if (!reconstructedHeights) {
            return Failure(
                PrimaryLandscapeSurfaceStatus::kMissingHeightData,
                reconstructedHeights.error);
        }
        return ComposePrimaryLandscapeSurface(
            landscape,
            reconstructedHeights.value,
            cellCoordinates,
            worldPosition);
    }

    PrimaryLandscapeSurfaceResult ComposePrimaryLandscapeSurface(
        const LandscapeRecord& landscape,
        const std::array<float, kLandscapeVertexCount>& reconstructedHeights,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition)
    {
        if (!std::isfinite(worldPosition[0]) ||
            !std::isfinite(worldPosition[1])) {
            return Failure(
                PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                "primary LAND surface position must be finite");
        }

        const auto descriptor = BuildLandscapeGrassDescriptor(
            cellCoordinates,
            worldPosition);
        if (!descriptor) {
            return Failure(
                PrimaryLandscapeSurfaceStatus::kOutsideOwningLand,
                "position lies outside owning LAND");
        }

        if (!landscape.normals) {
            return Failure(
                PrimaryLandscapeSurfaceStatus::kMissingNormalData,
                "LAND record has no VNML data");
        }

        std::array<float, 3> triangleHeights{};
        for (std::size_t index = 0; index < triangleHeights.size(); ++index) {
            const auto vertexIndex = ResolveLandscapeVertexIndex(
                descriptor->quadrant,
                descriptor->trianglePositions[index]);
            if (!vertexIndex) {
                return Failure(
                    PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                    "primary LAND triangle vertex lies outside decoded grid");
            }
            triangleHeights[index] = reconstructedHeights[*vertexIndex];
        }

        const auto selectedVertexIndex = ResolveLandscapeVertexIndex(
            descriptor->quadrant,
            descriptor->selectedPosition);
        if (!selectedVertexIndex) {
            return Failure(
                PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                "primary LAND selected vertex lies outside decoded grid");
        }

        PrimaryLandscapeSurfaceResult result;
        result.status = PrimaryLandscapeSurfaceStatus::kReady;
        result.value.descriptor = *descriptor;
        result.value.height = ComposeTriangleHeight(
            triangleHeights,
            *descriptor);
        result.value.smoothNormal = SampleSelectedNormal(
            *landscape.normals,
            *selectedVertexIndex);
        result.value.faceNormal = result.value.smoothNormal;
        if (landscape.colors) {
            result.value.color = SampleSelectedColor(
                *landscape.colors,
                *selectedVertexIndex);
        } else {
            result.value.color = { 1.0F, 1.0F, 1.0F, 1.0F };
            result.value.usedDefaultColor = true;
        }
        return result;
    }

    LandscapeSurfaceNormalResult ResolveFlags5LandscapeNormals(
        const LandscapeSurfaceCellView& owningCell,
        std::span<const LandscapeSurfaceCellView> neighboringCells,
        const std::array<float, 2>& worldPosition)
    {
        LandscapeSurfaceNormalResult result;
        auto fail = [&result](PrimaryLandscapeSurfaceStatus status,
                        std::string error) {
            result.status = status;
            result.error = std::move(error);
            return result;
        };
        if (!std::isfinite(worldPosition[0]) ||
            !std::isfinite(worldPosition[1])) {
            return fail(
                PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                "flags-5 LAND normal position must be finite");
        }

        LandscapeSurfaceCellView selectedCell = owningCell;
        auto descriptor = BuildLandscapeGrassDescriptor(
            selectedCell.coordinates,
            worldPosition);
        if (!descriptor) {
            const auto targetCoordinates =
                ComputeExteriorCellCoordinates(worldPosition);
            if (!targetCoordinates) {
                return fail(
                    PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                    "neighbor LAND normal position is outside the finite cell domain");
            }
            selectedCell = {};
            for (const auto& neighbor : neighboringCells) {
                if (neighbor.coordinates == *targetCoordinates) {
                    selectedCell = neighbor;
                    break;
                }
            }
            if (!selectedCell.landscape) {
                return fail(
                    PrimaryLandscapeSurfaceStatus::kNeighborLandscapeMissing,
                    "selected neighboring cell has no decoded LAND record");
            }
            descriptor = BuildLandscapeGrassDescriptor(
                selectedCell.coordinates,
                worldPosition);
            if (!descriptor) {
                return fail(
                    PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                    "selected neighboring LAND does not own the position");
            }
            result.value.usedNeighbor = true;
        }
        if (!selectedCell.landscape) {
            return fail(
                PrimaryLandscapeSurfaceStatus::kNeighborLandscapeMissing,
                "owning cell has no decoded LAND record");
        }
        if (!selectedCell.landscape->normals) {
            return fail(
                PrimaryLandscapeSurfaceStatus::kMissingNormalData,
                "LAND record has no VNML data");
        }
        const auto selectedVertexIndex = ResolveLandscapeVertexIndex(
            descriptor->quadrant,
            descriptor->selectedPosition);
        if (!selectedVertexIndex) {
            return fail(
                PrimaryLandscapeSurfaceStatus::kInvalidPosition,
                "flags-5 LAND selected vertex lies outside decoded grid");
        }

        result.status = PrimaryLandscapeSurfaceStatus::kReady;
        result.value.descriptor = *descriptor;
        result.value.sourceCellCoordinates = selectedCell.coordinates;
        result.value.smoothNormal = SampleSelectedNormal(
            *selectedCell.landscape->normals,
            *selectedVertexIndex);
        result.value.faceNormal = result.value.smoothNormal;
        return result;
    }
}
