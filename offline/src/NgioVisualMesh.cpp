// --improved, visual meshes (ADR 0125 #7). For a model without usable
// collision, the triangles of the shapes that look solid. Block layouts
// follow nifly (https://github.com/ousnius/nifly at 965a1da, GPL-3.0):
// src/Objects.cpp NiObjectNET::Sync, src/Geometry.cpp BSTriShape::Sync
// (:438-600) and BSLODTriShape::Sync (:2463), src/Shaders.cpp
// BSShaderProperty::Sync (:207), NiAlphaProperty::Sync (:946); the
// NiTriShape / NiTriShapeData walk is the one in NifGeometry.cpp. Skyrim LE
// (stream 83) and SE (stream 100) only; anything else is reported, not
// guessed. research/tools/nifly-shape-report prints the same fields from
// nifly for a cross-check.

#include "ogc/NgioCollisionWorld.h"
#include "ogc/NifBlockDirectory.h"
#include "ogc/NifSceneGraph.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <limits>
#include <string_view>
#include <vector>

namespace ogc
{
    namespace
    {
        class Reader
        {
        public:
            explicit Reader(std::span<const std::byte> bytes) noexcept : bytes_(bytes) {}

            template <typename T>
            [[nodiscard]] bool Read(T& value) noexcept
            {
                if (offset_ > bytes_.size() || bytes_.size() - offset_ < sizeof(T)) {
                    return false;
                }
                std::memcpy(&value, bytes_.data() + offset_, sizeof(T));
                offset_ += sizeof(T);
                return true;
            }
            [[nodiscard]] bool Skip(std::size_t count) noexcept
            {
                if (offset_ > bytes_.size() || bytes_.size() - offset_ < count) {
                    return false;
                }
                offset_ += count;
                return true;
            }
            [[nodiscard]] bool SkipArray(std::size_t count, std::size_t size) noexcept
            {
                return size == 0 || count <= (std::numeric_limits<std::size_t>::max)() / size ?
                    Skip(count * size) : false;
            }
            [[nodiscard]] std::size_t Offset() const noexcept { return offset_; }
            [[nodiscard]] std::size_t Size() const noexcept { return bytes_.size(); }
            [[nodiscard]] const std::byte* At(std::size_t offset) const noexcept
            {
                return bytes_.data() + offset;
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t offset_{};
        };

        // NiObjectNET: name, extra data refs, controller.
        [[nodiscard]] bool SkipObjectNet(Reader& reader) noexcept
        {
            std::uint32_t name{};
            std::uint32_t extra{};
            return reader.Read(name) && reader.Read(extra) && extra <= 4096u &&
                reader.SkipArray(extra, 4u) && reader.Skip(4u);
        }

        // NiAVObject after NiObjectNET (BS version > 34: no property list):
        // flags, transform, collision. Returns the local transform.
        [[nodiscard]] bool ReadAvObject(Reader& reader, NgioTransform& local) noexcept
        {
            std::uint32_t flags{};
            float m[9]{};
            if (!reader.Read(flags) || !reader.Read(local.translation[0]) ||
                !reader.Read(local.translation[1]) || !reader.Read(local.translation[2])) {
                return false;
            }
            for (float& value : m) {
                if (!reader.Read(value)) {
                    return false;
                }
            }
            for (int row = 0; row < 3; ++row) {
                for (int column = 0; column < 3; ++column) {
                    local.rotation[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] =
                        m[row * 3 + column];
                }
            }
            return reader.Read(local.scale) && reader.Skip(4u);
        }

        bool IsNode(std::string_view type) noexcept
        {
            static constexpr std::array<std::string_view, 17> nodes{
                "NiNode", "BSFadeNode", "BSLeafAnimNode", "BSTreeNode",
                "BSMultiBoundNode", "BSOrderedNode", "BSValueNode", "BSBlastNode",
                "BSDamageStage", "BSDebrisNode", "NiBillboardNode", "NiSwitchNode",
                "NiLODNode", "BSRangeNode", "NiBone", "NiSortAdjustNode",
                "BSMasterParticleSystem",
            };
            return std::find(nodes.begin(), nodes.end(), type) != nodes.end();
        }

