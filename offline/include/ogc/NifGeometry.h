#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace ogc
{
    enum class NifGeometryStatus : std::uint8_t
    {
        ready,
        truncated,
        invalidHeader,
        unsupportedVersion,
        unsupportedEndian,
        invalidBlockTable,
        invalidFooter,
        invalidRoot,
        missingRootChild,
        invalidRootChild,
        unsupportedGeometryType,
        malformedGeometry,
        emptyGeometry,
    };

    struct NifGeometryMetadata
    {
        std::uint16_t triangleCount{};
        std::uint16_t vertexCount{};
        std::uint32_t childBlockIndex{};
        std::string rootBlockType;
        std::string blockType;
    };

    struct NifGeometryResult
    {
        NifGeometryStatus status{ NifGeometryStatus::invalidHeader };
        NifGeometryMetadata metadata;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return status == NifGeometryStatus::ready;
        }
    };

    // Decodes only the geometry metadata used by grass assembly. The accepted
    // input is canonical little-endian Skyrim Special Edition NIF 20.2.0.7,
    // user version 12, stream version 100. Geometry is selected from exact
    // block-zero NiNode/BSFadeNode childRefs[0]; no graph search or fallback is
    // applied. BSFadeNode is the serialization-identical NiNode subclass used
    // by all stock Skyrim-plus-Update winning GRAS models.
    //
    // Skyrim LE stream-83 input is also accepted when childRefs[0] is an
    // unskinned NiTriShape or BSLODTriShape whose data is NiTriShapeData; the
    // counts are NiTriShapeData's triangle and vertex counts, which the engine
    // keeps when it converts the shape to BSTriShape at load (engine trace,
    // docs/experiments/E-LE-grass-geometry-counts.md).
    [[nodiscard]] NifGeometryResult DecodeSseGrassNifGeometry(
        std::span<const std::byte> bytes);
}
