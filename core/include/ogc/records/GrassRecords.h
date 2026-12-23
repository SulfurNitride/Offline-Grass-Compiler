#pragma once

#include "ogc/records/PluginScanner.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ogc
{
    inline constexpr std::uint8_t kGrassVertexLighting = 1u << 0u;
    inline constexpr std::uint8_t kGrassUniformScale = 1u << 1u;
    inline constexpr std::uint8_t kGrassFitToSlope = 1u << 2u;

    struct GrassData
    {
        std::uint8_t density{};
        std::uint8_t minimumSlopeDegrees{};
        std::uint8_t maximumSlopeDegrees{};
        std::uint16_t unitsFromWater{};
        std::uint32_t waterState{};
        float positionRange{};
        float heightRange{};
        float colorRange{};
        float wavePeriod{};
        std::uint8_t flags{};
    };

    struct GrassObjectBounds
    {
        std::array<std::int16_t, 3> minimum{};
        std::array<std::int16_t, 3> maximum{};
    };

    struct GrassRecord
    {
        std::uint32_t formId{};
        std::string editorId;
        std::string model;
        std::optional<GrassObjectBounds> objectBounds;
        GrassData data;
    };

    struct LandscapeTextureRecord
    {
        std::uint32_t formId{};
        std::string editorId;
        std::string texture;  // Oblivion: below Textures\Landscape
        std::vector<std::uint32_t> grasses;
    };

    template <class T>
    struct DecodeResult
    {
        T value;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    [[nodiscard]] DecodeResult<GrassRecord> DecodeGrassRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);
    [[nodiscard]] DecodeResult<LandscapeTextureRecord> DecodeLandscapeTextureRecord(
        std::span<const std::byte> payload,
        const PluginRecord& record);
}