        bool IsBsTriShape(std::string_view type) noexcept
        {
            return type == "BSTriShape" || type == "BSMeshLODTriShape" ||
                type == "BSSubIndexTriShape";
        }

        bool IsLegacyShape(std::string_view type) noexcept
        {
            return type == "NiTriShape" || type == "BSLODTriShape";
        }

        // Shader and alpha properties into the shape record.
        void ReadProperties(const NifBlockDirectory& dir, std::uint32_t shader,
            std::uint32_t alpha, NgioVisualShape& shape)
        {
            shape.shader = "-";
            if (shader != kNifNoReference) {
                if (const auto view = dir.Block(shader)) {
                    shape.shader = std::string(view->type);
                    Reader reader(view->bytes);
                    // BSLightingShaderProperty: the shader type comes before
                    // NiObjectNET (stream <= 139).
                    bool ok = true;
                    if (view->type == "BSLightingShaderProperty") {
                        ok = reader.Read(shape.shaderType);
                    }
                    if (ok && (view->type == "BSLightingShaderProperty" ||
                            view->type == "BSEffectShaderProperty" ||
                            view->type == "BSWaterShaderProperty" ||
                            view->type == "BSSkyShaderProperty")) {
                        ok = SkipObjectNet(reader) && reader.Read(shape.flags1) &&
                            reader.Read(shape.flags2);
                    }
                    if (!ok) {
                        shape.skipped = "bad-shader-block";
                    }
                }
            }
            if (alpha != kNifNoReference) {
                if (const auto view = dir.Block(alpha); view && view->type == "NiAlphaProperty") {
                    Reader reader(view->bytes);
                    shape.hasAlpha = SkipObjectNet(reader) && reader.Read(shape.alphaFlags) &&
                        reader.Read(shape.alphaThreshold);
                    if (!shape.hasAlpha) {
                        shape.skipped = "bad-alpha-block";
                    }
                }
            }
        }

        // Why a shape is not solid, or empty when it is: only opaque lit
        // shapes count (no effect, water or sky shader, no alpha blend or
        // test, no decal, no tree animation, no LOD or cloud shader type).
        std::string Verdict(const NgioVisualShape& shape)
        {
            if (!shape.skipped.empty()) return shape.skipped;
            if (shape.shader == "-") return "no-shader";
            if (shape.shader == "BSEffectShaderProperty") return "effect-shader";
            if (shape.shader == "BSWaterShaderProperty") return "water-shader";
            if (shape.shader != "BSLightingShaderProperty") return "other-shader";
            if (shape.hasAlpha && (shape.alphaFlags & 0x0001u)) return "alpha-blend";
            if (shape.hasAlpha && (shape.alphaFlags & 0x0200u)) return "alpha-test";
            // SLSF1 Decal (bit 26), Dynamic_Decal (bit 27).
            if (shape.flags1 & 0x0C000000u) return "decal";
            // SLSF2 Tree_Anim (bit 29).
            if (shape.flags2 & 0x20000000u) return "tree-anim";
            // BSLightingShaderType: 8 multitexture landscape, 9 LOD
            // landscape, 13 LOD objects, 15 LOD objects HD, 17 cloud,
            // 18 LOD landscape noise, 19 multitexture landscape LOD blend.
            switch (shape.shaderType) {
            case 8: case 9: case 13: case 15: case 17: case 18: case 19:
                return "lod-or-cloud";
            default: break;
            }
            return {};
        }

        struct Triangles
        {
            std::vector<std::array<float, 3>> points;
            std::vector<std::array<std::uint16_t, 3>> indices;
        };

