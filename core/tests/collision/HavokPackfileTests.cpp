#include "../../src/collision/HavokPackfile.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace ogc;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }

    // A packfile with one physics system at 0 and its bodies at 0x80.
    struct Builder
    {
        std::vector<std::byte> data = std::vector<std::byte>(0x1000);
        std::vector<std::uint32_t> local, global, classes;
        std::string names = std::string(1, '\0');

        template <class T>
        void Set(std::size_t at, T value)
        {
            std::memcpy(data.data() + at, &value, sizeof value);
        }
        void Vector(std::size_t at, float x, float y, float z)
        {
            Set(at, x);
            Set(at + 4, y);
            Set(at + 8, z);
        }
        void Array(std::uint32_t at, std::uint32_t to, std::uint32_t count)
        {
            local.insert(local.end(), { at, to });
            Set(at + 8, count);
        }
        void Point(std::uint32_t at, std::uint32_t to) { global.insert(global.end(), { at, 1, to }); }
        void Class(std::uint32_t at, const char* name)
        {
            classes.insert(classes.end(), { at, 0, static_cast<std::uint32_t>(names.size()) });
            names += name;
            names += '\0';
        }
        std::vector<std::byte> Build() const
        {
            std::vector<std::byte> file(0xC0);
            const auto put = [&](std::size_t at, std::uint32_t value) { std::memcpy(file.data() + at, &value, 4); };
            const auto append = [&](const void* from, std::size_t size) {
                const auto* bytes = static_cast<const std::byte*>(from);
                file.insert(file.end(), bytes, bytes + size);
            };
            put(0, 0x57E0E057);
            put(4, 0x10C0C010);
            put(12, 11);
            put(16, 0x0108);
            put(20, 2);
            std::memcpy(file.data() + 0x40, "__classnames__", 14);
            std::memcpy(file.data() + 0x80, "__data__", 8);
            put(0x40 + 20, 0xC0);
            append(names.data(), names.size());
            put(0x80 + 20, static_cast<std::uint32_t>(file.size()));
            auto end = static_cast<std::uint32_t>(data.size());
            append(data.data(), data.size());
            std::size_t field = 0x80 + 24;
            for (const auto* list : { &local, &global, &classes }) {
                put(field, end);
                field += 4;
                append(list->data(), list->size() * 4);
                end += static_cast<std::uint32_t>(list->size() * 4);
            }
            put(field, end);
            return file;
        }
    };

    bool Near(const std::array<float, 3>& a, float x, float y, float z)
    {
        return std::fabs(a[0] - x) < 0.01F && std::fabs(a[1] - y) < 0.01F && std::fabs(a[2] - z) < 0.01F;
    }

    Builder Bodies(std::uint32_t count)
    {
        Builder b;
        b.Class(0, "hknpPhysicsSystemData");
        b.Array(0x40, 0x80, count);
        return b;
    }

    std::uint32_t Packed(std::uint32_t x, std::uint32_t y, std::uint32_t z) { return x | y << 11 | z << 22; }

    // One section: a quad and a triangle of its own vertices, a hull and a capsule.
    Builder Mesh()
    {
        auto b = Bodies(1);
        b.Set<std::uint8_t>(0x80 + 0x14, 0x81);  // the upper bit is no part of the layer
        b.Point(0x80, 0x100);
        b.Class(0x100, "hknpCompressedMeshShape");
        b.Set(0x114, 0.25F);
        b.Point(0x160, 0x200);
        b.Class(0x200, "hknpCompressedMeshShapeData");
        b.Vector(0x220, 0, 0, 0);
        b.Vector(0x230, 100, 100, 100);
        b.Array(0x250, 0x300, 1);
        b.Array(0x260, 0x400, 5);
        b.Array(0x270, 0x440, 6);
        b.Array(0x280, 0x480, 4);
        b.Array(0x290, 0x4C0, 3);
        b.Vector(0x310, 0, 0, 0);
        b.Vector(0x320, 10, 20, 30);
        b.Vector(0x330, 1, 2, 3);
        b.Vector(0x33C, 1, 1, 1);
        b.Set<std::uint32_t>(0x350, 5);
        b.Set<std::uint8_t>(0x358, 4);
        const std::uint8_t parts[20]{ 0, 1, 2, 3, 0, 1, 2, 2, 0xDE, 0xAD, 0xDE, 0xAD, 4, 0, 0, 0, 8, 1, 1, 1 };
        std::memcpy(b.data.data() + 0x400, parts, sizeof parts);
        // Three points with a radius of 0.5; two without one: the mesh's.
        const std::uint16_t indices[6]{ 3 << 8 | 0x52, 0, 0x3F00, 0, 2 << 8 | 0x11, 2 };
        std::memcpy(b.data.data() + 0x440, indices, sizeof indices);
        const std::uint32_t own[4]{ Packed(0, 0, 0), Packed(5, 0, 0), Packed(5, 5, 0), Packed(0, 5, 0) };
        std::memcpy(b.data.data() + 0x480, own, sizeof own);
        const std::uint32_t shared[6]{ Packed(0, 0, 0), Packed(2047, 0, 0), Packed(0, 2047, 1023), 0,
            Packed(0, 0, 0), Packed(2047, 2047, 1023) };
        std::memcpy(b.data.data() + 0x4C0, shared, sizeof shared);
        return b;
    }

    bool Refused(const Builder& builder)
    {
        std::map<std::string, std::uint32_t> unread;
        const auto file = builder.Build();
        try {
            (void)HavokPackfile(file).ReadBody(0, unread);
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    }
}

