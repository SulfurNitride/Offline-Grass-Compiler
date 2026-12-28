// Writes the game's model files, block by block.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace ogc::fallout4::nif_file
{
    inline constexpr std::uint32_t kNone = 0xFFFFFFFF;
    inline constexpr std::uint32_t kSeen = 14;  // the flags all of the game's have

    template <class T>
    void Put(std::string& bytes, T value)
    {
        char raw[sizeof value];
        std::memcpy(raw, &value, sizeof value);
        bytes.append(raw, sizeof value);
    }

    inline void PutText(std::string& bytes, const std::string& text)
    {
        Put(bytes, std::uint32_t(text.size()));
        bytes += text;
    }

    // Name, extra data, no controller, flags, place, no turn, scale, no collision.
    inline std::string Placed(std::uint32_t name, const std::vector<std::uint32_t>& extra, const std::array<float, 3>& place, float scale)
    {
        std::string out;
        Put(out, name);
        Put(out, std::uint32_t(extra.size()));
        for (const auto one : extra) Put(out, one);
        Put(out, kNone);
        Put(out, kSeen);
        for (const float value : place) Put(out, value);
        for (int i = 0; i < 9; ++i) Put(out, i % 4 == 0 ? 1.0f : 0.0f);
        Put(out, scale);
        Put(out, kNone);
        return out;
    }

    class NifFile
    {
    public:
        std::uint32_t Text(const std::string& text)
        {
            const auto found = std::find(texts_.begin(), texts_.end(), text);
            if (found != texts_.end()) return std::uint32_t(found - texts_.begin());
            texts_.push_back(text);
            return std::uint32_t(texts_.size() - 1);
        }

        // In the order of another file, whose blocks name them by number.
        void Keep(const std::string& text) { texts_.push_back(text); }

        std::uint32_t Next() const { return std::uint32_t(blocks_.size()); }

        void Add(const char* type, std::string bytes)
        {
            auto found = std::find(types_.begin(), types_.end(), type);
            if (found == types_.end()) found = types_.insert(found, type);
            blocks_.push_back({ std::uint16_t(found - types_.begin()), std::move(bytes) });
        }

        std::string Bytes() const
        {
            std::string out = "Gamebryo File Format, Version 20.2.0.7\n";
            Put(out, 0x14020007u);
            out += '\1';
            Put(out, 12u);
            Put(out, std::uint32_t(blocks_.size()));
            Put(out, 130u);
            for (int i = 0; i < 4; ++i) out.append("\1\0", 2);  // author and the like: empty
            Put(out, std::uint16_t(types_.size()));
            for (const auto& type : types_) PutText(out, type);
            for (const auto& [type, bytes] : blocks_) Put(out, type);
            for (const auto& [type, bytes] : blocks_) Put(out, std::uint32_t(bytes.size()));
            std::size_t longest = 0;
            for (const auto& text : texts_) longest = std::max(longest, text.size());
            Put(out, std::uint32_t(texts_.size()));
            Put(out, std::uint32_t(longest));
            for (const auto& text : texts_) PutText(out, text);
            Put(out, 0u);  // groups
            for (const auto& [type, bytes] : blocks_) out += bytes;
            Put(out, 1u);
            Put(out, 0u);
            return out;
        }

    private:
        std::vector<std::string> types_, texts_;
        std::vector<std::pair<std::uint16_t, std::string>> blocks_;
    };
}
