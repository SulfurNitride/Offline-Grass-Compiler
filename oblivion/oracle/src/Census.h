// Which objects the game draws, how often, and what each costs the main thread: the step
// "census FRAMES" counts for so many frames and writes census.csv. Also which models it
// packs into a vertex buffer again, and whether they had changed.
// docs/experiments/E-oblivion-frame-time.md
#pragma once

#include <Windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <unordered_map>

namespace census
{
    // Virtual functions: the plugin puts its own in every table that names them.
    constexpr std::uint32_t kRenderShape = 0x007693E0, kPassList = 0x007AC9A0, kPack = 0x0076FE20;
    constexpr std::uint32_t kTables = 0x00A28000, kTablesEnd = 0x00B02000;
    constexpr std::uint32_t kRenderer = 0x00B3F928, kDevice = 0x280;

    struct Drawn
    {
        std::uint64_t draws{}, ticks{};
    };
    struct Packed
    {
        std::uint64_t packs{}, changed{}, ticks{}, corners{};
        std::uint32_t flags{};
    };
    inline std::map<std::tuple<const char*, unsigned, unsigned>, Drawn> drawn;  // object, pass, target width
    inline std::map<const char*, Packed> packed;
    inline std::unordered_map<const char*, std::uint64_t> last;  // model data -> what it held
    inline unsigned left, pass = ~0u;
    inline const char* drawing;

    inline std::uint64_t Ticks()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return std::uint64_t(now.QuadPart);
    }

    inline unsigned TargetWidth()
    {
        auto* const device = *reinterpret_cast<IDirect3DDevice9**>(*reinterpret_cast<char**>(kRenderer) + kDevice);
        IDirect3DSurface9* target{};
        D3DSURFACE_DESC of{};
        if (SUCCEEDED(device->GetRenderTarget(0, &target)) && target) {
            target->GetDesc(&of);
            target->Release();
        }
        return of.Width;
    }

    inline void __fastcall OnRenderShape(void* renderer, void*, const char* object)
    {
        using Call = void(__thiscall*)(void*, const char*);
        if (left == 0) {
            reinterpret_cast<Call>(kRenderShape)(renderer, object);
            return;
        }
        const unsigned width = TargetWidth();
        drawing = object;
        const auto start = Ticks();
        reinterpret_cast<Call>(kRenderShape)(renderer, object);
        auto& entry = drawn[{ object, pass, width }];
        entry.ticks += Ticks() - start;
        ++entry.draws;
        drawing = nullptr;
    }

    inline void __fastcall OnPassList(void* accumulator, void*, unsigned which, bool alpha)
    {
        using Call = void(__thiscall*)(void*, unsigned, bool);
        const auto before = pass;
        pass = which;
        reinterpret_cast<Call>(kPassList)(accumulator, which, alpha);
        pass = before;
    }

    inline void* __fastcall OnPack(void* self, void*, const char* data, void* skin, void* partition, unsigned dirty,
        void* old, unsigned stream, void* locked)
    {
        using Call = void*(__thiscall*)(void*, const char*, void*, void*, unsigned, void*, unsigned, void*);
        if (left == 0 || !drawing || !data) {
            return reinterpret_cast<Call>(kPack)(self, data, skin, partition, dirty, old, stream, locked);
        }
        const auto start = Ticks();
        void* const result = reinterpret_cast<Call>(kPack)(self, data, skin, partition, dirty, old, stream, locked);
        const auto time = Ticks() - start;
        // NiGeometryData: the count of corners at 8, their places at 1C, the flags at 2E.
        const unsigned count = *reinterpret_cast<const std::uint16_t*>(data + 8);
        const auto* const places = *reinterpret_cast<const std::uint32_t* const*>(data + 0x1C);
        std::uint64_t sum = 1469598103934665603ull;
        for (unsigned i = 0; places && i < count * 3; ++i) sum = (sum ^ places[i]) * 1099511628211ull;
        const auto [at, isNew] = last.try_emplace(data, sum);
        auto& entry = packed[drawing];
        ++entry.packs;
        entry.ticks += time;
        entry.corners = count;
        entry.flags = *reinterpret_cast<const std::uint16_t*>(data + 0x2E);
        entry.changed += !isNew && at->second != sum ? 1 : 0;
        at->second = sum;
        return result;
    }

    inline unsigned Replace(std::uint32_t function, void* with)
    {
        unsigned found = 0;
        for (auto at = kTables; at < kTablesEnd; at += 4) {
            if (*reinterpret_cast<std::uint32_t*>(at) == function) {
                DWORD old;
                VirtualProtect(reinterpret_cast<void*>(at), 4, PAGE_EXECUTE_READWRITE, &old);
                *reinterpret_cast<void**>(at) = with;
                VirtualProtect(reinterpret_cast<void*>(at), 4, old, &old);
                ++found;
            }
        }
        return found;
    }

    // The names of the object and all above it.
    inline std::string Path(const char* object)
    {
        std::string path;
        for (int i = 0; object && i < 24; ++i, object = *reinterpret_cast<const char* const*>(object + 0x1C)) {
            const char* name = *reinterpret_cast<const char* const*>(object + 8);
            std::string text = name ? name : "";
            for (char& c : text) c = c == ',' || c == '\n' || c == '\r' || c == '<' ? ' ' : c;
            path += (i ? "<" : "") + text;
        }
        return path;
    }

    inline unsigned frames;
    inline std::string file;

    inline void Start(unsigned count, const std::string& path)
    {
        static const unsigned tables = Replace(kRenderShape, reinterpret_cast<void*>(&OnRenderShape)) * 100 +
            Replace(kPassList, reinterpret_cast<void*>(&OnPassList)) * 10 + Replace(kPack, reinterpret_cast<void*>(&OnPack));
        (void)tables;
        drawn.clear();
        packed.clear();
        frames = left = count;
        file = path;
    }

    // After each frame. The objects are still there in the frame after the last draw.
    inline void OnFrame()
    {
        if (left == 0 || --left != 0) {
            return;
        }
        LARGE_INTEGER second;
        QueryPerformanceFrequency(&second);
        const double us = 1e6 / double(second.QuadPart) / frames;
        if (FILE* out = std::fopen(file.c_str(), "w")) {
            std::fprintf(out, "kind,pass,target,draws,us,corners,flags,changed,path\n");
            for (const auto& [key, d] : drawn) {
                std::fprintf(out, "draw,%d,%u,%.3f,%.3f,,,,%s\n", int(std::get<1>(key)), std::get<2>(key),
                    double(d.draws) / frames, double(d.ticks) * us, Path(std::get<0>(key)).c_str());
            }
            for (const auto& [object, p] : packed) {
                std::fprintf(out, "pack,,,%.3f,%.3f,%llu,%04X,%.3f,%s\n", double(p.packs) / frames, double(p.ticks) * us,
                    p.corners, p.flags, double(p.changed) / frames, Path(object).c_str());
            }
            std::fclose(out);
        }
    }
}
