#include "LoadedCodeAttestationContract.h"

#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <limits>

int main()
{
    using namespace grass_oracle;
    const LoadedCodeMemoryFacts accepted{
        0x140000000u,
        kLoadedCodeTargetRva + kLoadedCodeTargetSize,
        true,
        true,
        true,
        false };
    assert(ValidateLoadedCodeMemory(accepted) == LoadedCodeMemoryGate::kAccepted);
    auto badSize = accepted;
    badSize.sizeOfImage = kLoadedCodeTargetRva + kLoadedCodeTargetSize - 1u;
    assert(ValidateLoadedCodeMemory(badSize) == LoadedCodeMemoryGate::kModuleRangeRefused);
    auto noModule = accepted;
    noModule.moduleBase = 0u;
    assert(ValidateLoadedCodeMemory(noModule) == LoadedCodeMemoryGate::kModuleRangeRefused);
    auto overflow = accepted;
    overflow.moduleBase = std::numeric_limits<std::uintptr_t>::max() - kLoadedCodeTargetRva + 1u;
    assert(ValidateLoadedCodeMemory(overflow) == LoadedCodeMemoryGate::kModuleRangeRefused);
    for (auto member : { 0, 1, 2, 3 }) {
        auto badPage = accepted;
        if (member == 0) badPage.committed = false;
        if (member == 1) badPage.readable = false;
        if (member == 2) badPage.executable = false;
        if (member == 3) badPage.guardOrNoAccess = true;
        assert(ValidateLoadedCodeMemory(badPage) == LoadedCodeMemoryGate::kPageStateRefused);
    }
    return 0;
}
