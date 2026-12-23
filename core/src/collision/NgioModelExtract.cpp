// The collision shapes of one NIF, as NGIO's checks see them.
#include "HavokPackfile.h"
#include "NgioGeometry.h"

#include "ogc/nif/NifBlockDirectory.h"
#include "ogc/nif/NifCompressedMeshData.h"
#include "ogc/nif/NifCompressedMeshGeometry.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <span>
#include <string_view>

namespace ogc
{
    namespace
    {
        // Little-endian reads inside one block.
        class Reader
        {
        public:
            explicit Reader(std::span<const std::byte> bytes) noexcept
                : bytes_(bytes)
            {
            }

            template <typename T>
            [[nodiscard]] bool At(std::size_t offset, T& value) const noexcept
            {
                if (offset > bytes_.size() || bytes_.size() - offset < sizeof(T)) {
                    return false;
                }
                std::memcpy(&value, bytes_.data() + offset, sizeof(T));
                return true;
            }

            [[nodiscard]] bool Vec(std::size_t offset, Vec3& value) const noexcept
            {
                return At(offset, value[0]) && At(offset + 4, value[1]) &&
                    At(offset + 8, value[2]) && std::isfinite(value[0]) &&
                    std::isfinite(value[1]) && std::isfinite(value[2]);
            }

            [[nodiscard]] std::size_t Size() const noexcept { return bytes_.size(); }

        private:
            std::span<const std::byte> bytes_;
        };

        [[nodiscard]] float HalfToFloat(std::uint16_t half) noexcept
        {
            const std::uint32_t sign = (half & 0x8000u) << 16u;
            const std::uint32_t exponent = (half >> 10u) & 0x1Fu;
            const std::uint32_t mantissa = half & 0x3FFu;
            if (exponent == 0u) {
                const float value = std::ldexp(static_cast<float>(mantissa), -24);
                return sign ? -value : value;
            }
            if (exponent == 31u) {
                return std::numeric_limits<float>::quiet_NaN();
            }
            const std::uint32_t bits =
                sign | ((exponent + 112u) << 23u) | (mantissa << 13u);
            return std::bit_cast<float>(bits);
        }

