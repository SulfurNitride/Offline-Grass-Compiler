#pragma once

#include "ogc/NifCollisionAssetCatalog.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ogc
{
    // Binary64 is retained so callers can inspect the exact project
    // composition. This convention is deliberately named normalized
    // owner-space; it is not a native/world/scene transform.
    struct NifNormalizedOwnerTransform
    {
        std::array<double, 3> translation{};
        std::array<double, 9> rotation{};
        double scale{ 1.0 };
    };

    enum class NifNormalizedOwnerTransformCompositionStatus : std::uint8_t
    {
        ready,
        emptyPath,
        pathLimit,
        malformedPath,
        nonFiniteInput,
        nonFiniteOutput,
    };

    [[nodiscard]] std::string_view
        NifNormalizedOwnerTransformCompositionStatusName(
            NifNormalizedOwnerTransformCompositionStatus status) noexcept;

    struct NifNormalizedOwnerTransformCompositionResult
    {
        NifNormalizedOwnerTransformCompositionStatus status{
            NifNormalizedOwnerTransformCompositionStatus::malformedPath };
        NifNormalizedOwnerTransform transform{};
        std::size_t failingPathElement{ static_cast<std::size_t>(-1) };
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifNormalizedOwnerTransformCompositionStatus::ready;
        }
    };

    // Validates and composes one ordered root-to-owner path using the
    // project-normalized parent*local row-major convention. The caller limit,
    // ordered parent relation, uniqueness, finite/nonzero-scale checks, and
    // binary64 composition are all part of this shared seam. No transform
    // normalization, epsilon, orthogonalization, or native equivalence is
    // implied.
    [[nodiscard]] NifNormalizedOwnerTransformCompositionResult
        ComposeNifNormalizedOwnerTransform(
            std::span<const NifCollisionOwnerPathElement> rootToOwnerPath,
            std::size_t maximumPathElements =
                kMaximumNifCollisionAssetCatalogPathElementsPerOwner);
}
