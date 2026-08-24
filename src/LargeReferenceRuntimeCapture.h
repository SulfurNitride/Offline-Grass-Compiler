#pragma once

namespace grass_oracle
{
    // Registers the read-only kDataLoaded RNAM map diagnostic. It never
    // attaches a CELL, changes a reference, or clears the physical blocker.
    bool InstallLargeReferenceRuntimeCapture() noexcept;
}
