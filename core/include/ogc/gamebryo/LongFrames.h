// Says in the log what a frame that took long was busy with: each part of the plugin by
// itself, and the rest, which is the game, other mods and the driver.
// [Performance] LogLongFrames in the ini. Main thread only.
#pragma once

#include <Windows.h>

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>

namespace longframes
{
    enum Part { rest, readCell, prepareCell, plantModels, addPlants, removePlants, hillCheck, fillBuffer,
        readModel, cutModel, readTexture, changeShader, drawPlants, distantObjects, count };
    constexpr const char* kNames[] = { "the game, other mods and the driver", "reading cells", "preparing cells",
        "asking for plant models", "adding plants", "removing plants", "hill check", "filling buffers",
        "reading a plant's model", "cutting a plant's model", "reading a plant's texture", "changing shaders",
        "drawing plants", "distant objects" };
    static_assert(std::size(kNames) == count);

    inline std::int64_t limit;  // ticks; 0: off
    inline std::int64_t spent[count], since, frameStart, perMillisecond = 1;
    inline Part current = rest;

    inline std::int64_t Ticks()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return now.QuadPart;
    }

    inline void Enter(Part part)
    {
        const auto now = Ticks();
        spent[current] += now - since;
        since = now;
        current = part;
    }

    // The time until its end goes to `part`, less that of the ones inside it.
    class Scope
    {
    public:
        explicit Scope(Part part) : before_(current)
        {
            if (limit != 0) Enter(part);
        }
        ~Scope()
        {
            if (limit != 0) Enter(before_);
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        Part before_;
    };

    inline void Start(int milliseconds)
    {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        perMillisecond = frequency.QuadPart / 1000;
        limit = milliseconds * perMillisecond;
        since = frameStart = Ticks();
    }

    // Between two frames. What the last one was busy with if it took long, else nothing.
    inline std::string Frame()
    {
        if (limit == 0) {
            return {};
        }
        Enter(current);
        std::string text;
        const auto whole = since - frameStart;
        if (whole >= limit) {
            char part[96];
            // Integers: Direct3D 9 sets the x87 unit to single precision.
            const auto add = [&](const char* name, std::int64_t ticks) {
                const auto tenths = ticks * 10 / perMillisecond;
                std::snprintf(part, sizeof part, "%s %lld.%lld ms", name, tenths / 10, tenths % 10);
                text += part;
            };
            add("a long frame,", whole);
            for (int i = 0; i < count; ++i) {
                if (spent[i] * 10 >= perMillisecond) {
                    text += text.find(':') == std::string::npos ? ": " : ", ";
                    add(kNames[i], spent[i]);
                }
            }
        }
        for (auto& ticks : spent) ticks = 0;
        frameStart = since;
        return text;
    }
}
