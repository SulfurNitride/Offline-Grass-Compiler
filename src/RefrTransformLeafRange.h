#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace grass_oracle::refr_leaf_range
{
    inline constexpr std::size_t kMaximumEnvelopeBytes = 256u * 1024u;

    enum class FailureReason : std::uint8_t
    {
        none,
        unknown_spec,
        target_mismatch,
        invalid_module,
        start_rva_mismatch,
        end_rva_mismatch,
        invalid_order,
        range_capped,
        outside_module,
        unreadable,
        non_executable,
        unwind_overlap,
    };

    struct Spec
    {
        std::uint32_t startId{};
        std::uint32_t endId{};
        std::uint64_t expectedStartRva{};
        std::uint64_t expectedEndRva{};
    };

    struct Candidate
    {
        std::uintptr_t targetAddress{};
        std::uintptr_t resolvedStart{};
        std::uintptr_t resolvedEnd{};
        std::uintptr_t moduleBase{};
        std::uintptr_t moduleEnd{};
        bool readable{};
        bool executable{};
        bool unwindOverlap{};
    };

    struct ValidationResult
    {
        bool accepted{};
        FailureReason reason{ FailureReason::none };
    };

    [[nodiscard]] std::span<const Spec> SupportedSpecs() noexcept;

    [[nodiscard]] std::optional<Spec> FindSpec(
        std::uint32_t startId,
        std::uint32_t endId) noexcept;

    [[nodiscard]] ValidationResult Validate(
        const Spec& spec,
        const Candidate& candidate) noexcept;
}
