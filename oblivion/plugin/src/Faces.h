// Experimental: sends a person's face to the graphics card only when it has changed.
// docs/experiments/E-oblivion-faces.md
//
// The game marks faces as "volatile", for lips and eyes move. The renderer packs such a
// model again for every pass of every draw, though it seldom changes. Here each is
// compared with what was sent last, once a frame. While the game draws it, it is marked as
// what it is: static, or changed. Then it gets a buffer of its own that is used again.
#pragma once

#include <cstring>
#include <unordered_map>
#include <vector>

namespace
{
    class Faces
    {
    public:
        // The renderer's Do_RenderShape, wherever a table of functions names it.
        bool Install()
        {
            unsigned found = 0;
            const auto ours = reinterpret_cast<std::uintptr_t>(&OnRenderShape);
            for (auto at = kTables; at < kTablesEnd; at += 4) {
                if (*reinterpret_cast<const std::uintptr_t*>(at) == kRenderShape) {
                    Write(at, &ours, 4);
                    ++found;
                }
            }
            self_ = this;
            return found != 0;
        }

        // Once a frame: forgets models that are not drawn any more.
        void OnFrame()
        {
            if (++frame_ % 1200 != 0) {
                return;
            }
            for (auto it = sent_.begin(); it != sent_.end();) {
                it = frame_ - it->second.frame > 1200 ? sent_.erase(it) : std::next(it);
            }
            Log("faces: %.1f draws a frame, %.1f sent; %zu kept", double(draws_) / 1200, double(packs_) / 1200, sent_.size());
            draws_ = packs_ = 0;
        }

    private:
        static constexpr std::uintptr_t kRenderShape = 0x007693E0, kIsHardwareSkinned = 0x00768890;
        static constexpr std::uintptr_t kTables = 0x00A28000, kTablesEnd = 0x00B02000;
        // In NiGeometry: its data and skin. In the data: the count of corners, their places
        // and directions, and the flags.
        static constexpr std::size_t kData = 0xB4, kSkin = 0xB8, kPartition = 0xC;
        static constexpr std::size_t kCount = 8, kPlaces = 0x1C, kNormals = 0x20, kDataFlags = 0x2E;
        static constexpr std::uint16_t kKind = 0xF000, kStatic = 0x4000, kVolatile = 0x8000, kAllChanged = 0x0FFF;

        struct Sent
        {
            std::vector<float> values;  // places, then directions
            unsigned frame{};
        };

        // Whether it differs from what was sent last; keeps it.
        static bool Differs(Sent& sent, const char* data)
        {
            const std::size_t size = std::size_t(*reinterpret_cast<const std::uint16_t*>(data + kCount)) * 3;
            const auto* const places = *reinterpret_cast<const float* const*>(data + kPlaces);
            const auto* const normals = *reinterpret_cast<const float* const*>(data + kNormals);
            const std::size_t all = size * (normals ? 2 : 1);
            if (sent.values.size() == all && std::memcmp(sent.values.data(), places, size * 4) == 0 &&
                (!normals || std::memcmp(sent.values.data() + size, normals, size * 4) == 0)) {
                return false;
            }
            sent.values.assign(places, places + size);
            if (normals) sent.values.insert(sent.values.end(), normals, normals + size);
            return true;
        }

        static void __fastcall OnRenderShape(void* renderer, void*, char* object)
        {
            const auto draw = reinterpret_cast<void(__thiscall*)(void*, char*)>(kRenderShape);
            char* const data = *reinterpret_cast<char**>(object + kData);
            const char* const skin = *reinterpret_cast<const char* const*>(object + kSkin);
            if (!data || !skin || !*reinterpret_cast<void* const*>(skin + kPartition)) {
                draw(renderer, object);
                return;
            }
            auto& flags = *reinterpret_cast<std::uint16_t*>(data + kDataFlags);
            // Only what the graphics card bends: what the game bends itself is new each time.
            if ((flags & kKind) != kVolatile || !*reinterpret_cast<void* const*>(data + kPlaces) ||
                !reinterpret_cast<bool(__thiscall*)(void*, const char*, const void*)>(kIsHardwareSkinned)(renderer, object, nullptr)) {
                draw(renderer, object);
                return;
            }
            auto& sent = self_->sent_[data];
            const bool changed = sent.frame != self_->frame_ && Differs(sent, data);
            sent.frame = self_->frame_;
            ++self_->draws_;
            self_->packs_ += changed ? 1 : 0;
            flags = changed ? kAllChanged : kStatic;  // 0 in kKind: changes now and then
            draw(renderer, object);
            flags = std::uint16_t(kVolatile | (flags & kAllChanged));
        }

        static inline Faces* self_{};
        std::unordered_map<const char*, Sent> sent_;
        unsigned frame_{ 1 };
        std::uint64_t draws_{}, packs_{};
    };
}
