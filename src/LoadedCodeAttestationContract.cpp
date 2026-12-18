#include "LoadedCodeAttestationContract.h"

#include <limits>

namespace grass_oracle
{
    LoadedCodeMemoryGate ValidateLoadedCodeMemory(
        const LoadedCodeMemoryFacts& facts)
    {
        constexpr auto endRva = static_cast<std::uint64_t>(kLoadedCodeTargetRva) +
                                kLoadedCodeTargetSize;
        if (facts.moduleBase == 0u ||
            facts.sizeOfImage < endRva ||
            facts.moduleBase > std::numeric_limits<std::uintptr_t>::max() -
                                    kLoadedCodeTargetRva ||
            facts.moduleBase + kLoadedCodeTargetRva >
                std::numeric_limits<std::uintptr_t>::max() -
                    kLoadedCodeTargetSize) {
            return LoadedCodeMemoryGate::kModuleRangeRefused;
        }
        if (!facts.committed || !facts.readable || !facts.executable ||
            facts.guardOrNoAccess) {
            return LoadedCodeMemoryGate::kPageStateRefused;
        }
        return LoadedCodeMemoryGate::kAccepted;
    }
}
