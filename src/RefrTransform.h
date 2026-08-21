#pragma once

#include "PCH.h"

namespace grass_oracle
{
    // Installs only the opt-in read-only TESObjectREFR::GetTransform probe.
    // It does not install grass or collision-loader hooks.
    bool InstallRefrTransform(std::uintptr_t moduleBase);
}
