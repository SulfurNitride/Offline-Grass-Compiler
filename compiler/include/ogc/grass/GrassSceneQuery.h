#pragma once

#include "ogc/records/GrassRecords.h"
#include "ogc/records/LoadOrder.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace ogc
{
    enum class GrassSceneQueryStatus
    {
        accepted,
        rejected,
        relocated,
        unsupported,
        queryError,
    };

    struct GrassSceneCandidate
    {
        const FormKey* grass{};
        std::uint32_t runtimeGrassFormId{};
        std::array<float, 3> terrainPosition{};
        std::array<float, 3> terrainNormal{};
        std::uint8_t minimumSlopeDegrees{};
        std::uint8_t maximumSlopeDegrees{};
        std::uint32_t waterState{};
        std::optional<GrassObjectBounds> objectBounds;
        bool parameterFitsToSlope{};
    };

    struct GrassSceneCellIdentity
    {
        FormKey worldspace;
        FormKey cell;
        std::array<std::int32_t, 2> coordinates{};

        [[nodiscard]] bool operator==(
            const GrassSceneCellIdentity&) const noexcept = default;
    };

    enum class GrassSceneQueryPolicy
    {
        primaryTerrainOnly,
        requireQuery,
    };

    struct GrassSceneQueryResult
    {
        GrassSceneQueryStatus status{ GrassSceneQueryStatus::accepted };
        float relocatedHeight{};
        std::array<float, 3> relocatedNormal{};
        bool forceFitToSlope{};
        std::string error;
    };

    // Called only after terrain, water, and slope acceptance and before the
    // lighting/rotation/height RNG tail. A null query means the explicitly
    // bounded terrain-only mode; it does not claim an empty collision scene.
    // A relocation must change height and provide a finite unit normal. The
    // compiler always makes a successful relocation fit to that slope.
    class GrassSceneQuery
    {
    public:
        virtual ~GrassSceneQuery() = default;

        [[nodiscard]] virtual const GrassSceneCellIdentity& CellIdentity()
            const noexcept = 0;

        [[nodiscard]] virtual GrassSceneQueryResult Evaluate(
            const GrassSceneCandidate& candidate) const = 0;
    };
}
