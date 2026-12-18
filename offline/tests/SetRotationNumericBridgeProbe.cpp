#include "ogc/SetRotationNumericBridge.h"

#include <array>
#include <cstdint>
#include <cstdio>

namespace
{
    constexpr std::uint32_t kSeed = 0x13579BDFu;
    constexpr std::size_t kVectorCount = 500u;
    constexpr std::array<std::array<std::uint32_t, 4>, 10> kBoundaryInputs{
        std::array<std::uint32_t, 4>{0u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{0x80000000u, 0u, 0x80000000u, 0u},
        std::array<std::uint32_t, 4>{0x3F800000u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{0x40000000u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{0xC0000000u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{0xBF800000u, 0x3F800000u, 0u, 0u},
        std::array<std::uint32_t, 4>{0x00800000u, 0x00800000u, 0x00800000u, 0x00800000u},
        std::array<std::uint32_t, 4>{0x1F800000u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{1u, 0u, 0u, 0u},
        std::array<std::uint32_t, 4>{0x7F800000u, 0u, 0u, 0u},
    };

    [[nodiscard]] std::uint32_t Next(std::uint32_t& state) noexcept
    {
        state = state * 1664525u + 1013904223u;
        return state;
    }

    [[nodiscard]] std::array<std::uint32_t, 4> NextInput(
        std::uint32_t& state) noexcept
    {
        std::array<std::uint32_t, 4> words{};
        for (std::uint32_t& word : words) {
            const std::uint32_t exponent = 1u + (Next(state) % 127u);
            const std::uint32_t payload = Next(state);
            word = (payload & 0x80000000u) |
                (exponent << 23u) | (payload & 0x007FFFFFu);
        }
        return words;
    }

    [[nodiscard]] const char* StatusName(
        const ogc::SetRotationNumericBridgeStatus status) noexcept
    {
        using Status = ogc::SetRotationNumericBridgeStatus;
        switch (status) {
        case Status::numericReady:
            return "numericReady";
        case Status::inputWordInvalid:
            return "inputWordInvalid";
        case Status::inputNonFinite:
            return "inputNonFinite";
        case Status::inputNonzeroSubnormal:
            return "inputNonzeroSubnormal";
        case Status::inputComponentOutOfSupportedDomain:
            return "inputComponentOutOfSupportedDomain";
        case Status::intermediateNonFinite:
            return "intermediateNonFinite";
        case Status::intermediateNonzeroSubnormal:
            return "intermediateNonzeroSubnormal";
        case Status::arithmeticOverflow:
            return "arithmeticOverflow";
        case Status::outputEnvelopeExceeded:
            return "outputEnvelopeExceeded";
        case Status::internalInvariantFailure:
            return "internalInvariantFailure";
        }
        return "unknownStatus";
    }

    void PrintWords(const std::array<std::uint32_t, 4>& words) noexcept
    {
        for (const std::uint32_t word : words) {
            std::printf(" %08x", word);
        }
    }
}

int main(const int argc, char**) noexcept
{
    if (argc != 1) {
        std::fprintf(stderr, "probe-usage-refused\n");
        return 64;
    }
    std::uint32_t state = kSeed;
    for (std::size_t index = 0u; index < kVectorCount; ++index) {
        const auto words = index < kBoundaryInputs.size()
            ? kBoundaryInputs[index]
            : NextInput(state);
        const auto result = ogc::EvaluateSetRotationNumericBridge(
            ogc::SetRotationNumericBridgeInput{words});
        std::printf("%zu %s", index, StatusName(result.status));
        PrintWords(words);
        if (result.status == ogc::SetRotationNumericBridgeStatus::numericReady) {
            for (const std::uint32_t word : result.outputWords) {
                std::printf(" %08x", word);
            }
        }
        std::putchar('\n');
    }
    return 0;
}
