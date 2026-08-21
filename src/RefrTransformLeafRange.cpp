#include "RefrTransformLeafRange.h"

#include <array>

namespace grass_oracle::refr_leaf_range
{
    namespace
    {
        // These are the only controlled no-unwind leaves. The end IDs provide
        // bounded readable/executable envelopes, not independently proven
        // Windows function boundaries.
        constexpr std::array<Spec, 3u> kSupportedSpecs{
            Spec{ 24374u, 24375u, 0x3A8DF0u, 0x3A8E10u },
            Spec{ 109629u, 109630u, 0x153B7A0u, 0x153B7F8u },
            Spec{ 109668u, 109669u, 0x153C450u, 0x153CD10u },
        };
    }

    std::span<const Spec> SupportedSpecs() noexcept
    {
        return kSupportedSpecs;
    }

    std::optional<Spec> FindSpec(
        std::uint32_t startId,
        std::uint32_t endId) noexcept
    {
        for (const auto& spec : kSupportedSpecs) {
            if (spec.startId == startId && spec.endId == endId) {
                return spec;
            }
        }
        return std::nullopt;
    }

    ValidationResult Validate(
        const Spec& spec,
        const Candidate& candidate) noexcept
    {
        if (candidate.targetAddress != candidate.resolvedStart) {
            return { false, FailureReason::target_mismatch };
        }
        if (candidate.moduleBase == 0u ||
            candidate.moduleBase >= candidate.moduleEnd) {
            return { false, FailureReason::invalid_module };
        }
        if (candidate.resolvedStart < candidate.moduleBase ||
            candidate.resolvedEnd < candidate.moduleBase) {
            return { false, FailureReason::outside_module };
        }
        if (candidate.resolvedStart - candidate.moduleBase !=
                spec.expectedStartRva) {
            return { false, FailureReason::start_rva_mismatch };
        }
        if (candidate.resolvedEnd - candidate.moduleBase !=
                spec.expectedEndRva) {
            return { false, FailureReason::end_rva_mismatch };
        }
        if (candidate.resolvedStart >= candidate.resolvedEnd) {
            return { false, FailureReason::invalid_order };
        }
        if (candidate.resolvedEnd - candidate.resolvedStart >
                kMaximumEnvelopeBytes) {
            return { false, FailureReason::range_capped };
        }
        if (candidate.resolvedEnd > candidate.moduleEnd) {
            return { false, FailureReason::outside_module };
        }
        if (!candidate.readable) {
            return { false, FailureReason::unreadable };
        }
        if (!candidate.executable) {
            return { false, FailureReason::non_executable };
        }
        if (candidate.unwindOverlap) {
            return { false, FailureReason::unwind_overlap };
        }
        return { true, FailureReason::none };
    }
}
