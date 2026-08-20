#pragma once

#include "PCH.h"

namespace grass_oracle
{
    // Installs only the opt-in direct BSModelDB::Demand capture listener. It
    // does not install grass hooks or schedule the existing cell fixture.
    bool InstallCollisionProbe(std::string modelPath);
}
