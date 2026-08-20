#pragma once

#include "PCH.h"

namespace RE::BSModelDB
{
    struct DBTraits
    {
        struct ArgsType
        {
            std::uint32_t LODmult{ 0 };
            std::uint32_t texLoadLevel{ 3 };
            bool unk8{ true };
            bool unk9{ false };
            bool unkA{ true };
            bool postProcess{ true };
        };
        static_assert(sizeof(ArgsType) == 0xC);
    };

    // The relocation and argument contract are pinned to CommonLibSSE-NG
    // b93280e832f263dbef44e44cbe2936622a02f91a, BSModelDB.cpp:5-11.
    BSResource::ErrorCode Demand(
        const char* modelPath,
        NiPointer<NiNode>& modelOut,
        const DBTraits::ArgsType& args);
}
