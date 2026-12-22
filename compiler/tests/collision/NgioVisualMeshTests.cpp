// ExtractNgioVisualSolids (ADR 0125 #7) on synthetic SSE NIFs: which shapes
// count as solid, the node transforms, closedness and the layers.
#include "ogc/collision/NgioCollisionWorld.h"
#include "ogc/nif/NifBlockDirectory.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using ogc::kNifNoReference;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    struct Bytes
    {
        std::vector<std::byte> data;

        template <class T>
        Bytes& Put(T value)
        {
            const auto raw = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
            data.insert(data.end(), raw.begin(), raw.end());
            return *this;
        }
        Bytes& Text(std::string_view text)
        {
            for (const char c : text) {
                data.push_back(static_cast<std::byte>(c));
            }
            return *this;
        }
    };

    struct Block
    {
        std::string type;
        std::vector<std::byte> bytes;
    };

    std::vector<std::byte> BuildNif(const std::vector<Block>& blocks,
        const std::vector<std::uint32_t>& roots)
    {
        std::vector<std::string> types;
        std::vector<std::uint16_t> typeIndex;
        for (const auto& block : blocks) {
            std::size_t index = 0;
            while (index < types.size() && types[index] != block.type) {
                ++index;
            }
            if (index == types.size()) {
                types.push_back(block.type);
            }
            typeIndex.push_back(static_cast<std::uint16_t>(index));
        }
        Bytes out;
        out.Text("Gamebryo File Format, Version 20.2.0.7\n");
        out.Put(std::uint32_t{ 0x14020007u }).Put(std::uint8_t{ 1u }).Put(std::uint32_t{ 12u });
        out.Put(static_cast<std::uint32_t>(blocks.size())).Put(std::uint32_t{ 100u });
        out.Put(std::uint8_t{ 0u }).Put(std::uint8_t{ 0u }).Put(std::uint8_t{ 0u });
        out.Put(static_cast<std::uint16_t>(types.size()));
        for (const auto& type : types) {
            out.Put(static_cast<std::uint32_t>(type.size())).Text(type);
        }
        for (const auto index : typeIndex) {
            out.Put(index);
        }
        for (const auto& block : blocks) {
            out.Put(static_cast<std::uint32_t>(block.bytes.size()));
        }
        out.Put(std::uint32_t{ 0u }).Put(std::uint32_t{ 0u });  // strings
        out.Put(std::uint32_t{ 0u });  // groups
        for (const auto& block : blocks) {
            out.data.insert(out.data.end(), block.bytes.begin(), block.bytes.end());
        }
        out.Put(static_cast<std::uint32_t>(roots.size()));
        for (const auto root : roots) {
            out.Put(root);
        }
        return out.data;
    }

    // NiObjectNET then NiAVObject (no property list).
    void AvObject(Bytes& out, std::array<float, 3> translation, float scale)
    {
        out.Put(kNifNoReference).Put(std::uint32_t{ 0u }).Put(kNifNoReference);
        out.Put(std::uint32_t{ 0u });
        for (const float value : translation) {
            out.Put(value);
        }
        constexpr std::array<float, 9> identity{ 1, 0, 0, 0, 1, 0, 0, 0, 1 };
        for (const float value : identity) {
            out.Put(value);
        }
        out.Put(scale).Put(kNifNoReference);
    }

    Block Node(std::array<float, 3> translation, float scale, std::vector<std::uint32_t> children)
    {
        Bytes out;
        AvObject(out, translation, scale);
        out.Put(static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) {
            out.Put(child);
        }
        out.Put(std::uint32_t{ 0u });  // effects
        return { "NiNode", out.data };
    }

    using Mesh = std::pair<std::vector<std::array<float, 3>>, std::vector<std::array<std::uint16_t, 3>>>;

    // A cube from -1 to 1, wound outward (or inward).
    Mesh Cube(bool outward)
    {
        Mesh mesh;
        for (int i = 0; i < 8; ++i) {
            mesh.first.push_back({ i & 1 ? 1.0F : -1.0F, i & 2 ? 1.0F : -1.0F, i & 4 ? 1.0F : -1.0F });
        }
        const std::array<std::array<std::uint16_t, 4>, 6> faces{ {
            { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 },
            { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 },
        } };
        for (const auto& f : faces) {
            if (outward) {
                mesh.second.push_back({ f[0], f[1], f[2] });
                mesh.second.push_back({ f[0], f[2], f[3] });
            } else {
                mesh.second.push_back({ f[0], f[2], f[1] });
                mesh.second.push_back({ f[0], f[3], f[2] });
            }
        }
        return mesh;
    }

    Mesh Quad()
    {
        return { { { -1, -1, 0 }, { 1, -1, 0 }, { 1, 1, 0 }, { -1, 1, 0 } }, { { 0, 1, 2 }, { 0, 2, 3 } } };
    }

    Block TriShape(const Mesh& mesh, std::uint32_t shader, std::uint32_t alpha,
        std::uint32_t skin = kNifNoReference)
    {
        Bytes out;
        AvObject(out, { 100.0F, 0.0F, 0.0F }, 1.0F);
        out.Put(0.0F).Put(0.0F).Put(0.0F).Put(2.0F);  // bounding sphere
        out.Put(skin).Put(shader).Put(alpha);
        // 16-byte vertices (position + bitangent x), VF_VERTEX | VF_FULLPREC.
        out.Put(std::uint64_t{ 4u } | (std::uint64_t{ 0x401u } << 44u));
        out.Put(static_cast<std::uint16_t>(mesh.second.size()));
        out.Put(static_cast<std::uint16_t>(mesh.first.size()));
        out.Put(static_cast<std::uint32_t>(16u * mesh.first.size() + 6u * mesh.second.size()));
        for (const auto& p : mesh.first) {
            out.Put(p[0]).Put(p[1]).Put(p[2]).Put(0.0F);
        }
        for (const auto& t : mesh.second) {
            out.Put(t[0]).Put(t[1]).Put(t[2]);
        }
        out.Put(std::uint32_t{ 0u });  // particle data size
        return { "BSTriShape", out.data };
    }

    Block Lighting(std::uint32_t shaderType = 0u, std::uint32_t flags1 = 0u, std::uint32_t flags2 = 0u)
    {
        Bytes out;
        out.Put(shaderType).Put(kNifNoReference).Put(std::uint32_t{ 0u }).Put(kNifNoReference);
        out.Put(flags1).Put(flags2);
        return { "BSLightingShaderProperty", out.data };
    }

    Block Effect()
    {
        Bytes out;
        out.Put(kNifNoReference).Put(std::uint32_t{ 0u }).Put(kNifNoReference);
        out.Put(std::uint32_t{ 0u }).Put(std::uint32_t{ 0u });
        return { "BSEffectShaderProperty", out.data };
    }

    Block Alpha(std::uint16_t flags)
    {
        Bytes out;
        out.Put(kNifNoReference).Put(std::uint32_t{ 0u }).Put(kNifNoReference);
        out.Put(flags).Put(std::uint8_t{ 128u });
        return { "NiAlphaProperty", out.data };
    }

    // Root (its own transform ignored) -> node at z 5, scale 2 -> shape.
    ogc::NgioVisualExtract One(const Block& shape, const std::vector<Block>& properties)
    {
        std::vector<Block> blocks{ Node({ 10.0F, 0.0F, 0.0F }, 3.0F, { 1u }),
            Node({ 0.0F, 0.0F, 5.0F }, 2.0F, { 2u }), shape };
        blocks.insert(blocks.end(), properties.begin(), properties.end());
        const auto bytes = BuildNif(blocks, { 0u });
        return ogc::ExtractNgioVisualSolids(bytes);
    }

    void SolidCube()
    {
        const auto result = One(TriShape(Cube(true), 3u, kNifNoReference), { Lighting() });
        Require(result.model.error.empty(), "cube decodes");
        Require(result.shapes.size() == 1u && result.shapes[0].skipped.empty() &&
            result.shapes[0].block == 2u && result.shapes[0].vertices == 8u &&
            result.shapes[0].triangles == 12u, "one solid shape");
        Require(result.model.pieces.size() == 12u, "twelve triangles");
        Require(result.closed && std::abs(result.pairedEdges - 1.0) < 1e-9 &&
            std::abs(result.volume - 64.0) < 1e-3, "closed, outward, scaled volume");
        for (const auto& piece : result.model.pieces) {
            Require(piece.layer == ogc::kNgioVisualLayer && piece.pointCount == 3u, "closed layer");
        }
        // The shape's own translation (100, 0, 0) and the node's (z 5,
        // scale 2) apply; the root's do not.
        float lowX = 1e9F, highX = -1e9F, lowZ = 1e9F, highZ = -1e9F;
        for (const auto& p : result.model.points) {
            lowX = std::min(lowX, p[0]);
            highX = std::max(highX, p[0]);
            lowZ = std::min(lowZ, p[2]);
            highZ = std::max(highZ, p[2]);
        }
        Require(lowX == 198.0F && highX == 202.0F && lowZ == 3.0F && highZ == 7.0F,
            "transforms compose under the root");
    }

    void LeftOut()
    {
        struct Case
        {
            Block shape;
            std::vector<Block> properties;
            const char* verdict;
        };
        const Case cases[] = {
            { TriShape(Cube(true), 3u, 4u), { Lighting(), Alpha(0x0200u) }, "alpha-test" },
            { TriShape(Cube(true), 3u, 4u), { Lighting(), Alpha(0x0001u) }, "alpha-blend" },
            { TriShape(Cube(true), 3u, kNifNoReference), { Effect() }, "effect-shader" },
            { TriShape(Cube(true), kNifNoReference, kNifNoReference), {}, "no-shader" },
            { TriShape(Cube(true), 3u, kNifNoReference), { Lighting(0u, 0x04000000u) }, "decal" },
            { TriShape(Cube(true), 3u, kNifNoReference), { Lighting(0u, 0u, 0x20000000u) }, "tree-anim" },
            { TriShape(Cube(true), 3u, kNifNoReference), { Lighting(13u) }, "lod-or-cloud" },
            { TriShape(Cube(true), 3u, kNifNoReference, 3u), { Lighting() }, "skinned" },
        };
        for (const auto& c : cases) {
            const auto result = One(c.shape, c.properties);
            Require(result.shapes.size() == 1u && result.shapes[0].skipped == c.verdict &&
                result.model.pieces.empty(), c.verdict);
        }
    }

    void OpenMeshes()
    {
        const auto quad = One(TriShape(Quad(), 3u, kNifNoReference), { Lighting() });
        Require(quad.model.pieces.size() == 2u && !quad.closed, "a quad is open");
        const auto inward = One(TriShape(Cube(false), 3u, kNifNoReference), { Lighting() });
        Require(inward.pairedEdges == 1.0 && inward.volume < 0.0 && !inward.closed,
            "a cube wound inward is not closed");
        for (const auto* result : { &quad, &inward }) {
            for (const auto& piece : result->model.pieces) {
                Require(piece.layer == ogc::kNgioVisualOpenLayer, "open layer");
            }
        }
    }

    void ExtraRootsAndBadInput()
    {
        const auto bytes = BuildNif({ Node({}, 1.0F, {}), TriShape(Cube(true), 2u, kNifNoReference),
                                        Lighting() },
            { 0u, 1u });
        const auto result = ogc::ExtractNgioVisualSolids(bytes);
        Require(result.model.pieces.empty() && result.model.unsupported.at("<extra root>") == 1u,
            "a shape listed only as an extra root is reported, not used");
        const std::vector<std::byte> junk(64, std::byte{ 7 });
        Require(!ogc::ExtractNgioVisualSolids(junk).model.error.empty(), "junk is an error");
    }
}

int main()
{
    SolidCube();
    LeftOut();
    OpenMeshes();
    ExtraRootsAndBadInput();
    std::cout << "NgioVisualMesh tests passed\n";
    return 0;
}