        [[nodiscard]] NgioTransform FromQuaternion(
            const Vec3& translation,
            float x,
            float y,
            float z,
            float w) noexcept
        {
            NgioTransform result;
            const float n = std::sqrt(x * x + y * y + z * z + w * w);
            if (n > 0.0F) {
                x /= n;
                y /= n;
                z /= n;
                w /= n;
            }
            result.rotation = { {
                { 1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w) },
                { 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w) },
                { 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y) },
            } };
            result.translation = translation;
            return result;
        }

        // How the games' files differ.
        struct Layout
        {
            float havokToGame{};
            // Up to stream 34 a node lists its properties before its collision
            // object (nif.xml).
            bool propertyList{};
            // Oblivion: names are in the block, a node has 16 bits of flags, and
            // the older forms of the strip shapes.
            bool oblivion{};
        };

        class Extractor
        {
        public:
            Extractor(
                const NifBlockDirectory& directory,
                NgioModelCollision& out,
                const Layout& layout)
                : directory_(directory), out_(out), havokToGame_(layout.havokToGame),
                  oblivion_(layout.oblivion)
            {
            }

            void Body(std::uint32_t bodyIndex, const NgioTransform& node)
            {
                const auto view = directory_.Block(bodyIndex);
                if (!view) {
                    ++out_.unsupported["<bad body reference>"];
                    return;
                }
                if (view->type != "bhkRigidBody" && view->type != "bhkRigidBodyT") {
                    ++out_.unsupported[std::string(view->type)];
                    return;
                }
                const Reader reader(view->bytes);
                std::uint32_t shape{};
                std::uint8_t layer{};
                if (!reader.At(0, shape) || !reader.At(4, layer)) {
                    ++out_.unsupported["<truncated rigid body>"];
                    return;
                }
                NgioTransform transform = node;
                if (view->type == "bhkRigidBodyT") {
                    Vec3 translation{};
                    float q[4]{};
                    if (!reader.Vec(52, translation) || !reader.At(68, q[0]) ||
                        !reader.At(72, q[1]) || !reader.At(76, q[2]) ||
                        !reader.At(80, q[3])) {
                        ++out_.unsupported["<truncated rigid body>"];
                        return;
                    }
                    transform = node.Compose(FromQuaternion(
                        Mul(translation, havokToGame_), q[0], q[1], q[2], q[3]));
                }
                ++out_.bodies;
                Shape(shape, transform, layer, 0);
            }

            // Fallout 4: a body of a Havok file inside the NIF.
            void PackfileBody(std::uint32_t block, std::uint32_t number, const NgioTransform& node)
            {
                const auto view = directory_.Block(block);
                if (!view || view->type != "bhkPhysicsSystem" || view->bytes.size() < 4) {
                    ++out_.unsupported[view ? std::string(view->type) : "<bad body reference>"];
                    return;
                }
                try {
                    auto& file = packfiles_[block];
                    if (!file) file = std::make_unique<HavokPackfile>(view->bytes.subspan(4));
                    const auto body = file->ReadBody(number, out_.unsupported);
                    ++out_.bodies;
                    std::vector<Vec3> points;
                    for (const auto& piece : body.pieces) {
                        points.clear();
                        for (const auto& point : piece.points) points.push_back(Mul(point, havokToGame_));
                        Piece(points, piece.radius * havokToGame_, node, body.layer, piece.points);
                    }
                } catch (const std::runtime_error& error) {
                    ++out_.unsupported[error.what()];
                }
            }

        private:
            void Piece(std::span<const Vec3> local, float radius,
                const NgioTransform& transform, std::uint8_t layer,
                std::span<const Vec3> havokLocal = {})
            {
                for (std::size_t i = 0; i < local.size(); ++i) {
                    out_.localPoints.push_back(i < havokLocal.size() ? havokLocal[i] : Mul(local[i], 1.0F / havokToGame_));
                }
                if (out_.nodeRotations.empty() || out_.nodeRotations.back() != transform.rotation) {
                    out_.nodeRotations.push_back(transform.rotation);
                }
                out_.pieceNode.push_back(static_cast<std::uint32_t>(out_.nodeRotations.size() - 1));
                out_.pieceKind.push_back(kind_);
                NgioConvexPiece piece;
                piece.firstPoint = static_cast<std::uint32_t>(out_.points.size());
                piece.pointCount = static_cast<std::uint16_t>(local.size());
                piece.layer = layer;
                piece.radius = radius * transform.scale;
                piece.bounds = EmptyBox();
                for (const auto& point : local) {
                    const auto world = transform.Apply(point);
                    out_.points.push_back(world);
                    Grow(piece.bounds, world, piece.radius);
                }
                out_.pieces.push_back(piece);
            }

            void Shape(std::uint32_t index, const NgioTransform& transform,
                std::uint8_t layer, int depth)
            {
                if (depth > 32) {
                    ++out_.unsupported["<shape depth>"];
                    return;
                }
                const auto view = directory_.Block(index);
                if (!view) {
                    ++out_.unsupported["<bad shape reference>"];
                    return;
                }
                const Reader reader(view->bytes);
                const std::string_view type = view->type;
                const float k = havokToGame_;
                if (type == "bhkMoppBvTreeShape") {
                    std::uint32_t child{};
                    if (reader.At(0, child)) {
                        Shape(child, transform, layer, depth + 1);
                    }
                    return;
                }
                if (type == "bhkListShape" || type == "bhkConvexListShape") {
                    std::uint32_t count{};
                    if (!reader.At(0, count) || count > 65536u) {
                        ++out_.unsupported["<bad list>"];
                        return;
                    }
                    for (std::uint32_t child = 0; child < count; ++child) {
                        std::uint32_t reference{};
                        if (reader.At(4 + 4 * child, reference)) {
                            Shape(reference, transform, layer, depth + 1);
                        }
                    }
                    return;
                }
                if (type == "bhkTransformShape" || type == "bhkConvexTransformShape") {
                    std::uint32_t child{};
                    float m[16]{};
                    bool ok = reader.At(0, child);
                    for (int i = 0; i < 16 && ok; ++i) {
                        ok = reader.At(20 + 4 * i, m[i]);
                    }
                    if (!ok) {
                        ++out_.unsupported["<truncated transform>"];
                        return;
                    }
                    // hkTransform as four column vectors: three rotation
                    // columns, then the translation.
                    NgioTransform local;
                    for (int row = 0; row < 3; ++row) {
                        for (int column = 0; column < 3; ++column) {
                            local.rotation[row][column] = m[column * 4 + row];
                        }
                    }
                    local.translation = { m[12] * k, m[13] * k, m[14] * k };
                    Shape(child, transform.Compose(local), layer, depth + 1);
                    return;
                }
                float radius{};
                if (type == "bhkSphereShape") {
                    if (!reader.At(4, radius)) {
                        return;
                    }
                    const Vec3 centre{};
                    Piece({ &centre, 1 }, radius * k, transform, layer);
                    return;
                }
                if (type == "bhkBoxShape") {
                    Vec3 half{};
                    if (!reader.At(4, radius) || !reader.Vec(16, half)) {
                        return;
                    }
                    std::array<Vec3, 8> corners{};
                    for (int i = 0; i < 8; ++i) {
                        corners[i] = {
                            (i & 1 ? half[0] : -half[0]) * k,
                            (i & 2 ? half[1] : -half[1]) * k,
                            (i & 4 ? half[2] : -half[2]) * k,
                        };
                    }
                    Piece(corners, radius * k, transform, layer);
                    return;
                }
                if (type == "bhkCapsuleShape") {
                    Vec3 a{};
                    Vec3 b{};
                    if (!reader.At(4, radius) || !reader.Vec(16, a) || !reader.Vec(32, b)) {
                        return;
                    }
                    const std::array<Vec3, 2> ends{ Mul(a, k), Mul(b, k) };
                    Piece(ends, radius * k, transform, layer);
                    return;
                }
                if (type == "bhkCylinderShape") {
                    Vec3 a{};
                    Vec3 b{};
                    float cylinder{};
                    if (!reader.At(4, radius) || !reader.Vec(16, a) ||
                        !reader.Vec(32, b) || !reader.At(48, cylinder)) {
                        return;
                    }
                    // Two discs of 12 points; the hull slightly undercuts
                    // the true cylinder (Inference: rare in statics).
                    const auto axis = Sub(b, a);
                    Vec3 u = std::abs(axis[0]) < 0.9F * std::sqrt(Dot(axis, axis)) ?
                        Cross(axis, Vec3{ 1, 0, 0 }) : Cross(axis, Vec3{ 0, 1, 0 });
                    const float ul = std::sqrt(Dot(u, u));
                    if (ul == 0.0F) {
                        return;
                    }
                    u = Mul(u, 1.0F / ul);
                    Vec3 v = Cross(axis, u);
                    v = Mul(v, 1.0F / std::sqrt(Dot(v, v)));
                    std::vector<Vec3> points;
                    for (int i = 0; i < 12; ++i) {
                        const float angle = static_cast<float>(i) * 0.5235988F;
                        // Double sin/cos, rounded: the same on every runtime.
                        const auto offset = Add(
                            Mul(u, static_cast<float>(std::cos(static_cast<double>(angle))) * cylinder),
                            Mul(v, static_cast<float>(std::sin(static_cast<double>(angle))) * cylinder));
                        points.push_back(Mul(Add(a, offset), k));
                        points.push_back(Mul(Add(b, offset), k));
                    }
                    Piece(points, radius * k, transform, layer);
                    return;
                }
                if (type == "bhkConvexVerticesShape") {
                    std::uint32_t count{};
                    if (!reader.At(4, radius) || !reader.At(32, count) ||
                        count == 0 || count > 65535u) {
                        ++out_.unsupported["<bad convex vertices>"];
                        return;
                    }
                    std::vector<Vec3> points(count);
                    for (std::uint32_t i = 0; i < count; ++i) {
                        if (!reader.Vec(36 + 16 * i, points[i])) {
                            ++out_.unsupported["<bad convex vertices>"];
                            return;
                        }
                        points[i] = Mul(points[i], k);
                    }
                    Piece(points, radius * k, transform, layer);
                    return;
                }
                if (type == "bhkCompressedMeshShape") {
                    std::uint32_t data{};
                    if (!reader.At(8, radius) || !reader.At(52, data)) {
                        return;
                    }
                    NifCompressedMeshDataRecord record;
                    const auto status = DecodeSseCompressedMeshDataBlock(
                        directory_, data, record, 256u * 1024u * 1024u);
                    if (status != NifMeshDataStatus::ready) {
                        ++out_.unsupported["<compressed mesh data>"];
                        return;
                    }
                    const auto geometry = DecodeNifCompressedMeshLocalGeometry(
                        record, index);
                    if (!geometry && geometry.triangles.empty()) {
                        ++out_.unsupported["<compressed mesh geometry: " +
                            geometry.error.substr(0, 40) + ">"];
                        return;
                    }
                    std::size_t ordinal = 0;
                    std::size_t chunk = 0;
                    std::size_t chunkEnd = record.bigTriangles.size();
                    const auto chunkTriangles = [&](std::size_t c) {
                        std::size_t n = 0;
                        std::size_t used = 0;
                        for (const auto length : record.chunks[c].strips) {
                            n += length >= 2 ? length - 2u : 0u;
                            used += length;
                        }
                        return n + (record.chunks[c].indices.size() - used) / 3u;
                    };
                    for (const auto& triangle : geometry.triangles) {
                        if (ordinal < record.bigTriangles.size()) {
                            kind_ = 1;
                        } else {
                            while (chunk < record.chunks.size() && ordinal >= chunkEnd + chunkTriangles(chunk)) {
                                chunkEnd += chunkTriangles(chunk);
                                ++chunk;
                            }
                            kind_ = chunk < record.chunks.size() && record.chunks[chunk].transformIndex != 0xFFFFu ? 3 : 2;
                            // Research: +10 for an odd strip step, +20 for a list triangle.
                            if (chunk < record.chunks.size()) {
                                std::size_t local = ordinal - chunkEnd;
                                bool listed = true;
                                for (const auto length : record.chunks[chunk].strips) {
                                    const std::size_t n = length >= 2 ? length - 2u : 0u;
                                    if (local < n) {
                                        kind_ = static_cast<std::uint8_t>(kind_ + ((local % 2u) ? 10 : 0));
                                        listed = false;
                                        break;
                                    }
                                    local -= n;
                                }
                                if (listed) kind_ = static_cast<std::uint8_t>(kind_ + 20);
                            }
                        }
                        ++ordinal;
                        const std::array<Vec3, 3> corners{
                            Mul(triangle.vertices[0], k),
                            Mul(triangle.vertices[1], k),
                            Mul(triangle.vertices[2], k),
                        };
                        Piece(corners, radius * k, transform, layer, triangle.vertices);
                    }
                    kind_ = 0;
                    return;
                }
                if (type == "bhkPackedNiTriStripsShape") {
                    std::uint32_t data{};
                    std::size_t offset = 0;
                    if (oblivion_) {
                        // The parts are listed here, not with the data.
                        std::uint16_t parts{};
                        if (!reader.At(0, parts)) {
                            return;
                        }
                        offset = 2 + 12u * parts;
                    }
                    if (!reader.At(offset + 8, radius) || !reader.At(offset + 52, data)) {
                        ++out_.unsupported["<bad packed strips shape>"];
                        return;
                    }
                    kind_ = 4;
                    PackedStrips(data, radius, transform, layer);
                    kind_ = 0;
                    return;
                }
                if (type == "bhkNiTriStripsShape") {
                    // nifly bhk.cpp:233-246 at 965a1da: material, radius,
                    // five unused words, growBy, scale (Vector4), then the
                    // NiTriStripsData references and their filters.
                    std::uint32_t count{};
                    if (!reader.At(4, radius) || !reader.At(48, count) || count > 4096u) {
                        ++out_.unsupported["<bad tri strips shape>"];
                        return;
                    }
                    for (std::uint32_t i = 0; i < count; ++i) {
                        std::uint32_t part{};
                        if (reader.At(52 + 4u * i, part)) {
                            kind_ = 5;
                            TriStrips(part, radius * k, transform, layer);
                            kind_ = 0;
                        }
                    }
                    return;
                }
                ++out_.unsupported[std::string(type)];
            }

            // NiTriStripsData (nifly Geometry.cpp:36-110, 2004, 2224-2245 at
            // 965a1da), 20.2.0.7 with stream > 34.
            void TriStrips(std::uint32_t index, float radius,
                const NgioTransform& transform, std::uint8_t layer)
            {
                const auto view = directory_.Block(index);
                if (!view || view->type != "NiTriStripsData") {
                    ++out_.unsupported["<tri strips data>"];
                    return;
                }
                const Reader reader(view->bytes);
                std::uint16_t vertexCount{};
                std::uint8_t hasVertices{};
                if (!reader.At(4, vertexCount) || !reader.At(8, hasVertices) || hasVertices == 0) {
                    ++out_.unsupported["<tri strips data>"];
                    return;
                }
                std::size_t offset = 9;
                std::vector<Vec3> points(vertexCount);
                for (std::uint16_t i = 0; i < vertexCount; ++i) {
                    if (!reader.Vec(offset, points[i])) {
                        ++out_.unsupported["<tri strips data>"];
                        return;
                    }
                    offset += 12;
                }
                std::uint16_t dataFlags{};
                std::uint8_t hasNormals{};
                if (!reader.At(offset, dataFlags) || !reader.At(offset + 6, hasNormals)) {
                    return;
                }
                // Data flags, material CRC (not Oblivion), has normals.
                if (oblivion_ && !reader.At(offset + 2, hasNormals)) {
                    return;
                }
                offset += oblivion_ ? 3 : 7;
                if (hasNormals != 0) {
                    offset += 12u * vertexCount;
                    if ((dataFlags & 0xF000u) != 0) {
                        offset += 24u * vertexCount;
                    }
                }
                offset += 16;  // bounding sphere
                std::uint8_t hasColors{};
                if (!reader.At(offset, hasColors)) {
                    return;
                }
                offset += 1 + (hasColors != 0 ? 16u * vertexCount : 0u);
                offset += 8u * vertexCount * (dataFlags & (oblivion_ ? 63u : 1u));
                // Consistency flags, additional data (20.0.0.4 on), triangles.
                offset += directory_.FileVersion() >= 0x14000004u ? 8 : 4;
                std::uint16_t stripCount{};
                if (!reader.At(offset, stripCount)) {
                    return;
                }
                offset += 2;
                std::vector<std::uint16_t> lengths(stripCount);
                for (auto& length : lengths) {
                    if (!reader.At(offset, length)) {
                        return;
                    }
                    offset += 2;
                }
                std::uint8_t hasPoints{};
                if (!reader.At(offset, hasPoints) || hasPoints == 0) {
                    return;
                }
                offset += 1;
                for (const auto length : lengths) {
                    std::uint16_t a{}, b{};
                    for (std::uint16_t j = 0; j < length; ++j) {
                        std::uint16_t c{};
                        if (!reader.At(offset, c)) {
                            return;
                        }
                        offset += 2;
                        if (j >= 2 && a != b && b != c && a != c &&
                            a < vertexCount && b < vertexCount && c < vertexCount) {
                            const std::array<Vec3, 3> corners{ points[a], points[b], points[c] };
                            Piece(corners, radius, transform, layer);
                        }
                        a = b;
                        b = c;
                    }
                }
            }

            void PackedStrips(std::uint32_t index, float radius,
                const NgioTransform& transform, std::uint8_t layer)
            {
                const auto view = directory_.Block(index);
                if (!view || view->type != "hkPackedNiTriStripsData") {
                    ++out_.unsupported["<packed strips data>"];
                    return;
                }
                const Reader reader(view->bytes);
                std::uint32_t triangles{};
                if (!reader.At(0, triangles) || triangles > 1u << 22u) {
                    return;
                }
                // Oblivion keeps a normal with each triangle.
                const std::size_t stride = oblivion_ ? 20 : 8;
                std::size_t offset = 4 + stride * triangles;
                std::uint32_t vertices{};
                std::uint8_t compressed{};
                if (!reader.At(offset, vertices) ||
                    (!oblivion_ && !reader.At(offset + 4, compressed)) ||
                    vertices > 1u << 22u) {
                    return;
                }
                offset += oblivion_ ? 4 : 5;
                std::vector<Vec3> points(vertices);
                for (std::uint32_t i = 0; i < vertices; ++i) {
                    if (compressed != 0) {
                        std::uint16_t h[3]{};
                        if (!reader.At(offset, h[0]) || !reader.At(offset + 2, h[1]) ||
                            !reader.At(offset + 4, h[2])) {
                            return;
                        }
                        points[i] = { HalfToFloat(h[0]), HalfToFloat(h[1]), HalfToFloat(h[2]) };
                        offset += 6;
                    } else {
                        if (!reader.Vec(offset, points[i])) {
                            return;
                        }
                        offset += 12;
                    }
                }
                const std::vector<Vec3> raw = points;
                for (auto& point : points) {
                    point = Mul(point, havokToGame_);
                }
                for (std::uint32_t t = 0; t < triangles; ++t) {
                    std::uint16_t v[3]{};
                    if (!reader.At(4 + stride * t, v[0]) || !reader.At(6 + stride * t, v[1]) ||
                        !reader.At(8 + stride * t, v[2])) {
                        return;
                    }
                    if (v[0] >= vertices || v[1] >= vertices || v[2] >= vertices) {
                        continue;
                    }
                    const std::array<Vec3, 3> corners{ points[v[0]], points[v[1]], points[v[2]] };
                    const std::array<Vec3, 3> rawCorners{ raw[v[0]], raw[v[1]], raw[v[2]] };
                    Piece(corners, radius * havokToGame_, transform, layer, rawCorners);
                }
            }

            const NifBlockDirectory& directory_;
            NgioModelCollision& out_;
            float havokToGame_{};
            bool oblivion_{};
            std::uint8_t kind_{};
            std::map<std::uint32_t, std::unique_ptr<HavokPackfile>> packfiles_;
        };


        NgioModelCollision Extract(const NifBlockDirectoryResult& directory,
            const Layout& layout)
        {
            NgioModelCollision model;
            if (!directory) {
                model.error = "block directory: " + directory.error;
                return model;
            }
            const auto& dir = directory.directory;
            Extractor extractor(dir, model, layout);
            // NiNode and its subclasses share the NiObjectNET/NiAVObject/NiNode
            // prefix that carries the transform, collision and children.
            static const std::array<std::string_view, 17> nodeTypes{
                "NiNode", "BSFadeNode", "BSLeafAnimNode", "BSTreeNode",
                "BSMultiBoundNode", "BSOrderedNode", "BSValueNode", "BSBlastNode",
                "BSDamageStage", "BSDebrisNode", "NiBillboardNode", "NiSwitchNode",
                "NiLODNode", "BSRangeNode", "NiBone", "NiSortAdjustNode",
                "BSMasterParticleSystem",
            };
            struct Visit
            {
                std::uint32_t block;
                NgioTransform world;
                int depth;
            };
            std::vector<Visit> stack;
            for (const auto root : dir.RootIndices()) {
                stack.push_back({ root, NgioTransform{}, 0 });
            }
            std::vector<std::uint8_t> seen(dir.Blocks().size());
            while (!stack.empty()) {
                const auto visit = stack.back();
                stack.pop_back();
                if (visit.block >= seen.size() || seen[visit.block] || visit.depth > 64) {
                    continue;
                }
                seen[visit.block] = 1;
                const auto view = dir.Block(visit.block);
                if (!view || std::find(nodeTypes.begin(), nodeTypes.end(), view->type) ==
                        nodeTypes.end()) {
                    continue;
                }
                const Reader reader(view->bytes);
                std::size_t offset = 4;
                std::uint32_t count{};
                if (layout.oblivion && reader.At(0, count) && count < reader.Size()) {
                    offset += count;  // the name itself
                }
                if (!reader.At(offset, count) || count > 4096u) {
                    ++model.unsupported["<bad node>"];
                    continue;
                }
                offset += 4 + 4u * count + 4 + (layout.oblivion ? 2 : 4);  // extra data, controller, flags
                NgioTransform local;
                float m[9]{};
                bool ok = reader.Vec(offset, local.translation);
                for (int i = 0; i < 9 && ok; ++i) {
                    ok = reader.At(offset + 12 + 4 * i, m[i]);
                }
                ok = ok && reader.At(offset + 48, local.scale);
                if (!ok) {
                    ++model.unsupported["<bad node>"];
                    continue;
                }
                for (int row = 0; row < 3; ++row) {
                    for (int column = 0; column < 3; ++column) {
                        local.rotation[row][column] = m[row * 3 + column];
                    }
                }
                offset += 52;
                if (layout.propertyList) {
                    if (!reader.At(offset, count) || count > 4096u) {
                        ++model.unsupported["<bad node>"];
                        continue;
                    }
                    offset += 4 + 4u * count;
                }
                std::uint32_t collision{};
                if (!reader.At(offset, collision)) {
                    ++model.unsupported["<bad node>"];
                    continue;
                }
                offset += 4;
                // The root's own transform is replaced by the reference's.
                const auto world = visit.depth == 0 ? NgioTransform{} : visit.world.Compose(local);
                if (collision != kNifNoReference) {
                    const auto object = dir.Block(collision);
                    if (object && (object->type == "bhkCollisionObject" ||
                            object->type == "bhkBlendCollisionObject")) {
                        std::uint32_t body{};
                        if (dir.FileVersion() < 0x0A010000u) {
                            // Shorter bodies and longer shapes; 8 models have them.
                            ++model.unsupported["collision of a 10.0.1 NIF"];
                        } else if (const Reader objectReader(object->bytes);
                                   objectReader.At(6, body)) {
                            extractor.Body(body, world);
                        }
                    } else if (object && object->type == "bhkNPCollisionObject") {
                        // Its node, flags, the system, the number of the body in it.
                        const Reader objectReader(object->bytes);
                        std::uint32_t system{}, body{};
                        if (objectReader.At(6, system) && objectReader.At(10, body)) {
                            extractor.PackfileBody(system, body, world);
                        } else {
                            ++model.unsupported["<truncated collision object>"];
                        }
                    } else if (object) {
                        ++model.unsupported[std::string(object->type)];
                    }
                }
                if (!reader.At(offset, count) || count > 65536u) {
                    continue;
                }
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::uint32_t child{};
                    if (reader.At(offset + 4 + 4u * i, child) && child != kNifNoReference) {
                        stack.push_back({ child, world, visit.depth + 1 });
                    }
                }
            }
            BuildBvh(model);
            return model;
        }
    }

    NgioModelCollision ExtractNgioModelCollision(
        std::span<const std::byte> nifBytes)
    {
        std::uint32_t stream{};
        return Extract(DecodeSkyrimNifBlockDirectory(nifBytes, true, stream),
            { kNgioHavokToGame, false, false });
    }

    NgioModelCollision ExtractFalloutModelCollision(
        std::span<const std::byte> nifBytes)
    {
        return Extract(DecodeFalloutNifBlockDirectory(nifBytes),
            { kFalloutHavokToGame, true, false });
    }

    NgioModelCollision ExtractFallout4ModelCollision(
        std::span<const std::byte> nifBytes)
    {
        return Extract(DecodeFallout4NifBlockDirectory(nifBytes),
            { kNgioHavokToGame, false, false });
    }

    NgioModelCollision ExtractOblivionModelCollision(
        std::span<const std::byte> nifBytes)
    {
        return Extract(DecodeOblivionNifBlockDirectory(nifBytes),
            { kOblivionHavokToGame, true, true });
    }
}
