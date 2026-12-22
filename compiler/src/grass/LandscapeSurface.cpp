#include "ogc/grass/LandscapeSurface.h"

#include <bit>
#include <cstddef>
#include <cmath>
#include <optional>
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

        // ID 18772 (0x2AB450) picks the selected VNML only when two float
        // sums of the selected vertex's world X and Y compare equal
        // (0x2AB7DA-0x2AB7FF). Each sum also adds the dword left in the
        // caller's first shadow slot. ID 18754 stores the owning cell's
        // integer Y there (0x2A9409), so the engine adds those bits as a
        // float. Negative Y gives NaN, which ucomiss treats as equal, and
        // Y = 0 gives +0. Positive Y gives a positive denormal, which only
        // changes a sum that is exactly zero. The test therefore fails, and
        // the face-normal branch runs, exactly when the selected vertex lies
        // at world X = 0 in a cell with Y >= 1. World Y = 0 cannot fail
        // because there Y = 0 adds +0.
        bool SelectsFaceNormalBranch(
            const LandscapeGrassDescriptor& descriptor,
            const std::array<std::int32_t, 2>& cellCoordinates) noexcept
        {
            if (cellCoordinates[1] < 1) {
                return false;
            }
            const std::int64_t worldX =
                static_cast<std::int64_t>(cellCoordinates[0]) * 4096 +
                ((descriptor.quadrant & 1u) != 0u ? 2048 : 0) +
                static_cast<std::int64_t>(
                    descriptor.selectedPosition % kLandscapeAlphaSide) * 128;
            return worldX == 0;
        }

        // Face normal from 0x2ABD32-0x2ABED8: a = p0 - p1 and b = p0 - p2 over
        // the three triangle vertices. The cross-product order depends on
        // whether oddSquare equals alternateTriangle (descriptor bytes +0x4C
        // and +0x4D). The result is normalized by one reciprocal; a length at
        // or below 1e-6 gives zero.
        std::array<float, 3> ComposeTriangleFaceNormal(
            const std::array<float, 3>& heights,
            const LandscapeGrassDescriptor& descriptor) noexcept
        {
            std::array<float, 3> x{};
            std::array<float, 3> y{};
            for (std::size_t index = 0; index < 3; ++index) {
                const auto position = descriptor.trianglePositions[index];
                x[index] = static_cast<float>(
                    (position % kLandscapeAlphaSide) * 128u);
                y[index] = static_cast<float>(
                    (position / kLandscapeAlphaSide) * 128u);
            }
            const float ax = x[0] - x[1];
            const float ay = y[0] - y[1];
            const float az = heights[0] - heights[1];
            const float bx = x[0] - x[2];
            const float by = y[0] - y[2];
            const float bz = heights[0] - heights[2];
            float nx{};
            float ny{};
            float nz{};
            if (descriptor.oddSquare == descriptor.alternateTriangle) {
                nx = by * az - bz * ay;
                ny = bz * ax - bx * az;
                nz = bx * ay - by * ax;
            } else {
                nx = bz * ay - by * az;
                ny = bx * az - bz * ax;
                nz = by * ax - bx * ay;
            }
            float squaredLength = ny * ny;
            squaredLength += nx * nx;
            squaredLength += nz * nz;
            const float length = std::sqrt(squaredLength);
            if (!(length > 1.0e-6F)) {
                return {};
            }
            const float inverseLength = 1.0F / length;
            return { nx * inverseLength, ny * inverseLength, nz * inverseLength };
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
        if (SelectsFaceNormalBranch(*descriptor, cellCoordinates)) {
            // The candidate copies this second output over its normal before
            // the slope test and orientation (0x203E3D).
            result.value.faceNormal = ComposeTriangleFaceNormal(
                triangleHeights,
                *descriptor);
            result.value.smoothNormal = result.value.faceNormal;
            result.value.usedFaceNormalBranch = true;
        }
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

    std::optional<std::array<float, 4>> ComposeTesLandscapeColor(
        const LandscapeRecord& landscape,
        const std::array<std::int32_t, 2>& cellCoordinates,
        const std::array<float, 2>& worldPosition)
    {
        const auto descriptor = BuildLandscapeGrassDescriptor(
            cellCoordinates,
            worldPosition);
        if (!descriptor) {
            return std::nullopt;
        }
        // 0x1402AAE30 reads loaded colours at +0x2D48, quadrant-major
        // 17x17, scaled by 1/255 (0x141AD2810).
        std::array<std::array<float, 3>, 3> vertex{};
        for (std::size_t index = 0; index < 3; ++index) {
            if (!landscape.colors) {
                // 0x142029E30..0x142029E3C: 1.0
                vertex[index] = { 1.0F, 1.0F, 1.0F };
                continue;
            }
            const auto cellVertex = ResolveLandscapeVertexIndex(
                descriptor->quadrant,
                descriptor->trianglePositions[index]);
            if (!cellVertex) {
                return std::nullopt;
            }
            const auto sampled = SampleSelectedColor(
                *landscape.colors,
                *cellVertex);
            vertex[index] = { sampled[0], sampled[1], sampled[2] };
        }
        constexpr float kSpacing = 128.0F;            // 0x1417A7954
        constexpr float kInverseSpacing = 0.0078125F; // 0x1417A793C
        const float fx =
            std::fmod(worldPosition[0], kSpacing) * kInverseSpacing;
        const float fy =
            std::fmod(worldPosition[1], kSpacing) * kInverseSpacing;
        const float oneMinusX = 1.0F - fx;
        const float oneMinusY = 1.0F - fy;
        const float alpha = 1.0F;
        std::array<float, 4> color{};
        const auto& v0 = vertex[0];
        const auto& v1 = vertex[1];
        const auto& v2 = vertex[2];
        if (!descriptor->oddSquare) {
            if (!descriptor->alternateTriangle) {
                // 0x1402AB08D
                for (std::size_t c = 0; c < 3; ++c) {
                    color[c] = (v0[c] * fx + oneMinusX * v1[c]) * oneMinusY +
                        v2[c] * fy;
                }
                color[3] = (fx + oneMinusX) * alpha * oneMinusY + alpha * fy;
            }
            else {
                // 0x1402AB126
                for (std::size_t c = 0; c < 3; ++c) {
                    color[c] = (v2[c] * fx + v0[c] * oneMinusX) * fy +
                        oneMinusY * v1[c];
                }
                color[3] = oneMinusY * alpha + alpha * fy;
            }
        }
        else {
            if (!descriptor->alternateTriangle) {
                // 0x1402AB1CD
                for (std::size_t c = 0; c < 3; ++c) {
                    color[c] = (v0[c] * oneMinusX + v1[c] * fx) * oneMinusY +
                        v2[c] * fy;
                }
                color[3] = (fx + oneMinusX) * alpha * oneMinusY + alpha * fy;
            }
            else {
                // 0x1402AB28F
                for (std::size_t c = 0; c < 3; ++c) {
                    color[c] = (v0[c] * fx + v2[c] * oneMinusX) * fy +
                        oneMinusY * v1[c];
                }
                color[3] = oneMinusY * alpha + alpha * fy;
            }
        }
        return color;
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
