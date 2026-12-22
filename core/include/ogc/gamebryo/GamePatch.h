// What an Engine.h needs before GrassPlugin.h: points, and changing game code.
#pragma once

#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace
{
    struct Point
    {
        float x, y, z;
    };

    void Write(std::uintptr_t at, const void* bytes, std::size_t size)
    {
        DWORD old;
        auto* const to = reinterpret_cast<void*>(at);
        VirtualProtect(to, size, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(to, bytes, size);
        VirtualProtect(to, size, old, &old);
    }
}
