#pragma once

#include "ogc/LargeReferenceAudit.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace ogc
{
    // Numeric-only deterministic JSONL for the explicit private audit
    // manifest. It contains no plugin/model bytes and is valid UTF-8 by
    // construction; output is diagnostic and does not claim scene readiness.
    // The limit is a logical serialized-byte cap. The result is transactional:
    // a failure never returns a partial JSON document for a caller to write.
    inline constexpr std::size_t kMaximumLargeReferenceAuditJsonBytes =
        512u * 1024u * 1024u;

    struct LargeReferenceAuditJsonLimits
    {
        std::size_t maximumBytes{ kMaximumLargeReferenceAuditJsonBytes };
    };

    enum class LargeReferenceAuditJsonStatus : std::uint8_t
    {
        ready,
        resourceLimit,
        allocationFailure,
    };

    struct LargeReferenceAuditJsonResult
    {
        LargeReferenceAuditJsonStatus status{
            LargeReferenceAuditJsonStatus::allocationFailure };
        std::string json;
        std::size_t rowIndex{};
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == LargeReferenceAuditJsonStatus::ready;
        }
    };

    [[nodiscard]] LargeReferenceAuditJsonResult SerializeLargeReferenceAuditJsonl(
        const LargeReferenceAuditIndex& audit,
        const LargeReferenceAuditJsonLimits& limits = {});
}
