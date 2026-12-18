#include "ogc/GetLandTextureZydis.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace
{
    bool ParseDescriptor(std::string_view text, int& value)
    {
        if (text.empty()) return false;
        int parsed{};
        const auto result = std::from_chars(
            text.data(), text.data() + text.size(), parsed, 10);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size() ||
            parsed < 0) {
            return false;
        }
        value = parsed;
        return true;
    }

    bool ParseSize(std::string_view text, std::size_t& value)
    {
        if (text.empty()) return false;
        std::size_t parsed{};
        const auto result = std::from_chars(
            text.data(), text.data() + text.size(), parsed, 10);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
            return false;
        }
        value = parsed;
        return true;
    }
}

int main(int argc, char** argv)
{
    if (argc != 7 || std::string_view(argv[1]) != "--fd" ||
        std::string_view(argv[3]) != "--size" ||
        std::string_view(argv[5]) != "--sha256") {
        return 2;
    }
    int descriptor{};
    std::size_t size{};
    if (!ParseDescriptor(argv[2], descriptor) ||
        !ParseSize(argv[4], size)) {
        return 2;
    }
    const auto result = ogc::land_texture_zydis::DecodeDescriptor(
        descriptor, size, argv[6]);
    const auto serialized = ogc::land_texture_zydis::Serialize(result);
    if (serialized.empty()) {
        return 2;
    }
    std::cout << serialized << '\n';
    return 0;
}
