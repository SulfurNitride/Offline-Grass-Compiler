#include "HavokPackfile.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t kNone = 0xFFFFFFFFu;

        [[noreturn]] void Damaged(const char* what)
        {
            throw std::runtime_error(std::string("collision data: ") + what);
        }

        template <class T>
        [[nodiscard]] T Load(std::span<const std::byte> bytes, std::size_t offset)
        {
            if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) Damaged("cut off");
            T value;
            std::memcpy(&value, bytes.data() + offset, sizeof value);
            return value;
        }

        [[nodiscard]] std::span<const std::byte> Part(std::span<const std::byte> bytes,
            std::size_t offset, std::size_t size)
        {
            if (offset > bytes.size() || size > bytes.size() - offset) Damaged("cut off");
            return bytes.subspan(offset, size);
        }
    }

    HavokPackfile::HavokPackfile(std::span<const std::byte> bytes)
    {
        if (Load<std::uint32_t>(bytes, 0) != 0x57E0E057u || Load<std::uint32_t>(bytes, 4) != 0x10C0C010u ||
            Load<std::uint32_t>(bytes, 12) != 11u || Load<std::uint8_t>(bytes, 16) != 8 ||
            Load<std::uint8_t>(bytes, 17) != 1) {
            Damaged("not a 64-bit Havok 2014 packfile");
        }
        const auto sections = Load<std::uint32_t>(bytes, 20);
        if (sections > 16) Damaged("too many sections");
        std::size_t header = 0x40u + Load<std::uint16_t>(bytes, 0x3E);
        std::size_t names = 0, start = 0;
        std::array<std::uint32_t, 5> parts{};  // local, global, virtual fixups, exports, imports
        std::uint32_t dataSection = kNone;
        for (std::uint32_t i = 0; i < sections; ++i, header += 0x40) {
            const auto tag = Part(bytes, header, 0x40);
            const std::string_view name(reinterpret_cast<const char*>(tag.data()), 16);
            const auto offset = Load<std::uint32_t>(tag, 20);
            if (name.starts_with("__classnames__")) names = offset;
            if (name.starts_with("__data__")) {
                dataSection = i;
                start = offset;
                for (std::size_t k = 0; k < parts.size(); ++k) {
                    parts[k] = Load<std::uint32_t>(tag, 24 + 4 * k);
                }
            }
        }
        if (dataSection == kNone || names == 0) Damaged("a section is missing");
        if (parts[1] < parts[0] || parts[2] < parts[1] || parts[3] < parts[2]) Damaged("bad fixups");
        data_ = Part(bytes, start, parts[0]);
        const auto locals = Part(bytes, start + parts[0], parts[1] - parts[0]);
        for (std::size_t at = 0; at + 8 <= locals.size(); at += 8) {
            const auto from = Load<std::uint32_t>(locals, at);
            if (from != kNone) local_[from] = Load<std::uint32_t>(locals, at + 4);
        }
        const auto globals = Part(bytes, start + parts[1], parts[2] - parts[1]);
        for (std::size_t at = 0; at + 12 <= globals.size(); at += 12) {
            const auto from = Load<std::uint32_t>(globals, at);
            if (from == kNone) continue;
            if (Load<std::uint32_t>(globals, at + 4) != dataSection) Damaged("a pointer to another section");
            global_[from] = Load<std::uint32_t>(globals, at + 8);
        }
        const auto virtuals = Part(bytes, start + parts[2], parts[3] - parts[2]);
        std::size_t systems = 0;
        for (std::size_t at = 0; at + 12 <= virtuals.size(); at += 12) {
            const auto from = Load<std::uint32_t>(virtuals, at);
            if (from == kNone) continue;
            const auto rest = Part(bytes, names, bytes.size() - names)
                .subspan(std::min<std::size_t>(Load<std::uint32_t>(virtuals, at + 8), bytes.size() - names));
            const void* end = rest.empty() ? nullptr : std::memchr(rest.data(), 0, rest.size());
            if (end == nullptr) Damaged("a class name is cut off");
            const auto* text = reinterpret_cast<const char*>(rest.data());
            const std::string_view name(text, std::size_t(static_cast<const char*>(end) - text));
            classes_[from] = name;
            if (name == "hknpPhysicsSystemData") {
                system_ = from;
                ++systems;
            }
        }
        if (systems != 1) Damaged("not one physics system");
    }

    template <class T>
    T HavokPackfile::At(std::size_t offset) const
    {
        return Load<T>(data_, offset);
    }

    std::array<float, 3> HavokPackfile::Vector(std::size_t offset) const
    {
        return { At<float>(offset), At<float>(offset + 4), At<float>(offset + 8) };
    }

    HavokPackfile::Array HavokPackfile::ArrayAt(std::size_t offset, std::size_t elementSize) const
    {
        const auto count = At<std::uint32_t>(offset + 8);
        if (count == 0) return {};
        const auto start = local_.find(std::uint32_t(offset));
        if (start == local_.end()) Damaged("an array without data");
        (void)Part(data_, start->second, std::size_t(count) * elementSize);
        return { start->second, count };
    }

    HavokPackfile::Body HavokPackfile::ReadBody(std::uint32_t number,
        std::map<std::string, std::uint32_t>& unsupported) const
    {
        const auto bodies = ArrayAt(system_ + 0x40, 0x60);
        if (number >= bodies.count) Damaged("a body that is not there");
        const std::size_t at = bodies.offset + 0x60u * std::size_t(number);
        Body body;
        // Its position and rotation here are not used: the node places it.
        body.layer = At<std::uint8_t>(at + 0x14) & 0x7F;
        const auto shape = global_.find(std::uint32_t(at));
        if (shape == global_.end()) {
            ++unsupported["<body without a shape>"];
            return body;
        }
        Shape(shape->second, {}, 0, body, unsupported);
        for (const auto& piece : body.pieces) {
            if (!std::isfinite(piece.radius) || piece.radius < 0) Damaged("a bad radius");
            for (const auto& point : piece.points) {
                for (const float value : point) {
                    if (!std::isfinite(value)) Damaged("a point that is no number");
                }
            }
        }
        return body;
    }

    void HavokPackfile::Shape(std::size_t offset, const Affine& place, int depth, Body& body,
        std::map<std::string, std::uint32_t>& unsupported) const
    {
        if (depth > 16) Damaged("shapes nested too deep");
        const auto found = classes_.find(std::uint32_t(offset));
        const std::string_view type = found == classes_.end() ? "<no class>" : found->second;
        const auto apply = [&place](const std::array<float, 3>& p) {
            std::array<float, 3> result{};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                result[axis] = place.columns[0][axis] * p[0] + place.columns[1][axis] * p[1] +
                    place.columns[2][axis] * p[2] + place.columns[3][axis];
            }
            return result;
        };
        // `scale` and `move` within `place`.
        const auto inside = [&](const Affine& next, const std::array<float, 3>& scale) {
            Affine result;
            for (std::size_t column = 0; column < 4; ++column) {
                auto way = next.columns[column];
                if (column < 3) {
                    for (float& value : way) value *= scale[column];
                }
                const auto moved = apply(way);
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    result.columns[column][axis] =
                        column < 3 ? moved[axis] - place.columns[3][axis] : moved[axis];
                }
            }
            return result;
        };
        const auto child = [&](std::size_t pointer) {
            const auto target = global_.find(std::uint32_t(pointer));
            return target == global_.end() ? kNone : target->second;
        };
        if (type == "hknpCompressedMeshShape") {
            Mesh(offset, place, body);
        } else if (type == "hknpConvexPolytopeShape" || type == "hknpConvexShape") {
            HavokPiece piece;
            piece.radius = At<float>(offset + 0x14);
            const std::size_t count = At<std::uint16_t>(offset + 0x30);
            const std::size_t first = offset + 0x30 + At<std::uint16_t>(offset + 0x32);
            for (std::size_t i = 0; i < count; ++i) piece.points.push_back(apply(Vector(first + 16 * i)));
            if (count != 0) body.pieces.push_back(std::move(piece));
        } else if (type == "hknpSphereShape") {
            body.pieces.push_back({ { apply(Vector(offset + 0x40)) }, At<float>(offset + 0x14) });
        } else if (type == "hknpCapsuleShape") {
            body.pieces.push_back({ { apply(Vector(offset + 0x50)), apply(Vector(offset + 0x60)) },
                At<float>(offset + 0x14) });
        } else if (type == "hknpScaledConvexShape") {
            const auto target = child(offset + 0x30);
            if (target == kNone) Damaged("a scaled shape without its shape");
            Affine move;
            move.columns[3] = Vector(offset + 0x50);
            Shape(target, inside(move, Vector(offset + 0x40)), depth + 1, body, unsupported);
        } else if (type == "hknpDynamicCompoundShape" || type == "hknpStaticCompoundShape") {
            const auto parts = ArrayAt(offset + 0x60, 0x80);
            for (std::size_t i = 0; i < parts.count; ++i) {
                const std::size_t part = parts.offset + 0x80 * i;
                const auto target = child(part + 0x50);
                if (target == kNone) continue;  // a free place in the list
                Affine move;
                for (std::size_t column = 0; column < 4; ++column) {
                    move.columns[column] = Vector(part + 16 * column);
                }
                Shape(target, inside(move, Vector(part + 0x40)), depth + 1, body, unsupported);
            }
        } else {
            ++unsupported[std::string(type)];
        }
    }

    void HavokPackfile::Mesh(std::size_t shape, const Affine& place, Body& body) const
    {
        const auto target = global_.find(std::uint32_t(shape + 0x60));
        if (target == global_.end()) Damaged("a mesh without data");
        const std::size_t mesh = target->second;
        const float radius = At<float>(shape + 0x14);
        const auto low = Vector(mesh + 0x20), high = Vector(mesh + 0x30);
        const auto sections = ArrayAt(mesh + 0x50, 0x60), primitives = ArrayAt(mesh + 0x60, 4),
                   indices = ArrayAt(mesh + 0x70, 2), packed = ArrayAt(mesh + 0x80, 4),
                   shared = ArrayAt(mesh + 0x90, 8);
        const auto apply = [&place](const std::array<float, 3>& p) {
            std::array<float, 3> result{};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                result[axis] = place.columns[0][axis] * p[0] + place.columns[1][axis] * p[1] +
                    place.columns[2][axis] * p[2] + place.columns[3][axis];
            }
            return result;
        };
        const auto index = [&](std::size_t number) {
            if (number >= indices.count) Damaged("a mesh index that is not there");
            return At<std::uint16_t>(indices.offset + 2 * number);
        };
        const auto steps = [](std::uint32_t v) {
            return std::array<float, 3>{ float(v & 2047u), float(v >> 11 & 2047u), float(v >> 22) };
        };
        for (std::size_t s = 0; s < sections.count; ++s) {
            const std::size_t section = sections.offset + 0x60 * s;
            const auto boxLow = Vector(section + 0x10), boxHigh = Vector(section + 0x20);
            const auto offset = Vector(section + 0x30), scale = Vector(section + 0x3C);
            const std::size_t firstPacked = At<std::uint32_t>(section + 0x48);
            const std::size_t firstIndex = At<std::uint32_t>(section + 0x4C) >> 8;
            const auto run = At<std::uint32_t>(section + 0x50);
            const std::size_t own = At<std::uint8_t>(section + 0x58);
            const auto vertex = [&](std::uint8_t number) {
                std::array<float, 3> point{};
                if (number < own) {
                    if (firstPacked + number >= packed.count) Damaged("a mesh vertex that is not there");
                    const auto step = steps(At<std::uint32_t>(packed.offset + 4 * (firstPacked + number)));
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        point[axis] = offset[axis] + step[axis] * scale[axis];
                    }
                } else {
                    const std::size_t at = index(firstIndex + number - own);
                    if (at >= shared.count) Damaged("a mesh vertex that is not there");
                    const auto v = At<std::uint64_t>(shared.offset + 8 * at);
                    const std::array<double, 3> share{ double(v & 0x1FFFFF) / 0x1FFFFF,
                        double(v >> 21 & 0x1FFFFF) / 0x1FFFFF, double(v >> 42) / 0x3FFFFF };
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        point[axis] = float(low[axis] + share[axis] * (double(high[axis]) - low[axis]));
                    }
                }
                return apply(point);
            };
            for (std::size_t p = run >> 8; p < (run >> 8) + (run & 255u); ++p) {
                if (p >= primitives.count) Damaged("a mesh part that is not there");
                std::array<std::uint8_t, 4> v{};
                std::memcpy(v.data(), Part(data_, primitives.offset + 4 * p, 4).data(), 4);
                if (v == std::array<std::uint8_t, 4>{ 0xDE, 0xAD, 0xDE, 0xAD }) continue;
                if (v[1] == v[2] && v[2] == v[3]) {
                    // Not a triangle but a convex piece: count << 8 | kind, where its
                    // points start and, with kind & 0x40, the upper half of its
                    // radius. 0x50 is a sphere, 0x51 a capsule, 0x52 and 0x12 a hull.
                    if (v[0] < own) Damaged("a convex piece without a header");
                    const std::size_t header = firstIndex + v[0] - own;
                    const auto word = index(header);
                    if ((word & 0xBF) != 0x10 && (word & 0xBF) != 0x11 && (word & 0xBF) != 0x12) {
                        Damaged("a convex piece of an unknown kind");
                    }
                    const std::size_t count = word >> 8;
                    const std::size_t first = index(header + 1);
                    HavokPiece piece;
                    piece.radius = (word & 0x40) == 0 ? radius :
                        std::bit_cast<float>(std::uint32_t(index(header + 2)) << 16);
                    if (count == 0 || first + (count + 1) / 2 > shared.count) {
                        Damaged("a convex piece outside the mesh");
                    }
                    for (std::size_t i = 0; i < count; ++i) {
                        const auto step = steps(At<std::uint32_t>(shared.offset + 8 * first + 4 * i));
                        std::array<float, 3> point{};
                        for (std::size_t axis = 0; axis < 3; ++axis) {
                            point[axis] = boxLow[axis] + step[axis] / (axis == 2 ? 1023.0F : 2047.0F) *
                                (boxHigh[axis] - boxLow[axis]);
                        }
                        piece.points.push_back(apply(point));
                    }
                    body.pieces.push_back(std::move(piece));
                    continue;
                }
                const auto a = vertex(v[0]), b = vertex(v[1]), c = vertex(v[2]);
                body.pieces.push_back({ { a, b, c }, radius });
                if (v[2] != v[3]) body.pieces.push_back({ { a, c, vertex(v[3]) }, radius });
            }
        }
    }
}
