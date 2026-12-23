// The collision shapes in a Fallout 4 bhkPhysicsSystem. docs/research/fo4-collision.md
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ogc
{
    // In Havok units, in the frame of the node that owns the body.
    struct HavokPiece
    {
        std::vector<std::array<float, 3>> points;
        float radius{};
    };

    class HavokPackfile
    {
    public:
        // `bytes` must outlive this. Throws std::runtime_error when damaged.
        explicit HavokPackfile(std::span<const std::byte> bytes);

        struct Body
        {
            std::uint8_t layer{};
            std::vector<HavokPiece> pieces;
        };
        // Counts the shapes it cannot read. Throws when damaged.
        [[nodiscard]] Body ReadBody(std::uint32_t number,
            std::map<std::string, std::uint32_t>& unsupported) const;

    private:
        struct Array
        {
            std::size_t offset{};
            std::uint32_t count{};
        };
        struct Affine
        {
            std::array<std::array<float, 3>, 4> columns{ {
                { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, 0 } } };
        };

        template <class T>
        [[nodiscard]] T At(std::size_t offset) const;
        [[nodiscard]] std::array<float, 3> Vector(std::size_t offset) const;
        [[nodiscard]] Array ArrayAt(std::size_t offset, std::size_t elementSize) const;
        void Shape(std::size_t offset, const Affine& place, int depth, Body& body,
            std::map<std::string, std::uint32_t>& unsupported) const;
        void Mesh(std::size_t shape, const Affine& place, Body& body) const;

        std::span<const std::byte> data_;  // the section __data__
        std::unordered_map<std::uint32_t, std::uint32_t> local_, global_;
        std::unordered_map<std::uint32_t, std::string_view> classes_;
        std::size_t system_{};
    };
}
