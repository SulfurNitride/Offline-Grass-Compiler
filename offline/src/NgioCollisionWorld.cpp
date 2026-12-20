#include "ogc/NgioCollisionWorld.h"

#include "ogc/NativeRefrRotation.h"
#include "ogc/NifBlockDirectory.h"
#include "ogc/NifCollisionChain.h"
#include "ogc/NifCompressedMeshGeometry.h"
#include "ogc/NifSceneGraph.h"  // kNifNoReference

#include <algorithm>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <bit>
#include <cmath>
#include <immintrin.h>
#include <map>
#include <tuple>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <numeric>
#include <string_view>

namespace ogc
{
    namespace
    {
        using Vec3 = std::array<float, 3>;

        [[nodiscard]] Vec3 Sub(const Vec3& a, const Vec3& b) noexcept
        {
            return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        }
        [[nodiscard]] Vec3 Add(const Vec3& a, const Vec3& b) noexcept
        {
            return { a[0] + b[0], a[1] + b[1], a[2] + b[2] };
        }
        [[nodiscard]] Vec3 Mul(const Vec3& a, float s) noexcept
        {
            return { a[0] * s, a[1] * s, a[2] * s };
        }
        [[nodiscard]] float Dot(const Vec3& a, const Vec3& b) noexcept
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }
        [[nodiscard]] Vec3 Cross(const Vec3& a, const Vec3& b) noexcept
        {
            return {
                a[1] * b[2] - a[2] * b[1],
                a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0],
            };
        }

        void Grow(CollisionAabb& box, const Vec3& point, float radius) noexcept
        {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.minimum[axis] = std::min(box.minimum[axis], point[axis] - radius);
                box.maximum[axis] = std::max(box.maximum[axis], point[axis] + radius);
            }
        }

        [[nodiscard]] CollisionAabb EmptyBox() noexcept
        {
            constexpr float big = std::numeric_limits<float>::max();
            return { { big, big, big }, { -big, -big, -big } };
        }

        void Merge(CollisionAabb& box, const CollisionAabb& other) noexcept
        {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.minimum[axis] = std::min(box.minimum[axis], other.minimum[axis]);
                box.maximum[axis] = std::max(box.maximum[axis], other.maximum[axis]);
            }
        }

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

        class Extractor
        {
        public:
            Extractor(
                const NifBlockDirectory& directory,
                NgioModelCollision& out)
                : directory_(directory), out_(out)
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
                        Mul(translation, kNgioHavokToGame), q[0], q[1], q[2], q[3]));
                }
                ++out_.bodies;
                Shape(shape, transform, layer, 0);
            }

        private:
            void Piece(std::span<const Vec3> local, float radius,
                const NgioTransform& transform, std::uint8_t layer,
                std::span<const Vec3> havokLocal = {})
            {
                for (std::size_t i = 0; i < local.size(); ++i) {
                    out_.localPoints.push_back(i < havokLocal.size() ? havokLocal[i] : Mul(local[i], 1.0F / kNgioHavokToGame));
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
                constexpr float k = kNgioHavokToGame;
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
                    if (status != NifCollisionChainStatus::serializedReady) {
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
                    if (!reader.At(8, radius) || !reader.At(52, data)) {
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
                    static const float unitScale = [] {
                        const char* text = std::getenv("OGC_NGIO_TRISTRIP_SCALE");
                        return text ? std::strtof(text, nullptr) : 1.0F;
                    }();
                    for (std::uint32_t i = 0; i < count; ++i) {
                        std::uint32_t part{};
                        if (reader.At(52 + 4u * i, part)) {
                            kind_ = 5;
                            TriStrips(part, radius * k, unitScale, transform, layer);
                            kind_ = 0;
                        }
                    }
                    return;
                }
                ++out_.unsupported[std::string(type)];
            }

            // NiTriStripsData (nifly Geometry.cpp:36-110, 2004, 2224-2245 at
            // 965a1da), 20.2.0.7 with stream > 34.
            void TriStrips(std::uint32_t index, float radius, float unitScale,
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
                    points[i] = Mul(points[i], unitScale);
                    offset += 12;
                }
                std::uint16_t dataFlags{};
                std::uint8_t hasNormals{};
                if (!reader.At(offset, dataFlags) || !reader.At(offset + 6, hasNormals)) {
                    return;
                }
                offset += 2 + 4 + 1;  // data flags, material CRC, has normals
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
                offset += (dataFlags & 1u) != 0 ? 8u * vertexCount : 0u;
                offset += 2 + 4 + 2;  // consistency flags, additional data, triangles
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
                std::size_t offset = 4 + 8u * triangles;
                std::uint32_t vertices{};
                std::uint8_t compressed{};
                if (!reader.At(offset, vertices) || !reader.At(offset + 4, compressed) ||
                    vertices > 1u << 22u) {
                    return;
                }
                offset += 5;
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
                    point = Mul(point, kNgioHavokToGame);
                }
                for (std::uint32_t t = 0; t < triangles; ++t) {
                    std::uint16_t v[3]{};
                    if (!reader.At(4 + 8u * t, v[0]) || !reader.At(6 + 8u * t, v[1]) ||
                        !reader.At(8 + 8u * t, v[2])) {
                        return;
                    }
                    if (v[0] >= vertices || v[1] >= vertices || v[2] >= vertices) {
                        continue;
                    }
                    const std::array<Vec3, 3> corners{ points[v[0]], points[v[1]], points[v[2]] };
                    const std::array<Vec3, 3> rawCorners{ raw[v[0]], raw[v[1]], raw[v[2]] };
                    Piece(corners, radius * kNgioHavokToGame, transform, layer, rawCorners);
                }
            }

            const NifBlockDirectory& directory_;
            NgioModelCollision& out_;
            std::uint8_t kind_{};
        };

        void BuildBvh(NgioModelCollision& model)
        {
            model.order.resize(model.pieces.size());
            std::iota(model.order.begin(), model.order.end(), 0u);
            model.nodes.clear();
            model.bounds = EmptyBox();
            for (const auto& piece : model.pieces) {
                Merge(model.bounds, piece.bounds);
            }
            if (model.pieces.empty()) {
                return;
            }
            struct Task
            {
                std::uint32_t node;
                std::uint32_t first;
                std::uint32_t count;
            };
            model.nodes.push_back({});
            std::vector<Task> stack{ { 0u, 0u, static_cast<std::uint32_t>(model.pieces.size()) } };
            while (!stack.empty()) {
                const auto task = stack.back();
                stack.pop_back();
                auto box = EmptyBox();
                auto centres = EmptyBox();
                for (std::uint32_t i = task.first; i < task.first + task.count; ++i) {
                    const auto& bounds = model.pieces[model.order[i]].bounds;
                    Merge(box, bounds);
                    Vec3 centre{};
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        centre[axis] = 0.5F * (bounds.minimum[axis] + bounds.maximum[axis]);
                    }
                    Grow(centres, centre, 0.0F);
                }
                model.nodes[task.node].bounds = box;
                if (task.count <= 4) {
                    model.nodes[task.node].first = task.first;
                    model.nodes[task.node].count = task.count;
                    continue;
                }
                std::size_t axis = 0;
                for (std::size_t a = 1; a < 3; ++a) {
                    if (centres.maximum[a] - centres.minimum[a] >
                        centres.maximum[axis] - centres.minimum[axis]) {
                        axis = a;
                    }
                }
                const auto begin = model.order.begin() + task.first;
                const auto middle = begin + task.count / 2;
                const auto end = begin + task.count;
                std::nth_element(begin, middle, end, [&](std::uint32_t l, std::uint32_t r) {
                    const auto& lb = model.pieces[l].bounds;
                    const auto& rb = model.pieces[r].bounds;
                    return lb.minimum[axis] + lb.maximum[axis] < rb.minimum[axis] + rb.maximum[axis];
                });
                const auto left = static_cast<std::uint32_t>(model.nodes.size());
                model.nodes.push_back({});
                model.nodes.push_back({});
                model.nodes[task.node].first = left;
                model.nodes[task.node].count = 0;
                const auto half = task.count / 2;
                stack.push_back({ left, task.first, half });
                stack.push_back({ left + 1, task.first + half, task.count - half });
            }
        }

        // Ericson, Real-Time Collision Detection 5.1.5.
        [[nodiscard]] Vec3 ClosestPointTriangle(const Vec3& p, const Vec3& a,
            const Vec3& b, const Vec3& c) noexcept
        {
            const auto ab = Sub(b, a);
            const auto ac = Sub(c, a);
            const auto ap = Sub(p, a);
            const float d1 = Dot(ab, ap);
            const float d2 = Dot(ac, ap);
            if (d1 <= 0 && d2 <= 0) return a;
            const auto bp = Sub(p, b);
            const float d3 = Dot(ab, bp);
            const float d4 = Dot(ac, bp);
            if (d3 >= 0 && d4 <= d3) return b;
            const float vc = d1 * d4 - d3 * d2;
            if (vc <= 0 && d1 >= 0 && d3 <= 0) {
                return Add(a, Mul(ab, d1 / (d1 - d3)));
            }
            const auto cp = Sub(p, c);
            const float d5 = Dot(ab, cp);
            const float d6 = Dot(ac, cp);
            if (d6 >= 0 && d5 <= d6) return c;
            const float vb = d5 * d2 - d1 * d6;
            if (vb <= 0 && d2 >= 0 && d6 <= 0) {
                return Add(a, Mul(ac, d2 / (d2 - d6)));
            }
            const float va = d3 * d6 - d5 * d4;
            if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
                return Add(b, Mul(Sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
            }
            const float denominator = va + vb + vc;
            if (denominator == 0.0F) return a;
            const float v = vb / denominator;
            const float w = vc / denominator;
            return Add(a, Add(Mul(ab, v), Mul(ac, w)));
        }

        // Ericson 5.1.9.
        [[nodiscard]] float SegmentSegmentDistanceSquared(const Vec3& p1, const Vec3& q1,
            const Vec3& p2, const Vec3& q2) noexcept
        {
            const auto d1 = Sub(q1, p1);
            const auto d2 = Sub(q2, p2);
            const auto r = Sub(p1, p2);
            const float a = Dot(d1, d1);
            const float e = Dot(d2, d2);
            const float f = Dot(d2, r);
            float s{};
            float t{};
            constexpr float epsilon = 1e-12F;
            if (a <= epsilon && e <= epsilon) {
                return Dot(r, r);
            }
            if (a <= epsilon) {
                s = 0;
                t = std::clamp(f / e, 0.0F, 1.0F);
            } else {
                const float c = Dot(d1, r);
                if (e <= epsilon) {
                    t = 0;
                    s = std::clamp(-c / a, 0.0F, 1.0F);
                } else {
                    const float b = Dot(d1, d2);
                    const float denominator = a * e - b * b;
                    s = denominator != 0 ? std::clamp((b * f - c * e) / denominator, 0.0F, 1.0F) : 0.0F;
                    t = (b * s + f) / e;
                    if (t < 0) {
                        t = 0;
                        s = std::clamp(-c / a, 0.0F, 1.0F);
                    } else if (t > 1) {
                        t = 1;
                        s = std::clamp((b - c) / a, 0.0F, 1.0F);
                    }
                }
            }
            const auto c1 = Add(p1, Mul(d1, s));
            const auto c2 = Add(p2, Mul(d2, t));
            const auto d = Sub(c1, c2);
            return Dot(d, d);
        }

        // Closest point to the origin on a simplex of up to four points;
        // reduces the simplex to the supporting feature.
        [[nodiscard]] Vec3 ClosestOnSimplex(std::vector<Vec3>& simplex) noexcept
        {
            const Vec3 origin{};
            if (simplex.size() == 1) {
                return simplex[0];
            }
            if (simplex.size() == 2) {
                const auto& a = simplex[0];
                const auto ab = Sub(simplex[1], a);
                const float denominator = Dot(ab, ab);
                float t = denominator > 0 ? -Dot(a, ab) / denominator : 0.0F;
                if (t <= 0) {
                    simplex = { a };
                    return a;
                }
                if (t >= 1) {
                    simplex = { simplex[1] };
                    return simplex[0];
                }
                return Add(a, Mul(ab, t));
            }
            if (simplex.size() == 3) {
                const auto point = ClosestPointTriangle(origin, simplex[0], simplex[1], simplex[2]);
                // Keep the points whose removal moves the closest point.
                std::vector<Vec3> kept;
                for (std::size_t drop = 0; drop < 3; ++drop) {
                    std::vector<Vec3> edge;
                    for (std::size_t i = 0; i < 3; ++i) {
                        if (i != drop) edge.push_back(simplex[i]);
                    }
                    auto copy = edge;
                    const auto onEdge = ClosestOnSimplex(copy);
                    const auto difference = Sub(onEdge, point);
                    if (Dot(difference, difference) <= 1e-10F * (1.0F + Dot(point, point))) {
                        simplex = copy;
                        return onEdge;
                    }
                }
                return point;
            }
            // Tetrahedron: if the origin is inside, the distance is zero.
            const auto& a = simplex[0];
            const auto& b = simplex[1];
            const auto& c = simplex[2];
            const auto& d = simplex[3];
            const std::array<std::array<int, 4>, 4> faces{ {
                { 0, 1, 2, 3 }, { 0, 1, 3, 2 }, { 0, 2, 3, 1 }, { 1, 2, 3, 0 },
            } };
            // A flat tetrahedron (coplanar or repeated hull points) has no
            // separating face, so the sign test would call the origin
            // inside. It is the closest of its faces instead.
            float longest = 0.0F;
            for (std::size_t i = 1; i < 4; ++i) {
                const auto edge = Sub(simplex[i], a);
                longest = std::max(longest, Dot(edge, edge));
            }
            const float volume = Dot(Sub(b, a), Cross(Sub(c, a), Sub(d, a)));
            const bool flat = std::abs(volume) <= 1e-5F * longest * std::sqrt(longest);
            bool inside = !flat;
            float bestDistance = std::numeric_limits<float>::max();
            std::vector<Vec3> bestSimplex;
            Vec3 bestPoint{};
            for (const auto& face : faces) {
                const auto& p0 = simplex[face[0]];
                const auto& p1 = simplex[face[1]];
                const auto& p2 = simplex[face[2]];
                const auto& opposite = simplex[face[3]];
                const auto normal = Cross(Sub(p1, p0), Sub(p2, p0));
                const float originSide = Dot(Sub(origin, p0), normal);
                const float otherSide = Dot(Sub(opposite, p0), normal);
                if (flat || originSide * otherSide < 0) {
                    inside = false;
                    std::vector<Vec3> triangle{ p0, p1, p2 };
                    const auto point = ClosestOnSimplex(triangle);
                    const float distance = Dot(point, point);
                    if (distance < bestDistance) {
                        bestDistance = distance;
                        bestSimplex = triangle;
                        bestPoint = point;
                    }
                }
            }
            (void)a;
            (void)b;
            (void)c;
            (void)d;
            if (inside) {
                return origin;
            }
            simplex = bestSimplex;
            return bestPoint;
        }
    }

    std::array<float, 3> NgioTransform::Apply(
        const std::array<float, 3>& point) const noexcept
    {
        std::array<float, 3> result{};
        for (std::size_t row = 0; row < 3; ++row) {
            result[row] = scale * (rotation[row][0] * point[0] +
                rotation[row][1] * point[1] + rotation[row][2] * point[2]) +
                translation[row];
        }
        return result;
    }

    NgioTransform NgioTransform::Compose(const NgioTransform& inner) const noexcept
    {
        NgioTransform result;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result.rotation[row][column] =
                    rotation[row][0] * inner.rotation[0][column] +
                    rotation[row][1] * inner.rotation[1][column] +
                    rotation[row][2] * inner.rotation[2][column];
            }
        }
        result.translation = Apply(inner.translation);
        result.scale = scale * inner.scale;
        return result;
    }

    NgioTransform NgioTransform::Inverse() const noexcept
    {
        NgioTransform result;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result.rotation[row][column] = rotation[column][row];
            }
        }
        result.scale = scale != 0.0F ? 1.0F / scale : 0.0F;
        const auto rotated = Vec3{
            -(result.rotation[0][0] * translation[0] + result.rotation[0][1] * translation[1] +
                result.rotation[0][2] * translation[2]),
            -(result.rotation[1][0] * translation[0] + result.rotation[1][1] * translation[1] +
                result.rotation[1][2] * translation[2]),
            -(result.rotation[2][0] * translation[0] + result.rotation[2][1] * translation[1] +
                result.rotation[2][2] * translation[2]),
        };
        result.translation = Mul(rotated, result.scale);
        return result;
    }

    std::array<std::array<float, 3>, 3> NgioReferenceRotation(
        const std::array<float, 3>& radians,
        bool transpose) noexcept
    {
        // Single-precision sin/cos differ by an ulp between glibc and the
        // MSVC runtime, which moved grazing contacts between the Linux and
        // Windows builds. Both runtimes' double results round to the same
        // float.
        const auto sin = [](float x) { return static_cast<float>(std::sin(static_cast<double>(x))); };
        const auto cos = [](float x) { return static_cast<float>(std::cos(static_cast<double>(x))); };
        const float sx = sin(radians[0]);
        const float sy = sin(radians[1]);
        const float sz = sin(radians[2]);
        const float cx = cos(radians[0]);
        const float cy = cos(radians[1]);
        const float cz = cos(radians[2]);
        std::array<std::array<float, 3>, 3> m{ {
            { cy * cz, cy * sz, -sy },
            { sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy },
            { cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy },
        } };
        if (transpose) {
            for (std::size_t row = 0; row < 3; ++row) {
                for (std::size_t column = row + 1; column < 3; ++column) {
                    std::swap(m[row][column], m[column][row]);
                }
            }
        }
        return m;
    }

    float NgioSegmentTriangleDistanceSquared(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        const std::array<float, 3>& a,
        const std::array<float, 3>& b,
        const std::array<float, 3>& c) noexcept
    {
        // Does the segment pierce the triangle?
        const auto ab = Sub(b, a);
        const auto ac = Sub(c, a);
        const auto normal = Cross(ab, ac);
        const float d0 = Dot(Sub(p0, a), normal);
        const float d1 = Dot(Sub(p1, a), normal);
        if ((d0 <= 0 && d1 >= 0) || (d0 >= 0 && d1 <= 0)) {
            // The line meets the triangle when the triple products of its
            // direction with each edge, seen from p0, share a sign. Unlike
            // testing the computed crossing point against an absolute
            // tolerance, this does not fail on large triangles, where float
            // error puts the crossing point off the plane.
            const auto direction = Sub(p1, p0);
            const auto pa = Sub(a, p0);
            const auto pb = Sub(b, p0);
            const auto pc = Sub(c, p0);
            const float u = Dot(direction, Cross(pb, pc));
            const float v = Dot(direction, Cross(pc, pa));
            const float w = Dot(direction, Cross(pa, pb));
            const bool coplanar = u == 0.0F && v == 0.0F && w == 0.0F;
            if (!coplanar && ((u >= 0 && v >= 0 && w >= 0) || (u <= 0 && v <= 0 && w <= 0))) {
                return 0.0F;
            }
        }
        float best = std::numeric_limits<float>::max();
        for (const auto& point : { p0, p1 }) {
            const auto closest = ClosestPointTriangle(point, a, b, c);
            const auto difference = Sub(point, closest);
            best = std::min(best, Dot(difference, difference));
        }
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, a, b));
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, b, c));
        best = std::min(best, SegmentSegmentDistanceSquared(p0, p1, c, a));
        return best;
    }

    float NgioSegmentHullDistance(
        const std::array<float, 3>& p0,
        const std::array<float, 3>& p1,
        std::span<const std::array<float, 3>> points) noexcept
    {
        if (points.empty()) {
            return std::numeric_limits<float>::max();
        }
        // GJK on the Minkowski difference segment - hull.
        const auto support = [&](const Vec3& direction) {
            const auto& a = Dot(p0, direction) >= Dot(p1, direction) ? p0 : p1;
            float best = std::numeric_limits<float>::max();
            Vec3 chosen = points[0];
            for (const auto& point : points) {
                const float value = Dot(point, direction);
                if (value < best) {
                    best = value;
                    chosen = point;
                }
            }
            return Sub(a, chosen);
        };
        std::vector<Vec3> simplex{ Sub(p0, points[0]) };
        Vec3 v = simplex[0];
        for (int iteration = 0; iteration < 64; ++iteration) {
            const float vv = Dot(v, v);
            if (vv <= 1e-12F) {
                return 0.0F;
            }
            const auto w = support(Mul(v, -1.0F));
            if (vv - Dot(v, w) <= 1e-6F * vv + 1e-9F) {
                return std::sqrt(vv);
            }
            // A support point already in the simplex adds nothing.
            for (const auto& point : simplex) {
                const auto difference = Sub(point, w);
                if (Dot(difference, difference) <= 1e-10F * (1.0F + vv)) {
                    return std::sqrt(vv);
                }
            }
            simplex.push_back(w);
            const auto next = ClosestOnSimplex(simplex);
            if (simplex.size() == 4) {
                return 0.0F;
            }
            // No progress: v is the closest point to float precision.
            if (Dot(next, next) >= vv) {
                return std::sqrt(vv);
            }
            v = next;
        }
        return std::sqrt(Dot(v, v));
    }

    NgioModelCollision ExtractNgioModelCollision(
        std::span<const std::byte> nifBytes,
        const NgioModelExtractOptions& options)
    {
        NgioModelCollision model;
        std::uint32_t stream{};
        const auto directory = DecodeSkyrimNifBlockDirectory(nifBytes, true, stream);
        (void)stream;
        if (!directory) {
            model.error = "block directory: " + directory.error;
            return model;
        }
        const auto& dir = directory.directory;
        Extractor extractor(dir, model);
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
            if (!reader.At(offset, count) || count > 4096u) {
                ++model.unsupported["<bad node>"];
                continue;
            }
            offset += 4 + 4u * count + 4 + 4;  // extra data, controller, flags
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
                    local.rotation[row][column] = options.transposeNodeRotation ?
                        m[column * 3 + row] : m[row * 3 + column];
                }
            }
            // No property list: nif.xml has it only up to BS version 34, so
            // Skyrim LE (stream 83) and SE share this layout.
            offset += 52;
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
                    const Reader objectReader(object->bytes);
                    std::uint32_t body{};
                    if (objectReader.At(6, body)) {
                        extractor.Body(body, world);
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

    std::uint32_t NgioCollisionWorld::AddModel(NgioModelCollision model)
    {
        if (model.nodes.empty() && !model.pieces.empty()) {
            BuildBvh(model);
        }
        models_.push_back(std::move(model));
        return static_cast<std::uint32_t>(models_.size() - 1);
    }

    std::uint64_t NgioCollisionWorld::GridKey(
        std::uint32_t worldspace, std::int32_t x, std::int32_t y) noexcept
    {
        return (static_cast<std::uint64_t>(worldspace & 0xFFFFu) << 48u) |
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x + 0x800000) & 0xFFFFFFu) << 24u) |
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(y + 0x800000) & 0xFFFFFFu);
    }

    void NgioCollisionWorld::AddInstance(std::uint32_t worldspace, NgioInstance instance)
    {
        const auto& model = models_[instance.model];
        instance.worldBounds = EmptyBox();
        for (int corner = 0; corner < 8; ++corner) {
            const Vec3 point{
                corner & 1 ? model.bounds.maximum[0] : model.bounds.minimum[0],
                corner & 2 ? model.bounds.maximum[1] : model.bounds.minimum[1],
                corner & 4 ? model.bounds.maximum[2] : model.bounds.minimum[2],
            };
            Grow(instance.worldBounds, instance.toWorld.Apply(point), 0.0F);
        }
        instance.toModel = instance.toWorld.Inverse();
        const auto index = static_cast<std::uint32_t>(instances_.size());
        const auto gx0 = static_cast<std::int32_t>(std::floor(instance.worldBounds.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(instance.worldBounds.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(instance.worldBounds.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(instance.worldBounds.maximum[1] / kGridSize));
        instances_.push_back(std::move(instance));
        if (gx1 - gx0 > 64 || gy1 - gy0 > 64) {
            grid_[GridKey(worldspace, kOversizeCell, kOversizeCell)].push_back(index);
            return;
        }
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                grid_[GridKey(worldspace, gx, gy)].push_back(index);
            }
        }
    }

    bool NgioCollisionWorld::InstanceHits(
        const NgioInstance& instance,
        const std::array<float, 3>& worldP0,
        const std::array<float, 3>& worldP1,
        float worldRadius,
        std::uint64_t layerMask,
        std::uint32_t& hitPiece) const
    {
        const auto& model = models_[instance.model];
        if (model.nodes.empty()) {
            return false;
        }
        const auto p0 = instance.toModel.Apply(worldP0);
        const auto p1 = instance.toModel.Apply(worldP1);
        const float radius = worldRadius * instance.toModel.scale;
        CollisionAabb box;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            box.minimum[axis] = std::min(p0[axis], p1[axis]) - radius;
            box.maximum[axis] = std::max(p0[axis], p1[axis]) + radius;
        }
        const auto overlaps = [&](const CollisionAabb& other) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                if (other.minimum[axis] > box.maximum[axis] ||
                    other.maximum[axis] < box.minimum[axis]) {
                    return false;
                }
            }
            return true;
        };
        std::uint32_t stack[128];
        int top = 0;
        stack[top++] = 0;
        while (top > 0) {
            const auto& node = model.nodes[stack[--top]];
            if (!overlaps(node.bounds)) {
                continue;
            }
            if (node.count == 0) {
                if (top + 2 <= 128) {
                    stack[top++] = node.first;
                    stack[top++] = node.first + 1;
                }
                continue;
            }
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                const auto pieceIndex = model.order[i];
                const auto& piece = model.pieces[pieceIndex];
                if ((layerMask & (1ull << (piece.layer & 63u))) == 0 || !overlaps(piece.bounds)) {
                    continue;
                }
                const float reach = radius + piece.radius;
                const std::span<const Vec3> points(
                    model.points.data() + piece.firstPoint, piece.pointCount);
                bool hit{};
                if (piece.pointCount == 3) {
                    hit = NgioSegmentTriangleDistanceSquared(
                        p0, p1, points[0], points[1], points[2]) < reach * reach;
                } else if (piece.pointCount == 1) {
                    hit = SegmentSegmentDistanceSquared(p0, p1, points[0], points[0]) < reach * reach;
                } else if (piece.pointCount == 2) {
                    hit = SegmentSegmentDistanceSquared(p0, p1, points[0], points[1]) < reach * reach;
                } else {
                    hit = NgioSegmentHullDistance(p0, p1, points) < reach;
                }
                if (hit) {
                    hitPiece = pieceIndex;
                    return true;
                }
            }
        }
        return false;
    }

    float NgioCollisionWorld::MinimumClearance(
        std::uint32_t worldspace,
        const std::array<float, 3>& worldP0,
        const std::array<float, 3>& worldP1,
        float worldRadius,
        std::uint64_t layerMask,
        float pad,
        std::uint32_t* instanceOut,
        std::uint32_t* pieceOut) const
    {
        float best = pad;
        const float outer = worldRadius + pad;
        const auto gx0 = static_cast<std::int32_t>(std::floor((std::min(worldP0[0], worldP1[0]) - outer) / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor((std::max(worldP0[0], worldP1[0]) + outer) / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor((std::min(worldP0[1], worldP1[1]) - outer) / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor((std::max(worldP0[1], worldP1[1]) + outer) / kGridSize));
        std::vector<std::uint32_t> visited;
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                const auto found = grid_.find(GridKey(worldspace, gx, gy));
                if (found == grid_.end()) continue;
                for (const auto index : found->second) {
                    if (std::find(visited.begin(), visited.end(), index) != visited.end()) continue;
                    visited.push_back(index);
                    const auto& instance = instances_[index];
                    const auto& model = models_[instance.model];
                    if (model.nodes.empty()) continue;
                    const auto p0 = instance.toModel.Apply(worldP0);
                    const auto p1 = instance.toModel.Apply(worldP1);
                    const float toModel = instance.toModel.scale;
                    const float radius = worldRadius * toModel;
                    const float modelPad = pad * toModel;
                    CollisionAabb box;
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        box.minimum[axis] = std::min(p0[axis], p1[axis]) - radius - modelPad;
                        box.maximum[axis] = std::max(p0[axis], p1[axis]) + radius + modelPad;
                    }
                    const auto overlaps = [&](const CollisionAabb& other) {
                        for (std::size_t axis = 0; axis < 3; ++axis) {
                            if (other.minimum[axis] > box.maximum[axis] ||
                                other.maximum[axis] < box.minimum[axis]) return false;
                        }
                        return true;
                    };
                    std::uint32_t stack[128];
                    int top = 0;
                    stack[top++] = 0;
                    while (top > 0) {
                        const auto& node = model.nodes[stack[--top]];
                        if (!overlaps(node.bounds)) continue;
                        if (node.count == 0) {
                            if (top + 2 <= 128) {
                                stack[top++] = node.first;
                                stack[top++] = node.first + 1;
                            }
                            continue;
                        }
                        for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                            const auto& piece = model.pieces[model.order[i]];
                            if ((layerMask & (1ull << (piece.layer & 63u))) == 0 || !overlaps(piece.bounds)) continue;
                            const std::span<const Vec3> points(
                                model.points.data() + piece.firstPoint, piece.pointCount);
                            float distance{};
                            if (piece.pointCount == 3) {
                                distance = std::sqrt(NgioSegmentTriangleDistanceSquared(
                                    p0, p1, points[0], points[1], points[2]));
                            } else if (piece.pointCount <= 2) {
                                distance = std::sqrt(SegmentSegmentDistanceSquared(
                                    p0, p1, points[0], points[piece.pointCount - 1]));
                            } else {
                                distance = NgioSegmentHullDistance(p0, p1, points);
                            }
                            const float clearance = (distance - radius - piece.radius) / toModel;
                            if (clearance < best) {
                                best = clearance;
                                if (instanceOut) *instanceOut = index;
                                if (pieceOut) *pieceOut = model.order[i];
                            }
                        }
                    }
                }
            }
        }
        return best;
    }

    float NgioCapsuleRadiusForBounds(
        const std::optional<GrassObjectBounds>& bounds,
        double widthMultiplier) noexcept
    {
        float radius = 20.0F;
        if (bounds && bounds->maximum[0] != 0 && bounds->minimum[0] != 0) {
            const float widthX = std::abs(static_cast<float>(
                bounds->maximum[0] - bounds->minimum[0]) * 0.5F);
            const float widthY = std::abs(static_cast<float>(
                bounds->maximum[1] - bounds->minimum[1]) * 0.5F);
            radius = std::max(widthX, widthY) * 0.5F;
        }
        return static_cast<float>(radius * widthMultiplier);
    }

    float NgioCheckRadius(
        const NgioCapsuleSettings& settings,
        const std::optional<GrassObjectBounds>& bounds) noexcept
    {
        if (settings.fixedWidth > 0.0) {
            return static_cast<float>(settings.fixedWidth * 0.5F);
        }
        return NgioCapsuleRadiusForBounds(bounds, settings.widthMultiplier);
    }

    template <typename Present>
    std::optional<std::pair<float, std::array<float, 3>>> NgioWorldSceneQuery::CreateGrassCliff(
        const GrassSceneCandidate& candidate, Present&& present, bool& fitsToSlope) const
    {
        // Research: OGC_NGIO_TRACE_CLIFF prints every cliff attempt.
        static const bool trace = std::getenv("OGC_NGIO_TRACE_CLIFF") != nullptr;
        const auto fail = [&](const char* reason) -> std::optional<std::pair<float, std::array<float, 3>>> {
            if (trace) {
                std::fprintf(stderr, "NGIOCLIFF %.3f %.3f %.3f fail %s\n", candidate.terrainPosition[0],
                    candidate.terrainPosition[1], candidate.terrainPosition[2], reason);
            }
            return std::nullopt;
        };
        // TESGrass::GRASS_WATER_STATE kBelowOnlyAtLeast / kBelowOnlyAtMost.
        if (candidate.waterState == 6u || candidate.waterState == 7u) {
            return fail("water");
        }
        const auto isCliff = [this](std::uint32_t instance) {
            return (*settings_.cliffInstances)[instance] != 0;
        };
        // hkpCastRay: the collector's early-out keeps a hit only when it is
        // closer than every earlier one. Bodies are visited in instance
        // order here (Havok's order: Inference).
        const auto cast = [&](const Vec3& begin, const Vec3& end) {
            auto hits = world_.CastRay(*worldspace_, begin, end, settings_.layerMask, present);
            // Research: OGC_NGIO_RAY_ORDER=phantom visits bodies in the order
            // of NGIO's hkpAabbPhantom overlap list (box = the ray segment);
            // OGC_NGIO_RAY_REVERSE visits it newest first.
            static const bool rayPhantom = [] {
                const char* t = std::getenv("OGC_NGIO_RAY_ORDER");
                return !t || std::string_view(t) == "phantom";
            }();
            static const bool rayReverse = std::getenv("OGC_NGIO_RAY_REVERSE") != nullptr;
            if (rayPhantom) {
                CollisionAabb box;
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    box.minimum[axis] = std::min(begin[axis], end[axis]);
                    box.maximum[axis] = std::max(begin[axis], end[axis]);
                }
                UpdatePhantom(rayList_, rayBox_, box);
                std::vector<std::uint32_t> order(rayList_);
                if (rayReverse) {
                    std::reverse(order.begin(), order.end());
                }
                const auto rank = [&](std::uint32_t instance) {
                    const auto found = std::find(order.begin(), order.end(), instance);
                    return static_cast<std::size_t>(found - order.begin());
                };
                std::stable_sort(hits.begin(), hits.end(), [&](const NgioRayHit& l, const NgioRayHit& r) {
                    return rank(l.instance) < rank(r.instance);
                });
            }
            std::vector<NgioRayHit> chain;
            float earlyOut = 1.0F;
            for (const auto& hit : hits) {
                if (hit.fraction < earlyOut) {
                    chain.push_back(hit);
                    earlyOut = hit.fraction;
                }
            }
            return chain;
        };
        const float x = candidate.terrainPosition[0];
        const float y = candidate.terrainPosition[1];
        const float z = candidate.terrainPosition[2];
        const Vec3 begin{ x, y, z };
        const Vec3 end{ x, y, z + 600.0F };
        const auto up = cast(begin, end);
        // IsCliffObject: the closest hit must be a cliff.
        if (up.empty()) {
            return fail("up-nothing");
        }
        if (!isCliff(up.back().instance)) {
            return fail("up-not-cliff");
        }
        const auto acosf = [](float v) { return static_cast<float>(std::acos(static_cast<double>(v))); };
        const float maxSlope = static_cast<float>(candidate.maximumSlopeDegrees) * 0.017453292F;
        const float minSlope = static_cast<float>(candidate.minimumSlopeDegrees) * 0.017453292F;
        float best = z;
        float height = z;
        Vec3 normal{};
        const NgioRayHit* normalHit = nullptr;
        for (const auto& hit : up) {
            if (hit.fraction >= 1.0F) continue;
            // glm: (end - begin) * hitFraction + begin, in float.
            const float posZ = (end[2] - begin[2]) * hit.fraction + begin[2];
            if (isCliff(hit.instance) && posZ > best) {
                const Vec3 n{ -hit.normal[0], -hit.normal[1], -hit.normal[2] };
                const float angle = acosf(n[2]);
                if (angle > maxSlope || angle < minSlope) {
                    return fail("slope");
                }
                normal = n;
                normalHit = &hit;
                height = posZ;
                best = posZ;
            }
        }
        fitsToSlope = true;
        float width = 80.0F;
        if (const auto& b = candidate.objectBounds; b && b->maximum[0] != 0 && b->minimum[0] != 0) {
            const float widthX = std::abs(static_cast<float>(b->maximum[0] - b->minimum[0]) / 2);
            const float widthY = std::abs(static_cast<float>(b->maximum[1] - b->minimum[1]) / 2);
            width = std::max(widthX, widthY) + 40.0F;
        }
        const float dif = 30.0F;
        const std::array<std::array<float, 2>, 4> offsets{ { { width, 0 }, { -width, 0 }, { 0, width }, { 0, -width } } };
        for (const auto& offset : offsets) {
            const Vec3 from{ x + offset[0], y + offset[1], height - dif };
            const Vec3 to{ x + offset[0], y + offset[1], height + dif };
            const auto support = cast(from, to);
            if (support.empty()) {
                return fail("support-nothing");
            }
            float top = from[2];
            for (const auto& hit : support) {
                top = std::max(top, (to[2] - from[2]) * hit.fraction + from[2]);
            }
            if (!isCliff(support.back().instance) && std::abs(top - height) > 20.0F) {
                return fail("support-far");
            }
        }
        if (height == z) {
            return fail("same-height");
        }
        // Research: OGC_NGIO_HK_NORMAL=<start><edges><normalize><rotate>
        // recomputes the cliff normal in float from the shape-local triangle,
        // as Havok's triangle ray cast might: start 0-2 picks the first
        // vertex; edges a = (v1-v0, v2-v0), b = (v1-v0, v2-v1); normalize
        // s = divide by sqrt, i = multiply by 1/sqrt, r/R = rsqrtss and one
        // Newton step (two forms); rotate m = (ref * node) * n, t = ref * (node * n).
        static const std::string hkNormal = [] {
            const char* t = std::getenv("OGC_NGIO_HK_NORMAL");
            return std::string(t ? t : "paRq");
        }();
        if (hkNormal.size() == 4 && normalHit) {
            const auto& inst = world_.Instance(normalHit->instance);
            const auto& model = world_.Model(inst.model);
            const auto& piece = model.pieces[normalHit->piece];
            if (piece.pointCount == 3) {
                std::array<std::array<float, 3>, 3> v{};
                // 'p': Havok's strip order, the odd step's first vertex is strip i + 2.
                const int start = hkNormal[0] == 'p'
                    ? ((model.pieceKind[normalHit->piece] % 20u) >= 10u ? 1 : 0)
                    : hkNormal[0] - '0';
                for (int i = 0; i < 3; ++i) {
                    v[i] = model.localPoints[piece.firstPoint + static_cast<std::uint32_t>((start + i) % 3)];
                }
                const auto sub = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
                    return std::array<float, 3>{ a[0] - b[0], a[1] - b[1], a[2] - b[2] };
                };
                const auto e1 = sub(v[1], v[0]);
                const auto e2 = hkNormal[1] == 'b' ? sub(v[2], v[1]) : sub(v[2], v[0]);
                std::array<float, 3> n{
                    e1[1] * e2[2] - e1[2] * e2[1],
                    e1[2] * e2[0] - e1[0] * e2[2],
                    e1[0] * e2[1] - e1[1] * e2[0],
                };
                const float len2 = (n[0] * n[0] + n[1] * n[1]) + n[2] * n[2];
                const auto rsqrt = [](float r) {
                    return _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(r)));
                };
                switch (hkNormal[2]) {
                case 's': {
                    const float len = std::sqrt(len2);
                    for (auto& c : n) c = c / len;
                    break;
                }
                case 'i': {
                    const float inv = 1.0F / std::sqrt(len2);
                    for (auto& c : n) c = c * inv;
                    break;
                }
                case 'r': {
                    const float e = rsqrt(len2);
                    const float inv = e * (1.5F - (0.5F * len2) * (e * e));
                    for (auto& c : n) c = c * inv;
                    break;
                }
                default: {
                    const float e = rsqrt(len2);
                    const float inv = (0.5F * e) * (3.0F - (len2 * e) * e);
                    for (auto& c : n) c = c * inv;
                    break;
                }
                }
                const auto& node = model.nodeRotations[model.pieceNode[normalHit->piece]];
                // Research: OGC_NGIO_NATIVE_ROT=1 (or T, transposed) takes the
                // reference rotation from the engine's own sin/cos (ADR-0027).
                static const char nativeRot = [] {
                    const char* t = std::getenv("OGC_NGIO_NATIVE_ROT");
                    return t ? (t[0] == '0' ? '\0' : t[0]) : '1';
                }();
                auto ref = inst.toWorld.rotation;
                if (nativeRot) {
                    const auto native = BuildNativeRefrRotation({ std::bit_cast<std::uint32_t>(inst.angles[0]),
                        std::bit_cast<std::uint32_t>(inst.angles[1]), std::bit_cast<std::uint32_t>(inst.angles[2]) });
                    if (native) {
                        for (int r = 0; r < 3; ++r) {
                            for (int c = 0; c < 3; ++c) {
                                const auto b = native.matrixBits[static_cast<std::size_t>(nativeRot == 'T' ? c * 3 + r : r * 3 + c)];
                                ref[r][c] = std::bit_cast<float>(b);
                            }
                        }
                    }
                }
                const auto rotate = [](const std::array<std::array<float, 3>, 3>& r, const std::array<float, 3>& x) {
                    return std::array<float, 3>{
                        (r[0][0] * x[0] + r[0][1] * x[1]) + r[0][2] * x[2],
                        (r[1][0] * x[0] + r[1][1] * x[1]) + r[1][2] * x[2],
                        (r[2][0] * x[0] + r[2][1] * x[1]) + r[2][2] * x[2],
                    };
                };
                std::array<float, 3> w{};
                if (hkNormal[3] == 'q') {
                    // hkQuaternion::set(hkRotation) then hkRotation::set(hkQuaternion).
                    std::array<std::array<float, 3>, 3> body{};
                    for (int r = 0; r < 3; ++r) {
                        for (int c = 0; c < 3; ++c) {
                            body[r][c] = (ref[r][0] * node[0][c] + ref[r][1] * node[1][c]) + ref[r][2] * node[2][c];
                        }
                    }
                    float q[4]{};
                    const float trace = (body[0][0] + body[1][1]) + body[2][2];
                    if (trace > 0.0F) {
                        const float sq = std::sqrt(trace + 1.0F);
                        const float t = 0.5F / sq;
                        q[0] = (body[2][1] - body[1][2]) * t;
                        q[1] = (body[0][2] - body[2][0]) * t;
                        q[2] = (body[1][0] - body[0][1]) * t;
                        q[3] = 0.5F * sq;
                    } else {
                        const int next[3] = { 1, 2, 0 };
                        int i = 0;
                        if (body[1][1] > body[0][0]) i = 1;
                        if (body[2][2] > body[i][i]) i = 2;
                        const int j = next[i];
                        const int k = next[j];
                        const float sq = std::sqrt((body[i][i] - (body[j][j] + body[k][k])) + 1.0F);
                        const float t = 0.5F / sq;
                        q[i] = 0.5F * sq;
                        q[3] = (body[k][j] - body[j][k]) * t;
                        q[j] = (body[j][i] + body[i][j]) * t;
                        q[k] = (body[k][i] + body[i][k]) * t;
                    }
                    const float x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
                    const float xx = q[0] * x2, xy = q[0] * y2, xz = q[0] * z2;
                    const float yy = q[1] * y2, yz = q[1] * z2, zz = q[2] * z2;
                    const float wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
                    const std::array<std::array<float, 3>, 3> m{ {
                        { 1.0F - (yy + zz), xy - wz, xz + wy },
                        { xy + wz, 1.0F - (xx + zz), yz - wx },
                        { xz - wy, yz + wx, 1.0F - (xx + yy) },
                    } };
                    w = rotate(m, n);
                } else if (hkNormal[3] == 't') {
                    w = rotate(ref, rotate(node, n));
                } else {
                    std::array<std::array<float, 3>, 3> body{};
                    for (int r = 0; r < 3; ++r) {
                        for (int c = 0; c < 3; ++c) {
                            body[r][c] = (ref[r][0] * node[0][c] + ref[r][1] * node[1][c]) + ref[r][2] * node[2][c];
                        }
                    }
                    w = rotate(body, n);
                }
                if (w[2] < 0.0F) {
                    w = { -w[0], -w[1], -w[2] };
                }
                normal = { w[0], w[1], w[2] };
            }
        }
        // Research: OGC_NGIO_NORMAL_ORACLE=file ("x y z height nx ny nz" per
        // line) replaces a moved grass's height and normal with NGIO's own.
        static const auto oracle = [] {
            std::map<std::tuple<long, long, long>, std::array<float, 4>> table;
            if (const char* path = std::getenv("OGC_NGIO_NORMAL_ORACLE")) {
                if (FILE* file = std::fopen(path, "r")) {
                    float v[7];
                    while (std::fscanf(file, "%f %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) == 7) {
                        table[{ std::lround(v[0] * 10), std::lround(v[1] * 10), std::lround(v[2] * 10) }] = { v[3], v[4], v[5], v[6] };
                    }
                    std::fclose(file);
                }
            }
            return table;
        }();
        static const bool oracleHeight = std::getenv("OGC_NGIO_ORACLE_NO_HEIGHT") == nullptr;
        if (!oracle.empty()) {
            const auto found = oracle.find({ std::lround(x * 10), std::lround(y * 10), std::lround(z * 10) });
            if (found != oracle.end()) {
                if (oracleHeight) height = found->second[0];
                normal = { found->second[1], found->second[2], found->second[3] };
            }
        }
        // Research: OGC_NGIO_RAY_DUMP prints the piece behind a moved grass's normal.
        static const bool dump = std::getenv("OGC_NGIO_RAY_DUMP") != nullptr;
        if (dump && normalHit) {
            const auto& inst = world_.Instance(normalHit->instance);
            const auto& model = world_.Model(inst.model);
            const auto& piece = model.pieces[normalHit->piece];
            std::string line = "NGIODUMP " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z);
            char buf[256];
            std::snprintf(buf, sizeof buf, " kind %u", static_cast<unsigned>(model.pieceKind[normalHit->piece]));
            line += buf;
            std::snprintf(buf, sizeof buf, " n %a %a %a scale %a r", normalHit->normal[0], normalHit->normal[1],
                normalHit->normal[2], inst.toWorld.scale);
            line += buf;
            for (const auto& row : inst.toWorld.rotation) {
                std::snprintf(buf, sizeof buf, " %a %a %a", row[0], row[1], row[2]);
                line += buf;
            }
            std::snprintf(buf, sizeof buf, " t %a %a %a radius %a pts", inst.toWorld.translation[0],
                inst.toWorld.translation[1], inst.toWorld.translation[2], piece.radius);
            line += buf;
            for (std::uint32_t q = 0; q < piece.pointCount && q < 64; ++q) {
                const auto& pt = model.points[piece.firstPoint + q];
                std::snprintf(buf, sizeof buf, " %a %a %a", pt[0], pt[1], pt[2]);
                line += buf;
            }
            line += " local";
            for (std::uint32_t q = 0; q < piece.pointCount && q < 64; ++q) {
                const auto& pt = model.localPoints[piece.firstPoint + q];
                std::snprintf(buf, sizeof buf, " %a %a %a", pt[0], pt[1], pt[2]);
                line += buf;
            }
            std::snprintf(buf, sizeof buf, " angles %a %a %a", inst.angles[0], inst.angles[1], inst.angles[2]);
            line += buf;
            line += " node";
            for (const auto& row : model.nodeRotations[model.pieceNode[normalHit->piece]]) {
                std::snprintf(buf, sizeof buf, " %a %a %a", row[0], row[1], row[2]);
                line += buf;
            }
            std::fprintf(stderr, "%s\n", line.c_str());
        }
        if (trace) {
            std::fprintf(stderr, "NGIOCLIFF %.3f %.3f %.3f moved %.3f %.9g %.9g %.9g\n", x, y, z,
                height, normal[0], normal[1], normal[2]);
        }
        return std::make_pair(height, normal);
    }

    void NgioCollisionWorld::InstancesInBox(std::uint32_t worldspace, const CollisionAabb& box,
        std::vector<std::uint32_t>& out) const
    {
        out.clear();
        const auto gx0 = static_cast<std::int32_t>(std::floor(box.minimum[0] / kGridSize));
        const auto gx1 = static_cast<std::int32_t>(std::floor(box.maximum[0] / kGridSize));
        const auto gy0 = static_cast<std::int32_t>(std::floor(box.minimum[1] / kGridSize));
        const auto gy1 = static_cast<std::int32_t>(std::floor(box.maximum[1] / kGridSize));
        const auto visit = [&](const std::vector<std::uint32_t>& indices) {
            for (const auto index : indices) {
                const auto& b = instances_[index].worldBounds;
                bool overlaps = true;
                for (std::size_t axis = 0; axis < 3 && overlaps; ++axis) {
                    overlaps = b.minimum[axis] <= box.maximum[axis] && b.maximum[axis] >= box.minimum[axis];
                }
                if (overlaps) {
                    out.push_back(index);
                }
            }
        };
        for (auto gx = gx0; gx <= gx1; ++gx) {
            for (auto gy = gy0; gy <= gy1; ++gy) {
                if (const auto found = grid_.find(GridKey(worldspace, gx, gy)); found != grid_.end()) {
                    visit(found->second);
                }
            }
        }
        if (const auto found = grid_.find(GridKey(worldspace, kOversizeCell, kOversizeCell)); found != grid_.end()) {
            visit(found->second);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }

    // Havok phantom overlap list: bodies whose boxes overlap box, in the
    // order hkp3AxisSweep added them (see the grass-cliffs experiment).
    void NgioWorldSceneQuery::UpdatePhantom(std::vector<std::uint32_t>& list,
        std::optional<CollisionAabb>& previous, const CollisionAabb& box) const
    {
                static const bool copyRemove = [] {
                    const char* t = std::getenv("OGC_NGIO_PHANTOM_REMOVE");
                    return t && std::string_view(t) == "copy";
                }();
                // index, x, X (max x), y, Y, z, Z, -index
                static const std::string addOrder = [] {
                    const char* t = std::getenv("OGC_NGIO_PHANTOM_ADD");
                    return std::string(t ? t : "sweep");
                }();
                std::vector<std::uint32_t> now;
                world_.InstancesInBox(*worldspace_, box, now);
                // Loaded cells only (ignore lists still sit in the broadphase).
                std::erase_if(now, [&](std::uint32_t index) {
                    const auto& instance = world_.Instance(index);
                    if (!settings_.loadCentre || instance.persistent) {
                        return false;
                    }
                    const auto& centre = *settings_.loadCentre;
                    const auto ring = std::max(std::abs(instance.cell[0] - centre[0]),
                        std::abs(instance.cell[1] - centre[1]));
                    return !(ring <= settings_.gridHalf || (instance.large && ring <= settings_.largeHalf));
                });
                for (std::size_t i = list.size(); i-- > 0;) {
                    if (!std::binary_search(now.begin(), now.end(), list[i])) {
                        if (copyRemove) {
                            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
                        } else {
                            list[i] = list.back();
                            list.pop_back();
                        }
                    }
                }
                std::vector<std::uint32_t> added;
                for (const auto index : now) {
                    if (std::find(list.begin(), list.end(), index) == list.end()) {
                        added.push_back(index);
                    }
                }
                if (addOrder == "sweep" && previous) {
                    // hkp3AxisSweep: axes updated x, y, z; a pair appears on the
                    // axis that completes the overlap, in the order the moving
                    // box's edge passes the other box's edge.
                    const auto old = *previous;
                    struct Key { int axis; float edge; };
                    const auto keyOf = [&](std::uint32_t i) -> Key {
                        const auto& bb = world_.Instance(i).worldBounds;
                        for (int k = 0; k < 3; ++k) {
                            bool before = true;
                            for (int axis = 0; axis < 3 && before; ++axis) {
                                const auto& use = axis < k ? box : old;
                                before = bb.minimum[axis] <= use.maximum[axis] && bb.maximum[axis] >= use.minimum[axis];
                            }
                            bool after = true;
                            for (int axis = 0; axis < 3 && after; ++axis) {
                                const auto& use = axis <= k ? box : old;
                                after = bb.minimum[axis] <= use.maximum[axis] && bb.maximum[axis] >= use.minimum[axis];
                            }
                            if (!before && after) {
                                const bool up = box.minimum[k] > old.minimum[k];
                                return { k, up ? bb.minimum[k] : -bb.maximum[k] };
                            }
                        }
                        return { 3, static_cast<float>(i) };
                    };
                    std::stable_sort(added.begin(), added.end(), [&](std::uint32_t l, std::uint32_t r) {
                        const auto a = keyOf(l);
                        const auto b = keyOf(r);
                        return a.axis != b.axis ? a.axis < b.axis : a.edge < b.edge;
                    });
                } else if (addOrder != "index" && addOrder != "sweep") {
                    const auto keyOf = [&](std::uint32_t i) -> float {
                        const auto& bb = world_.Instance(i).worldBounds;
                        switch (addOrder[0]) {
                        case 'x': return bb.minimum[0];
                        case 'X': return -bb.maximum[0];
                        case 'y': return bb.minimum[1];
                        case 'Y': return -bb.maximum[1];
                        case 'z': return bb.minimum[2];
                        case 'Z': return -bb.maximum[2];
                        default: return -static_cast<float>(i);
                        }
                    };
                    std::stable_sort(added.begin(), added.end(), [&](std::uint32_t l, std::uint32_t r) {
                        return keyOf(l) < keyOf(r);
                    });
                }
                list.insert(list.end(), added.begin(), added.end());
                previous = box;
    }

    void NgioImprovedAudit::Add(std::string_view cause, std::uint64_t n)
    {
        const auto found = counts.find(cause);
        if (found != counts.end()) {
            found->second += n;
        } else {
            counts.emplace(std::string(cause), n);
        }
    }

    void NgioImprovedAudit::AddObject(std::string_view cause, std::string_view object)
    {
        auto slot = objects.find(cause);
        if (slot == objects.end()) {
            slot = objects.emplace(std::string(cause),
                std::map<std::string, std::uint64_t, std::less<>>{}).first;
        }
        const auto found = slot->second.find(object);
        if (found != slot->second.end()) {
            ++found->second;
        } else {
            slot->second.emplace(std::string(object), 1u);
        }
    }

    void NgioImprovedAudit::Merge(const NgioImprovedAudit& other)
    {
        for (const auto& [cause, n] : other.counts) {
            Add(cause, n);
        }
        for (const auto& [cause, map] : other.objects) {
            auto& mine = objects[cause];
            for (const auto& [object, n] : map) {
                mine[object] += n;
            }
        }
    }

    namespace
    {
        std::mutex auditMutex;
        NgioImprovedAudit auditTotal;
    }

    void NgioImprovedAuditCollect(const NgioImprovedAudit& audit)
    {
        const std::lock_guard lock(auditMutex);
        auditTotal.Merge(audit);
    }

    NgioImprovedAudit NgioImprovedAuditTotal()
    {
        const std::lock_guard lock(auditMutex);
        return auditTotal;
    }

    NgioWorldSceneQuery::~NgioWorldSceneQuery()
    {
        if (settings_.audit && !audit_.counts.empty()) {
            NgioImprovedAuditCollect(audit_);
        }
    }

    // Research (OGC_IMPROVED_AUDIT). The Improved test here is the grass
    // instance's own space: a capsule from z - depth to the top of the
    // grass bounds (OBND max z), as wide as the bounds' larger half-span,
    // against every object (no load window), NGIO's layers. Each check
    // gets one primary cause against Match NGIO's decision, plus the
    // gaps a kept instance may still have (#5, #6, #8, #9).
    template <typename Present>
    void NgioWorldSceneQuery::Audit(const GrassSceneCandidate& candidate,
        const std::optional<NgioCapsuleHit>& hit, Present&& present) const
    {
        auto& a = audit_;
        const auto& p = candidate.terrainPosition;
        float height = 1.0F;
        float half = settings_.radius;
        if (const auto& b = candidate.objectBounds) {
            height = std::max(1.0F, static_cast<float>(b->maximum[2]));
            const float spanX = std::abs(static_cast<float>(b->maximum[0]) - b->minimum[0]);
            const float spanY = std::abs(static_cast<float>(b->maximum[1]) - b->minimum[1]);
            if (std::max(spanX, spanY) > 0.0F) {
                half = 0.5F * std::max(spanX, spanY);
            }
        } else {
            a.Add("grass-without-bounds");
        }
        const auto any = [](const auto&) { return true; };
        const auto every = [this](const NgioInstance& instance) {
            return !(settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
                (*settings_.ignoredInstances)[world_.InstanceIndex(instance)]);
        };
        const std::array<float, 3> low{ p[0], p[1], p[2] - settings_.depth };
        const std::array<float, 3> top{ p[0], p[1], p[2] + height };
        const auto volume = [&](float radius, auto&& filter, std::uint64_t mask) {
            return world_.QueryCapsule(*worldspace_, low, top, radius, mask, any, filter);
        };
        const auto name = [&](std::uint32_t index) {
            const auto& instance = world_.Instance(index);
            char text[96];
            std::snprintf(text, sizeof text, "%s:%06X", instance.basePlugin.c_str(),
                instance.baseLocalId);
            return std::string(text);
        };
        // The nearest surface straight above the ground point, and which
        // way it faces: D down (an underside: open below), U up (seen from
        // behind: the point is inside a solid, if the winding is outward),
        // H a hull (hit from outside), N nothing within 4096 units.
        struct Above
        {
            char facing{ 'N' };
            float gap{};
            std::uint32_t instance{};
        };
        std::optional<Above> aboveMemo;
        const auto above = [&]() -> const Above& {
            if (aboveMemo) {
                return *aboveMemo;
            }
            constexpr float kUp = 4096.0F;
            const auto hits = world_.CastRay(*worldspace_, p,
                { p[0], p[1], p[2] + kUp }, settings_.layerMask, every);
            Above result;
            const NgioRayHit* nearest = nullptr;
            for (const auto& h : hits) {
                if (!nearest || h.fraction < nearest->fraction) {
                    nearest = &h;
                }
            }
            if (nearest) {
                result.gap = nearest->fraction * kUp;
                result.instance = nearest->instance;
                const auto& instance = world_.Instance(nearest->instance);
                const auto& model = world_.Model(instance.model);
                const auto& piece = model.pieces[nearest->piece];
                if (piece.pointCount == 3) {
                    const auto v0 = instance.toWorld.Apply(model.points[piece.firstPoint]);
                    const auto v1 = instance.toWorld.Apply(model.points[piece.firstPoint + 1]);
                    const auto v2 = instance.toWorld.Apply(model.points[piece.firstPoint + 2]);
                    const float ax = v1[0] - v0[0], ay = v1[1] - v0[1];
                    const float bx = v2[0] - v0[0], by = v2[1] - v0[1];
                    result.facing = ax * by - ay * bx > 0.0F ? 'U' : 'D';
                } else {
                    result.facing = 'H';
                }
            }
            aboveMemo = result;
            return *aboveMemo;
        };
        const auto gapBucket = [](float gap) {
            return gap < 50.0F ? "<50" : gap < 100.0F ? "50-100" :
                gap < 150.0F ? "100-150" : ">=150";
        };
        a.Add("checks");
        a.Add(half < 15.0F ? "footprint-half/<15" : half < 30.0F ? "footprint-half/15-30" :
            half < 60.0F ? "footprint-half/30-60" : "footprint-half/>=60");
        a.Add(height < 15.0F ? "grass-height/<15" : height < 30.0F ? "grass-height/15-30" :
            height < 60.0F ? "grass-height/30-60" : "grass-height/>=60");
        const auto improved = volume(half, every, settings_.layerMask);
        const auto improvedHalf = volume(half * 0.5F, every, settings_.layerMask);
        if (hit) {
            a.Add("ngio-removed");
            if (improved) {
                a.Add("removed-by-both");
            } else if (!volume(settings_.radius, present, settings_.layerMask)) {
                // NGIO's hit is above the grass: an overhang with room.
                const auto& up = above();
                const std::string cause = std::string("kept/1-overhang-room/surface-") + up.facing;
                a.Add("kept/1-overhang-room");
                a.Add(cause);
                a.Add(cause + "/gap" + gapBucket(up.gap));
                a.AddObject("kept/1-overhang-room", name(hit->instance));
                if (up.facing != 'N') {
                    a.AddObject(cause, name(up.instance));
                }
            } else {
                a.Add("kept/3-narrower-than-ngio");
                a.AddObject("kept/3-narrower-than-ngio", name(hit->instance));
            }
            if (!improvedHalf) {
                a.Add("half-footprint/kept-of-ngio-removed");
            }
        } else {
            a.Add("ngio-kept");
            if (improved) {
                if (volume(half, present, settings_.layerMask)) {
                    a.Add("removed/2-footprint-clip");
                    a.AddObject("removed/2-footprint-clip", name(improved->instance));
                } else {
                    a.Add("removed/4-outside-ngio-grid");
                    a.AddObject("removed/4-outside-ngio-grid", name(improved->instance));
                }
            } else {
                a.Add("kept-by-both");
            }
            if (improvedHalf) {
                a.Add("half-footprint/removed-of-ngio-kept");
            }
        }
        if (improved) {
            return;
        }
        // Kept by the Improved test: what could still hide it?
        if (const auto anyLayer = volume(half, every, ~0ull)) {
            const auto& instance = world_.Instance(anyLayer->instance);
            const auto layer = world_.Model(instance.model).pieces[anyLayer->piece].layer;
            a.Add("kept-but/8-excluded-layer");
            a.Add("kept-but/8-excluded-layer/" + std::to_string(layer));
            a.AddObject("kept-but/8-excluded-layer", name(anyLayer->instance) + " layer " +
                std::to_string(layer));
            if (volume(settings_.radius, every, ~0ull)) {
                a.Add("kept-but/8-excluded-layer/at-ngio-radius");
            }
        }
        if (settings_.auditBoxes && settings_.auditBoxKind) {
            if (const auto box = settings_.auditBoxes->QueryCapsule(*worldspace_, low, top,
                    half, ~0ull, any, any)) {
                const auto& kind = (*settings_.auditBoxKind)[box->instance];
                const auto& instance = settings_.auditBoxes->Instance(box->instance);
                char text[96];
                std::snprintf(text, sizeof text, "%s:%06X", instance.basePlugin.c_str(),
                    instance.baseLocalId);
                const auto reason = kind.substr(0, kind.find(' '));
                a.Add("kept-but/5-6-box");
                a.Add("kept-but/5-6-box/" + kind);
                a.AddObject("kept-but/5-6-box/" + reason, text + std::string(" ") + kind);
                if (settings_.auditBoxes->QueryCapsule(*worldspace_, low, top,
                        settings_.radius, ~0ull, any, any)) {
                    a.Add("kept-but/5-6-box/at-ngio-radius");
                }
            }
        }
        const auto& up = above();
        if (up.facing == 'U') {
            a.Add("kept-but/9-buried");
            a.Add(std::string("kept-but/9-buried/gap") + gapBucket(up.gap));
            a.AddObject("kept-but/9-buried", name(up.instance));
        }
    }

    std::optional<std::uint32_t> NgioWorldSceneQuery::SolidAbove(
        const std::array<float, 3>& p) const
    {
        constexpr float kUp = 4096.0F;
        const auto every = [this](const NgioInstance& instance) {
            return !(settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
                (*settings_.ignoredInstances)[world_.InstanceIndex(instance)]);
        };
        // Nearest hit, ties to the lower instance.
        const auto nearest = world_.NearestRay(*worldspace_, p, { p[0], p[1], p[2] + kUp },
            settings_.layerMask | (1ull << kNgioVisualLayer), every);
        if (!nearest) {
            return std::nullopt;
        }
        const auto& instance = world_.Instance(nearest->instance);
        const auto& model = world_.Model(instance.model);
        const auto& piece = model.pieces[nearest->piece];
        if (piece.pointCount != 3) {
            return std::nullopt;  // a convex piece hit from outside
        }
        const auto v0 = instance.toWorld.Apply(model.points[piece.firstPoint]);
        const auto v1 = instance.toWorld.Apply(model.points[piece.firstPoint + 1]);
        const auto v2 = instance.toWorld.Apply(model.points[piece.firstPoint + 2]);
        const float up = (v1[0] - v0[0]) * (v2[1] - v0[1]) - (v1[1] - v0[1]) * (v2[0] - v0[0]);
        if (up > 0.0F) {
            return nearest->instance;
        }
        return std::nullopt;
    }

    // --improved (ADR 0125). Deterministic: QueryCapsule returns the lowest
    // instance index that touches, CastRay sorts by instance.
    GrassSceneQueryResult NgioWorldSceneQuery::EvaluateImproved(
        const GrassSceneCandidate& candidate) const
    {
        GrassSceneQueryResult result;
        const auto& p = candidate.terrainPosition;
        float height = 1.0F;
        float footprint = settings_.radius;
        if (const auto& b = candidate.objectBounds) {
            height = std::max(1.0F, static_cast<float>(b->maximum[2]));
            const float spanX = std::abs(static_cast<float>(b->maximum[0]) - b->minimum[0]);
            const float spanY = std::abs(static_cast<float>(b->maximum[1]) - b->minimum[1]);
            // A capsule of radius r is 2r across: a share f of the width is
            // radius f * width / 2.
            footprint = std::max(footprint,
                0.5F * settings_.improvedFootprint * std::max(spanX, spanY));
        }
        const auto any = [](const auto&) { return true; };
        const auto every = [this](const NgioInstance& instance) {
            return !(settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
                (*settings_.ignoredInstances)[world_.InstanceIndex(instance)]);
        };
        const std::array<float, 3> low{ p[0], p[1], p[2] - settings_.depth };
        const std::array<float, 3> top{ p[0], p[1], p[2] + height };
        constexpr std::uint64_t kTrunks = 1ull << 9u;  // SKYRIMCOLLISIONLAYER L_TREES
        // Visual meshes of objects without collision (#7) count as objects.
        const std::uint64_t mask = settings_.layerMask | (1ull << kNgioVisualLayer) |
            (1ull << kNgioVisualOpenLayer);
        // In order, first hit decides: own space at NGIO's radius, then the
        // footprint, then trunks, then a solid above.
        const auto own = world_.QueryCapsule(*worldspace_, low, top,
            settings_.radius, mask, any, every);
        std::optional<NgioCapsuleHit> foot;
        if (!own && footprint > settings_.radius) {
            // The wide capsule stays inside the grass's own span, z - depth
            // to its top: its round ends would otherwise reach a radius
            // below the ground and hit rocks buried under the terrain.
            float lo = p[2] - settings_.depth + footprint;
            float hi = p[2] + height - footprint;
            if (hi < lo) {
                lo = hi = 0.5F * (p[2] - settings_.depth + p[2] + height);
            }
            foot = world_.QueryCapsule(*worldspace_, { p[0], p[1], lo }, { p[0], p[1], hi },
                footprint, mask, any, every);
        }
        std::optional<NgioCapsuleHit> trunk;
        if (!own && !foot && settings_.improvedTrunks && !(settings_.layerMask & kTrunks)) {
            trunk = world_.QueryCapsule(*worldspace_, low, top,
                settings_.radius, kTrunks, any, every);
        }
        std::optional<std::uint32_t> solid;
        if (!own && !foot && !trunk) {
            solid = SolidAbove(p);
        }
        const bool reject = own || foot || trunk || solid;
        if (reject) {
            ++rejections_;
            result.status = GrassSceneQueryStatus::rejected;
        }
        if (settings_.audit) {
            // Research: the change against Match NGIO's decision.
            const auto present = [this](const NgioInstance& instance) {
                if (settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
                    (*settings_.ignoredInstances)[world_.InstanceIndex(instance)]) {
                    return false;
                }
                if (!settings_.loadCentre || instance.persistent) {
                    return true;
                }
                const auto& centre = *settings_.loadCentre;
                const auto ring = std::max(std::abs(instance.cell[0] - centre[0]),
                    std::abs(instance.cell[1] - centre[1]));
                return ring <= settings_.gridHalf ||
                    (instance.large && ring <= settings_.largeHalf);
            };
            const auto ngio = world_.QueryCapsule(*worldspace_,
                { p[0], p[1], p[2] - settings_.depth }, { p[0], p[1], p[2] + settings_.height },
                settings_.radius, settings_.layerMask, any, present);
            const auto name = [&](std::uint32_t index) {
                const auto& instance = world_.Instance(index);
                char text[96];
                std::snprintf(text, sizeof text, "%s:%06X", instance.basePlugin.c_str(),
                    instance.baseLocalId);
                return std::string(text);
            };
            audit_.Add("improved/checks");
            // A removal NGIO would not make, decided by a visual mesh.
            const auto visualHit = [&](std::uint32_t index) {
                const auto& model = world_.Model(world_.Instance(index).model);
                return !model.pieces.empty() && (model.pieces.front().layer == kNgioVisualLayer ||
                    model.pieces.front().layer == kNgioVisualOpenLayer);
            };
            const std::optional<std::uint32_t> decider = own ? std::optional(own->instance) :
                foot ? std::optional(foot->instance) : solid;
            if (!ngio && reject && decider && visualHit(*decider)) {
                audit_.Add("improved/removed-visual-mesh");
                audit_.Add(own ? "improved/removed-visual-mesh/own-space" :
                    foot ? "improved/removed-visual-mesh/footprint" :
                    "improved/removed-visual-mesh/inside");
                audit_.AddObject("improved/removed-visual-mesh", name(*decider));
            }
            if (ngio && !reject) {
                audit_.Add("improved/kept-room-under-object");
                audit_.AddObject("improved/kept-room-under-object", name(ngio->instance));
            } else if (!ngio && own) {
                audit_.Add("improved/removed-object-outside-ngio-grid");
                audit_.AddObject("improved/removed-object-outside-ngio-grid", name(own->instance));
            } else if (!ngio && foot) {
                audit_.Add("improved/removed-footprint-clip");
                audit_.AddObject("improved/removed-footprint-clip", name(foot->instance));
            } else if (!ngio && trunk) {
                audit_.Add("improved/removed-trunk");
                audit_.AddObject("improved/removed-trunk", name(trunk->instance));
            } else if (!ngio && solid) {
                audit_.Add("improved/removed-inside-solid");
                audit_.AddObject("improved/removed-inside-solid", name(*solid));
            } else if (ngio) {
                audit_.Add(solid ? "improved/removed-by-both/inside-solid" :
                    trunk ? "improved/removed-by-both/trunk" :
                    foot ? "improved/removed-by-both/footprint" :
                    "improved/removed-by-both/own-space");
            } else {
                audit_.Add("improved/kept-by-both");
            }
            // Research: OGC_IMPROVED_SAMPLES=N writes every Nth changed check
            // (position, class, instance) to stderr as IMPSAMPLE lines.
            static const unsigned every_n = [] {
                const char* t = std::getenv("OGC_IMPROVED_SAMPLES");
                return t ? static_cast<unsigned>(std::strtoul(t, nullptr, 10)) : 0u;
            }();
            static std::atomic<std::uint64_t> sampleCounter{ 0 };
            const bool changed = (ngio != std::nullopt) != reject;
            const auto key = every_n && changed ? sampleCounter++ : 1u;
            if (every_n && changed && key % every_n == 0) {
                const std::uint32_t instance = !reject ? ngio->instance :
                    own ? own->instance : foot ? foot->instance :
                    trunk ? trunk->instance : *solid;
                char head[256];
                std::snprintf(head, sizeof head, "IMPSAMPLE %llu %s %u %.3f %.3f %.3f %.1f %u %s\n",
                    static_cast<unsigned long long>(key),
                    !reject ? "kept" : decider && visualHit(*decider) ? "visual" :
                    own ? "outside-grid" : foot ? "footprint" :
                    trunk ? "trunk" : "inside-solid",
                    *worldspace_, p[0], p[1], p[2], height, instance, name(instance).c_str());
                // Slices of every triangle near the point in the planes
                // y = p.y (axis x) and x = p.x (axis y): IMPSLICE lines with
                // the segment (horizontal, z) and whether the triangle faces up.
                std::string lines;
                CollisionAabb box;
                box.minimum = { p[0] - 400.0F, p[1] - 400.0F, p[2] - 400.0F };
                box.maximum = { p[0] + 400.0F, p[1] + 400.0F, p[2] + 1200.0F };
                std::vector<std::uint32_t> near;
                world_.InstancesInBox(*worldspace_, box, near);
                for (const auto index : near) {
                    const auto& inst = world_.Instance(index);
                    const auto& model = world_.Model(inst.model);
                    for (const auto& piece : model.pieces) {
                        if (piece.pointCount != 3 || !(((mask | kTrunks) >> piece.layer) & 1u)) continue;
                        const std::array<std::array<float, 3>, 3> v{
                            inst.toWorld.Apply(model.points[piece.firstPoint]),
                            inst.toWorld.Apply(model.points[piece.firstPoint + 1]),
                            inst.toWorld.Apply(model.points[piece.firstPoint + 2]) };
                        const float nz = (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) -
                            (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]);
                        for (int axis = 0; axis < 2; ++axis) {
                            const int c = axis == 0 ? 1 : 0;  // the fixed coordinate
                            const int h = axis == 0 ? 0 : 1;  // the drawn coordinate
                            const float plane = p[static_cast<std::size_t>(c)];
                            std::array<std::array<float, 2>, 2> seg{};
                            int found = 0;
                            for (int e = 0; e < 3 && found < 2; ++e) {
                                const auto& a = v[static_cast<std::size_t>(e)];
                                const auto& b = v[static_cast<std::size_t>((e + 1) % 3)];
                                const float da = a[static_cast<std::size_t>(c)] - plane;
                                const float db = b[static_cast<std::size_t>(c)] - plane;
                                if ((da < 0.0F) == (db < 0.0F) || da == db) continue;
                                const float t = da / (da - db);
                                seg[static_cast<std::size_t>(found++)] = {
                                    a[static_cast<std::size_t>(h)] + t * (b[static_cast<std::size_t>(h)] - a[static_cast<std::size_t>(h)]),
                                    a[2] + t * (b[2] - a[2]) };
                            }
                            if (found < 2) continue;
                            const float centre = p[static_cast<std::size_t>(h)];
                            if (std::max(seg[0][0], seg[1][0]) < centre - 400.0F ||
                                std::min(seg[0][0], seg[1][0]) > centre + 400.0F) continue;
                            char text[160];
                            std::snprintf(text, sizeof text, "IMPSLICE %llu %c %.1f %.1f %.1f %.1f %d %u\n",
                                static_cast<unsigned long long>(key), axis == 0 ? 'x' : 'y',
                                seg[0][0] - centre, seg[0][1] - p[2], seg[1][0] - centre, seg[1][1] - p[2],
                                nz > 0.0F ? 1 : 0, index);
                            lines += text;
                        }
                    }
                }
                std::fprintf(stderr, "%s%s", head, lines.c_str());
            }
        }
        return result;
    }

    GrassSceneQueryResult NgioWorldSceneQuery::Evaluate(
        const GrassSceneCandidate& candidate) const
    {
        GrassSceneQueryResult result;
        // Ignored grass returns before the phantom cast, so it neither
        // checks nor sizes the capsule.
        if (settings_.ignoredGrass &&
            settings_.ignoredGrass->contains(candidate.runtimeGrassFormId)) {
            if (settings_.audit) {
                audit_.Add("ignored-grass");
            }
            return result;
        }
        if (!firstRadius_) {
            firstRadius_ = NgioCheckRadius(settings_, candidate.objectBounds);
        }
        if (!worldspace_) {
            if (settings_.audit) {
                audit_.Add("no-scene-worldspace");
            }
            return result;
        }
        ++checks_;
        const auto& p = candidate.terrainPosition;
        const auto any = [](const auto&) { return true; };
        if (settings_.improved) {
            return EvaluateImproved(candidate);
        }
        const auto present = [this](const NgioInstance& instance) {
            if (settings_.ignoredInstances && !settings_.ignoredInstances->empty() &&
                (*settings_.ignoredInstances)[world_.InstanceIndex(instance)]) {
                return false;
            }
            if (!settings_.loadCentre || instance.persistent) {
                return true;
            }
            const auto& centre = *settings_.loadCentre;
            const auto ring = std::max(std::abs(instance.cell[0] - centre[0]),
                std::abs(instance.cell[1] - centre[1]));
            return ring <= settings_.gridHalf ||
                (instance.large && ring <= settings_.largeHalf);
        };
        const auto capsule = [&](auto&& filter) {
            return world_.QueryCapsule(
                *worldspace_,
                { p[0], p[1], p[2] - settings_.depth },
                { p[0], p[1], p[2] + settings_.height },
                settings_.radius,
                settings_.layerMask,
                any,
                filter);
        };
        std::optional<NgioCapsuleHit> hit;
        std::optional<NgioCapsuleHit> cliffHit;
        bool moved = false;
        const bool cliffs = settings_.cliffs && settings_.cliffInstances &&
            !settings_.cliffInstances->empty();
        if (!cliffs) {
            hit = capsule(present);
        } else {
            const auto isCliff = [this](const NgioInstance& instance) {
                return (*settings_.cliffInstances)[world_.InstanceIndex(instance)] != 0;
            };
            const auto object = capsule([&](const NgioInstance& i) { return present(i) && !isCliff(i); });
            const auto cliff = capsule([&](const NgioInstance& i) { return present(i) && isCliff(i); });
            // Research: OGC_NGIO_TRACE_BOTH prints every overlapping instance
            // when a capsule touches both a cliff and another object.
            static const bool traceBoth = std::getenv("OGC_NGIO_TRACE_BOTH") != nullptr;
            if (traceBoth && cliff && object) {
                std::vector<std::uint32_t> seen;
                std::string line = "NGIOBOTH " + std::to_string(p[0]) + " " + std::to_string(p[1]) + " " +
                    std::to_string(p[2]);
                for (;;) {
                    const auto next = capsule([&](const NgioInstance& i) {
                        const auto index = world_.InstanceIndex(i);
                        return present(i) && std::find(seen.begin(), seen.end(), index) == seen.end();
                    });
                    if (!next || seen.size() > 16) {
                        break;
                    }
                    seen.push_back(next->instance);
                    const auto& inst = world_.Instance(next->instance);
                    char buffer[512];
                    std::snprintf(buffer, sizeof buffer, " | %u %c ref %s:%06X base %s:%06X cell %d,%d pos %.1f,%.1f,%.1f min %.1f,%.1f,%.1f%s%s",
                        next->instance, isCliff(inst) ? 'C' : 'O', inst.referencePlugin.c_str(), inst.referenceLocalId,
                        inst.basePlugin.c_str(), inst.baseLocalId, inst.cell[0], inst.cell[1],
                        inst.toWorld.translation[0], inst.toWorld.translation[1], inst.toWorld.translation[2],
                        inst.worldBounds.minimum[0], inst.worldBounds.minimum[1], inst.worldBounds.minimum[2],
                        inst.persistent ? " persistent" : "", inst.large ? " large" : "");
                    line += buffer;
                }
                std::fprintf(stderr, "%s\n", line.c_str());
            }
            // The phantom's collector keeps only the first body it meets.
            using Order = NgioCapsuleSettings::CliffOrder;
            bool hitCliff = cliff && (!object || settings_.cliffOrder == Order::cliffFirst ||
                (settings_.cliffOrder == Order::lowestInstance && cliff->instance < object->instance));
            if (settings_.cliffOrder == Order::phantom) {
                // Research switches: OGC_NGIO_PHANTOM_TOL (box growth),
                // OGC_NGIO_PHANTOM_REMOVE=copy (ordered removal; default swap),
                // OGC_NGIO_PHANTOM_ADD=x (new bodies by box min x; default index).
                static const float tol = [] {
                    const char* t = std::getenv("OGC_NGIO_PHANTOM_TOL");
                    return t ? std::strtof(t, nullptr) : 14.0F;
                }();
                CollisionAabb box;
                const std::array<float, 3> a{ p[0], p[1], p[2] - settings_.depth };
                const std::array<float, 3> b{ p[0], p[1], p[2] + settings_.height };
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    box.minimum[axis] = std::min(a[axis], b[axis]) - settings_.radius - tol;
                    box.maximum[axis] = std::max(a[axis], b[axis]) + settings_.radius + tol;
                }
                UpdatePhantom(phantomList_, phantomBox_, box);
                const auto& list = phantomList_;
                static const bool reverse = [] {
                    const char* t = std::getenv("OGC_NGIO_PHANTOM_REVERSE");
                    return !t || t[0] != '0';
                }();
                if (cliff && object) {
                    std::vector<std::uint32_t> order(list);
                    if (reverse) {
                        std::reverse(order.begin(), order.end());
                    }
                    for (const auto index : order) {
                        if (index == cliff->instance || index == object->instance) {
                            hitCliff = index == cliff->instance;
                            break;
                        }
                        // Another overlapping body that the capsule really touches comes first.
                        const auto touched = capsule([&](const NgioInstance& i) {
                            return world_.InstanceIndex(i) == index && present(i);
                        });
                        if (touched) {
                            hitCliff = isCliff(world_.Instance(index));
                            break;
                        }
                    }
                }
            }
            if (traceBoth && cliff && object) {
                std::fprintf(stderr, "NGIOCHOICE %f %f %f %c\n", p[0], p[1], p[2], hitCliff ? 'C' : 'O');
            }
            hit = object ? object : cliff;
            if (hitCliff) {
                cliffHit = cliff;
                bool fitsToSlope = false;
                const auto relocation = CreateGrassCliff(candidate, present, fitsToSlope);
                result.forceFitToSlope = fitsToSlope;
                if (relocation) {
                    ++relocations_;
                    moved = true;
                    hit.reset();
                    result.status = GrassSceneQueryStatus::relocated;
                    result.relocatedHeight = relocation->first;
                    result.relocatedNormal = relocation->second;
                } else {
                    // falseCliff: CanPlaceGrass again with cliff hits ignored.
                    ++checks_;
                    hit = object;
                }
            }
        }
        if (hit) {
            ++rejections_;
            result.status = GrassSceneQueryStatus::rejected;
        }
        if (settings_.audit) {
            if (moved) {
                audit_.Add("cliff-relocated");
            } else {
                Audit(candidate, hit, present);
            }
        }
        // Research: OGC_NGIO_TRACE_CELL=X,Y prints every check in that cell,
        // inputs as hex floats, with the clearance to the nearest piece.
        static const auto traceCell = []() -> std::optional<std::array<std::int32_t, 2>> {
            const char* text = std::getenv("OGC_NGIO_TRACE_CELL");
            std::array<std::int32_t, 2> cell{};
            if (!text || std::sscanf(text, "%d,%d", &cell[0], &cell[1]) != 2) {
                return std::nullopt;
            }
            return cell;
        }();
        // Research: OGC_NGIO_TRACE_HITS=WORLD prints every hit or cliff attempt in that world.
        static const std::optional<std::uint32_t> traceHitsWorld = []() -> std::optional<std::uint32_t> {
            const char* text = std::getenv("OGC_NGIO_TRACE_HITS");
            if (!text) {
                return std::nullopt;
            }
            return static_cast<std::uint32_t>(std::strtoul(text, nullptr, 0));
        }();
        static const bool traceAll = std::getenv("OGC_NGIO_TRACE_ALL") != nullptr;
        if (traceAll && traceHitsWorld && worldspace_ == traceHitsWorld) {
            std::fprintf(stderr, "NGIOPOS %.1f %.1f %.1f %d %d\n", p[0], p[1], p[2], hit ? 1 : 0, cliffHit ? 1 : 0);
        }
        const bool traceHit = !traceAll && traceHitsWorld && worldspace_ == traceHitsWorld && (hit || cliffHit);
        if (traceHit || (traceCell &&
            static_cast<std::int32_t>(std::floor(p[0] / 4096.0F)) == (*traceCell)[0] &&
            static_cast<std::int32_t>(std::floor(p[1] / 4096.0F)) == (*traceCell)[1])) {
            static std::once_flag dumped;
            std::call_once(dumped, [this] {
                const char* text = std::getenv("OGC_NGIO_TRACE_INSTANCE");
                if (!text) return;
                const auto& inst = world_.Instance(static_cast<std::uint32_t>(std::strtoul(text, nullptr, 10)));
                const auto& t = inst.toWorld;
                std::fprintf(stderr, "NGIOINST ref %s:%06X model %u scale %.9g\n",
                    inst.referencePlugin.c_str(), inst.referenceLocalId, inst.model, t.scale);
                for (const auto& row : t.rotation)
                    std::fprintf(stderr, "NGIOINST rot %.9g %.9g %.9g\n", row[0], row[1], row[2]);
                std::fprintf(stderr, "NGIOINST pos %.9g %.9g %.9g\n",
                    t.translation[0], t.translation[1], t.translation[2]);
                const auto& model = world_.Model(inst.model);
                for (std::size_t k = 0; k < model.pieces.size(); ++k) {
                    const auto& pc = model.pieces[k];
                    std::fprintf(stderr, "NGIOPIECE %zu layer %u radius %.9g n %u\n", k, pc.layer, pc.radius, pc.pointCount);
                    for (std::uint32_t q = 0; q < pc.pointCount; ++q) {
                        const auto& pt = model.points[pc.firstPoint + q];
                        std::fprintf(stderr, "NGIOPT %zu %.9g %.9g %.9g\n", k, pt[0], pt[1], pt[2]);
                    }
                }
            });
            std::uint32_t instance = 0;
            std::uint32_t piece = 0;
            const float clearance = traceHit ? 0.0F : world_.MinimumClearance(*worldspace_,
                { p[0], p[1], p[2] - settings_.depth },
                { p[0], p[1], p[2] + settings_.height },
                settings_.radius, settings_.layerMask, 4.0F, &instance, &piece);
            if (traceHit && hit) {
                instance = hit->instance;
            }
            std::fprintf(stderr, "NGIOCHECK %a %a %a r %a hit %d clear %.9g %a inst %u piece %u cliff %d moved %d grass %x world %x\n",
                p[0], p[1], p[2], settings_.radius, hit ? 1 : 0,
                clearance, clearance, instance, piece, cliffHit ? static_cast<int>(cliffHit->instance) : -1,
                moved ? 1 : 0, candidate.runtimeGrassFormId, worldspace_.value_or(0));
        }
        return result;
    }
}

