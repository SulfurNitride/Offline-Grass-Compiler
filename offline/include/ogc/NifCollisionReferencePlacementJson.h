#pragma once

#include "ogc/NifCollisionReferencePlacement.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace ogc
{
    inline constexpr std::size_t
        kMaximumNifCollisionReferencePlacementJsonBytes =
            512u * 1024u * 1024u;

    struct NifCollisionReferencePlacementJsonLimits
    {
        std::size_t maximumBytes{
            kMaximumNifCollisionReferencePlacementJsonBytes };
    };

    enum class NifCollisionReferencePlacementJsonStatus : std::uint8_t
    {
        ready,
        invalidInput,
        resourceLimit,
        allocationFailure,
    };

    struct NifCollisionReferencePlacementJsonResult
    {
        NifCollisionReferencePlacementJsonStatus status{
            NifCollisionReferencePlacementJsonStatus::invalidInput };
        std::string jsonl;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status ==
                NifCollisionReferencePlacementJsonStatus::ready;
        }
    };

    // Serializes one deterministic JSON object per summary row. Geometry is
    // never emitted: only ready rows receive a digest, AABB, and triangle
    // count; those fields are JSON null for every other status. The result is
    // transactional and bounded by logical output bytes.
    [[nodiscard]] NifCollisionReferencePlacementJsonResult
        SerializeNifCollisionReferencePlacementJsonl(
            const NifCollisionReferencePlacementIndex& index,
            const NifCollisionReferencePlacementJsonLimits& limits = {});
}
