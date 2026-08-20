#include "BSModelDBDemand.h"

namespace RE::BSModelDB
{
    BSResource::ErrorCode Demand(
        const char* modelPath,
        NiPointer<NiNode>& modelOut,
        const DBTraits::ArgsType& args)
    {
        using func_t = decltype(&Demand);
        REL::Relocation<func_t> func{ RELOCATION_ID(74040, 75782) };
        return func(modelPath, modelOut, args);
    }
}
