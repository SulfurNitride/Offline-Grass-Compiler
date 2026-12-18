#pragma once

#include "ogc/NifCollisionChain.h"

#include <cstdint>

namespace ogc
{
    struct NifCollisionOwnerResult;
    // This is a serialized diagnostic admission result only. It does not
    // infer native ownership, runtime attachment, body association, or scene
    // membership from a collision object's target pointer.
    enum class NifPrimitiveChainOwnerIdentityStatus : std::uint8_t
    {
        valid,
        invalidBlockIdentity,
        targetOwnerMismatch,
    };

    enum class NifPrimitiveChainOwnerTargetRelation : std::uint8_t
    {
        null,
        exactOwner,
        otherReachableAvObject,
        otherAvObject,
    };

    // Classifies only the serialized target pointer and decoded graph
    // reachability. It is not a native/runtime ownership classification.
    [[nodiscard]] NifPrimitiveChainOwnerTargetRelation
        ClassifyNifPrimitiveChainOwnerTarget(
            const NifCollisionOwnerResult& owner,
            const NifSerializedPrimitiveCollisionChain& chain) noexcept;

    // Checks the strict owner/collision-object/rigid-body/shape block and
    // child-reference contract shared by the direct and nested diagnostics.
    // A null target pointer is admitted; a non-null target must be the exact
    // selected owner block. This helper is intentionally allocation-free and
    // noexcept so it can stay on both diagnostic evaluation paths.
    [[nodiscard]] NifPrimitiveChainOwnerIdentityStatus
        ValidateNifPrimitiveChainOwnerIdentity(
            const NifCollisionOwnerResult& owner,
            const NifSerializedPrimitiveCollisionChain& chain,
            std::uint32_t shapeBlock) noexcept;
}