        // BSTriShape after NiAVObject (SE stream 100). Fills the shader and
        // alpha refs; vertices and triangles when the shape carries them.
        bool ReadBsTriShape(Reader& reader, std::uint32_t& shader, std::uint32_t& alpha,
            NgioVisualShape& shape, Triangles& out)
        {
            std::uint32_t skin{};
            std::uint64_t desc{};
            std::uint16_t triangles{};
            std::uint16_t vertices{};
            std::uint32_t dataSize{};
            if (!reader.Skip(16u) || !reader.Read(skin) || !reader.Read(shader) ||
                !reader.Read(alpha) || !reader.Read(desc) || !reader.Read(triangles) ||
                !reader.Read(vertices) || !reader.Read(dataSize)) {
                shape.skipped = "malformed-shape";
                return false;
            }
            shape.vertices = vertices;
            shape.triangles = triangles;
            const auto flags = desc >> 44u;
            const std::size_t vertexSize = static_cast<std::size_t>(desc & 0xFu) * 4u;
            if (skin != kNifNoReference || (flags & 0x40u) != 0u) {
                shape.skipped = "skinned";
                return false;
            }
            if (dataSize == 0u || (flags & 0x1u) == 0u || vertexSize < 12u) {
                shape.skipped = "no-vertex-data";
                return false;
            }
            if (static_cast<std::size_t>(dataSize) !=
                    vertexSize * vertices + 6u * static_cast<std::size_t>(triangles) ||
                reader.Size() - reader.Offset() < dataSize) {
                shape.skipped = "malformed-shape";
                return false;
            }
            out.points.resize(vertices);
            const auto base = reader.Offset();
            for (std::size_t v = 0; v < vertices; ++v) {
                std::memcpy(out.points[v].data(), reader.At(base + v * vertexSize), 12u);
            }
            const auto tris = base + vertexSize * vertices;
            out.indices.resize(triangles);
            for (std::size_t t = 0; t < triangles; ++t) {
                std::memcpy(out.indices[t].data(), reader.At(tris + 6u * t), 6u);
            }
            return true;
        }

        // NiTriShapeData (streams 83 and 100), as NifGeometry.cpp walks it.
        bool ReadTriShapeData(std::span<const std::byte> bytes, NgioVisualShape& shape,
            Triangles& out)
        {
            Reader reader(bytes);
            std::uint32_t group{};
            std::uint16_t vertices{};
            std::uint8_t keep{};
            std::uint8_t compress{};
            std::uint8_t hasVertices{};
            if (!reader.Read(group) || !reader.Read(vertices) || !reader.Read(keep) ||
                !reader.Read(compress) || !reader.Read(hasVertices) || hasVertices > 1u) {
                return false;
            }
            out.points.resize(hasVertices ? vertices : 0u);
            for (auto& point : out.points) {
                if (!reader.Read(point[0]) || !reader.Read(point[1]) || !reader.Read(point[2])) {
                    return false;
                }
            }
            std::uint16_t vectorFlags{};
            std::uint32_t materialCrc{};
            std::uint8_t hasNormals{};
            std::uint8_t hasColors{};
            if (!reader.Read(vectorFlags) || !reader.Read(materialCrc) ||
                !reader.Read(hasNormals) || hasNormals > 1u ||
                (hasNormals && !reader.SkipArray(vertices, 12u)) ||
                (hasNormals && (vectorFlags & 0x1000u) && !reader.SkipArray(vertices, 24u)) ||
                !reader.Skip(16u) || !reader.Read(hasColors) || hasColors > 1u ||
                (hasColors && !reader.SkipArray(vertices, 16u)) ||
                !reader.SkipArray(static_cast<std::size_t>(vectorFlags & 0x3Fu) * vertices, 8u)) {
                return false;
            }
            std::uint16_t consistency{};
            std::uint32_t additional{};
            std::uint16_t triangles{};
            std::uint32_t points{};
            std::uint8_t hasTriangles{};
            if (!reader.Read(consistency) || !reader.Read(additional) ||
                !reader.Read(triangles) || !reader.Read(points) ||
                !reader.Read(hasTriangles) || hasTriangles > 1u) {
                return false;
            }
            shape.vertices = vertices;
            shape.triangles = triangles;
            out.indices.resize(hasTriangles ? triangles : 0u);
            for (auto& triangle : out.indices) {
                if (!reader.Read(triangle[0]) || !reader.Read(triangle[1]) ||
                    !reader.Read(triangle[2])) {
                    return false;
                }
            }
            return hasVertices == 1u && hasTriangles == 1u;
        }

