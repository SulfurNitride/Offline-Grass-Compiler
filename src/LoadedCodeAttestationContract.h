#pragma once

#include <cstdint>

namespace grass_oracle
{
    enum class LoadedCodeMemoryGate : std::uint8_t
    {
        kAccepted,
        kModuleRangeRefused,
        kPageStateRefused,
    };

    struct LoadedCodeMemoryFacts
    {
        std::uintptr_t moduleBase{};
        std::uint32_t sizeOfImage{};
        bool committed{};
        bool readable{};
        bool executable{};
        bool guardOrNoAccess{};
    };

    constexpr std::uint32_t kLoadedCodeTargetRva = 0x1A0450u;
    constexpr std::uint32_t kLoadedCodeTargetSize = 349u;

    [[nodiscard]] LoadedCodeMemoryGate ValidateLoadedCodeMemory(
        const LoadedCodeMemoryFacts& facts);
}