int main()
{
    std::map<std::string, std::uint32_t> unread;
    {
        const auto file = Mesh().Build();
        const auto body = HavokPackfile(file).ReadBody(0, unread);
        Check(body.layer == 1, "layer");
        Check(body.pieces.size() == 5, "a quad, a triangle, a hull and a capsule");
        if (body.pieces.size() == 5) {
            const auto& p = body.pieces;
            Check(Near(p[0].points[1], 6, 2, 3) && Near(p[1].points[2], 1, 7, 3), "own vertices");
            Check(p[0].radius == 0.25F, "radius of the mesh");
            Check(p[3].points.size() == 3 && p[3].radius == 0.5F, "a hull with its own radius");
            Check(Near(p[3].points[1], 10, 0, 0) && Near(p[3].points[2], 0, 20, 30), "a hull in the box of its section");
            Check(p[4].points.size() == 2 && p[4].radius == 0.25F && Near(p[4].points[1], 10, 20, 30),
                "a capsule without a radius of its own");
        }
    }
    {
        // A compound that moves and scales a scaled hull and holds a capsule and a sphere.
        auto b = Bodies(2);
        b.Point(0x80, 0x200);
        b.Class(0x200, "hknpDynamicCompoundShape");
        b.Array(0x260, 0x300, 3);
        const std::uint32_t shapes[3]{ 0x500, 0x600, 0x700 };
        for (std::uint32_t i = 0; i < 3; ++i) {
            const std::uint32_t at = 0x300 + 0x80 * i;
            b.Vector(at, 0, 1, 0);  // x goes to y, y to -x
            b.Vector(at + 16, -1, 0, 0);
            b.Vector(at + 32, 0, 0, 1);
            b.Vector(at + 48, 100, 0, 0);
            b.Vector(at + 64, 2, 1, 1);
            b.Point(at + 0x50, shapes[i]);
        }
        b.Class(0x500, "hknpScaledConvexShape");
        b.Point(0x530, 0x800);
        b.Vector(0x540, 3, 1, 1);
        b.Vector(0x550, 0, 0, 7);
        b.Class(0x800, "hknpConvexPolytopeShape");
        b.Set<std::uint16_t>(0x830, 1);
        b.Set<std::uint16_t>(0x832, 0x20);
        b.Vector(0x850, 1, 5, 0);
        b.Class(0x600, "hknpCapsuleShape");
        b.Set(0x614, 2.0F);
        b.Vector(0x650, 0, 0, 0);
        b.Vector(0x660, 1, 0, 0);
        b.Class(0x700, "hknpSphereShape");
        b.Vector(0x740, 0, 1, 0);
        b.Point(0xE0, 0x900);
        b.Class(0x900, "hknpNewShape");
        const auto file = b.Build();
        const HavokPackfile havok(file);
        const auto body = havok.ReadBody(0, unread);
        Check(body.pieces.size() == 3 && unread.empty(), "a compound");
        if (body.pieces.size() == 3) {
            Check(Near(body.pieces[0].points[0], 95, 6, 7), "scaled, moved, scaled, turned, moved");
            Check(Near(body.pieces[1].points[1], 100, 2, 0) && body.pieces[1].radius == 2.0F, "a capsule in it");
            Check(Near(body.pieces[2].points[0], 99, 0, 0), "a sphere in it");
        }
        Check(havok.ReadBody(1, unread).pieces.empty() && unread["hknpNewShape"] == 1, "an unknown shape is counted");
    }
    auto bad = Mesh();
    bad.Set<std::uint16_t>(0x442, 9);
    Check(Refused(bad), "a hull past the vertices is refused");
    bad = Mesh();
    bad.Set<std::uint8_t>(0x440, 0x57);
    Check(Refused(bad), "an unknown kind of piece is refused");
    bad = Mesh();
    bad.Set<std::uint32_t>(0x258, 1u << 30);
    Check(Refused(bad), "an array past the end is refused");
    bad = Mesh();
    bad.Set(0x114, std::nanf(""));
    Check(Refused(bad), "a radius that is no number is refused");
    const auto whole = Mesh().Build();
    for (std::size_t size = 0; size < whole.size(); size += 37) {
        try {
            (void)HavokPackfile(std::span(whole).first(size)).ReadBody(0, unread);
        } catch (const std::runtime_error&) {
        }
    }
    return failures != 0;
}