        // NiTriShape / BSLODTriShape after NiAVObject.
        bool ReadLegacyShape(const NifBlockDirectory& dir, Reader& reader,
            std::uint32_t& shader, std::uint32_t& alpha, NgioVisualShape& shape, Triangles& out)
        {
            std::uint32_t data{};
            std::uint32_t skin{};
            std::uint32_t materials{};
            std::uint8_t dirty{};
            if (!reader.Read(data) || !reader.Read(skin) || !reader.Read(materials) ||
                materials > 4096u || !reader.SkipArray(materials, 8u) || !reader.Skip(4u) ||
                !reader.Read(dirty) || !reader.Read(shader) || !reader.Read(alpha)) {
                shape.skipped = "malformed-shape";
                return false;
            }
            if (skin != kNifNoReference) {
                shape.skipped = "skinned";
                return false;
            }
            const auto view = data != kNifNoReference ? dir.Block(data) : std::nullopt;
            if (!view || view->type != "NiTriShapeData") {
                shape.skipped = "no-vertex-data";
                return false;
            }
            if (!ReadTriShapeData(view->bytes, shape, out)) {
                shape.skipped = "malformed-shape-data";
                return false;
            }
            return true;
        }
    }

    NgioVisualExtract ExtractNgioVisualSolids(std::span<const std::byte> nifBytes)
    {
        NgioVisualExtract result;
        auto& model = result.model;
        std::uint32_t stream{};
        const auto directory = DecodeSkyrimNifBlockDirectory(nifBytes, true, stream);
        if (!directory) {
            model.error = "block directory: " + directory.error;
            return result;
        }
        const auto& dir = directory.directory;
        struct Visit
        {
            std::uint32_t block;
            NgioTransform world;
            int depth;
        };
        // Only the first root: a file can list loose shapes as further roots
        // (Effects\\FXrapidsBig01.nif), which no node places. Whether the
        // game draws them is Unknown, so they are reported, not used.
        std::vector<Visit> stack;
        const auto roots = dir.RootIndices();
        if (!roots.empty()) {
            stack.push_back({ roots.front(), NgioTransform{}, 0 });
        }
        if (roots.size() > 1u) {
            model.unsupported["<extra root>"] += static_cast<std::uint32_t>(roots.size() - 1u);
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
            if (!view) {
                continue;
            }
            const bool node = IsNode(view->type);
            const bool bsShape = IsBsTriShape(view->type);
            const bool legacy = IsLegacyShape(view->type);
            if (!node && !bsShape && !legacy) {
                if (view->type == "BSDynamicTriShape" || view->type == "NiTriStrips") {
                    ++model.unsupported[std::string(view->type)];
                }
                continue;
            }
            Reader reader(view->bytes);
            NgioTransform local;
            if (!SkipObjectNet(reader) || !ReadAvObject(reader, local)) {
                ++model.unsupported["<bad " + std::string(view->type) + ">"];
                continue;
            }
            // The root's own transform is replaced by the reference's.
            const auto world = visit.depth == 0 ? NgioTransform{} : visit.world.Compose(local);
            if (node) {
                std::uint32_t count{};
                if (!reader.Read(count) || count > 65536u) {
                    continue;
                }
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::uint32_t child{};
                    if (reader.Read(child) && child != kNifNoReference) {
                        stack.push_back({ child, world, visit.depth + 1 });
                    }
                }
                continue;
            }
            NgioVisualShape shape;
            shape.block = visit.block;
            shape.type = std::string(view->type);
            std::uint32_t shader = kNifNoReference;
            std::uint32_t alpha = kNifNoReference;
            Triangles triangles;
            const bool read = bsShape ?
                (stream == 100u ? ReadBsTriShape(reader, shader, alpha, shape, triangles) :
                    (shape.skipped = "unsupported-stream", false)) :
                ReadLegacyShape(dir, reader, shader, alpha, shape, triangles);
            ReadProperties(dir, shader, alpha, shape);
            if (shape.skipped.empty() && !read) {
                shape.skipped = "malformed-shape";
            }
            shape.skipped = Verdict(shape);
            shape.minimum = { std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                std::numeric_limits<float>::max() };
            shape.maximum = { -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
                -std::numeric_limits<float>::max() };
            for (const auto& triangle : triangles.indices) {
                if (triangle[0] >= triangles.points.size() || triangle[1] >= triangles.points.size() ||
                    triangle[2] >= triangles.points.size()) {
                    continue;
                }
                NgioConvexPiece piece;
                piece.firstPoint = static_cast<std::uint32_t>(model.points.size());
                piece.pointCount = 3;
                piece.layer = kNgioVisualLayer;
                piece.bounds.minimum = { std::numeric_limits<float>::max(),
                    std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
                piece.bounds.maximum = { -std::numeric_limits<float>::max(),
                    -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max() };
                for (const auto index : triangle) {
                    const auto point = world.Apply(triangles.points[index]);
                    for (std::size_t axis = 0; axis < 3; ++axis) {
                        shape.minimum[axis] = std::min(shape.minimum[axis], point[axis]);
                        shape.maximum[axis] = std::max(shape.maximum[axis], point[axis]);
                        piece.bounds.minimum[axis] = std::min(piece.bounds.minimum[axis], point[axis]);
                        piece.bounds.maximum[axis] = std::max(piece.bounds.maximum[axis], point[axis]);
                    }
                    if (shape.skipped.empty()) {
                        model.points.push_back(point);
                    }
                }
                if (shape.skipped.empty()) {
                    model.pieces.push_back(piece);
                }
            }
            result.shapes.push_back(std::move(shape));
        }

        std::map<std::array<long long, 6>, int> edges;
        const auto key = [](const std::array<float, 3>& p) {
            return std::array<long long, 3>{ std::llround(p[0] * 10.0), std::llround(p[1] * 10.0),
                std::llround(p[2] * 10.0) };
        };
        for (const auto& piece : model.pieces) {
            const auto& a = model.points[piece.firstPoint];
            const auto& b = model.points[piece.firstPoint + 1u];
            const auto& c = model.points[piece.firstPoint + 2u];
            result.volume += (static_cast<double>(a[0]) * (static_cast<double>(b[1]) * c[2] - static_cast<double>(b[2]) * c[1]) -
                static_cast<double>(a[1]) * (static_cast<double>(b[0]) * c[2] - static_cast<double>(b[2]) * c[0]) +
                static_cast<double>(a[2]) * (static_cast<double>(b[0]) * c[1] - static_cast<double>(b[1]) * c[0])) / 6.0;
            for (std::uint32_t e = 0; e < 3u; ++e) {
                auto u = key(model.points[piece.firstPoint + e]);
                auto v = key(model.points[piece.firstPoint + (e + 1u) % 3u]);
                if (v < u) {
                    std::swap(u, v);
                }
                ++edges[{ u[0], u[1], u[2], v[0], v[1], v[2] }];
            }
        }
        std::size_t paired = 0;
        for (const auto& [edge, count] : edges) {
            paired += count == 2 ? 1u : 0u;
        }
        result.pairedEdges = edges.empty() ? 0.0 : static_cast<double>(paired) / static_cast<double>(edges.size());
        result.closed = result.pairedEdges >= kNgioVisualClosedEdges && result.volume > 0.0;
        if (!result.closed) {
            for (auto& piece : model.pieces) {
                piece.layer = kNgioVisualOpenLayer;
            }
        }
        return result;
    }
}
