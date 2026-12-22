#pragma once

#include "PCH.h"

namespace grass_oracle
{
    bool InstallInstrumentation(std::uintptr_t moduleBase);
    bool InstallFixtureTrigger();
}
