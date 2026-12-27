#include "ogc/fallout4/LodModel.h"

#include "ogc/grass/Half.h"
#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <stdexcept>

namespace ogc::fallout4
{
    namespace
    {
        using Vec = std::array<float, 3>;

        class Block
        {
        public:
            explicit Block(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <class T>
            T At(std::size_t offset) const
            {
                if (offset > bytes_.size() || bytes_.size() - offset < sizeof(T)) throw std::runtime_error("the model is cut off");
                T value;
                std::memcpy(&value, bytes_.data() + offset, sizeof value);
                return value;
            }

            std::size_t Size() const { return bytes_.size(); }

        private:
            std::span<const std::byte> bytes_;
        };

        // Of the name at `start`: where what follows the extra data and the controller begins.
        std::size_t AfterName(const Block& block, std::size_t start)
        {
            const auto extra = block.At<std::uint32_t>(start + 4);
            if (extra > 4096) throw std::runtime_error("the model is damaged");
            return start + 8 + 4 * std::size_t(extra) + 4;
        }

        struct Way
        {
            std::array<Vec, 3> turn{ { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
            Vec move{};
            float scale{ 1 };

            Vec Turn(const Vec& v) const
            {
                Vec out{};
                for (std::size_t r = 0; r < 3; ++r) out[r] = turn[r][0] * v[0] + turn[r][1] * v[1] + turn[r][2] * v[2];
                return out;
            }
            Vec operator()(const Vec& v) const
            {
                Vec out = Turn(v);
                for (std::size_t i = 0; i < 3; ++i) out[i] = out[i] * scale + move[i];
                return out;
            }
        };

        // Flags, place, turn, scale, collision.
        constexpr std::size_t kPlaced = 4 + 52 + 4;

        Way PlaceOf(const Block& block, std::size_t at)
        {
            Way way;
            for (std::size_t i = 0; i < 3; ++i) way.move[i] = block.At<float>(at + 4 + i * 4);
            for (std::size_t i = 0; i < 9; ++i) way.turn[i / 3][i % 3] = block.At<float>(at + 16 + i * 4);
            way.scale = block.At<float>(at + 52);
            return way;
        }

        Way Joined(const Way& outer, const Way& inner)
        {
            Way out;
            out.move = outer(inner.move);
            out.scale = outer.scale * inner.scale;
            for (std::size_t r = 0; r < 3; ++r) {
                for (std::size_t c = 0; c < 3; ++c) {
                    out.turn[r][c] = 0;
                    for (std::size_t k = 0; k < 3; ++k) out.turn[r][c] += outer.turn[r][k] * inner.turn[k][c];
                }
            }
            return out;
        }

        bool IsNode(std::string_view type) { return type.ends_with("Node"); }

        bool IsShape(std::string_view type)
        {
            return type == "BSTriShape" || type == "BSMeshLODTriShape" || type == "BSSubIndexTriShape";
        }

        // The file `path` becomes, if this is about it. "*" stands for any part of a name, the same in both.
        std::optional<std::string> Swapped(const std::string& from, const std::string& to, const std::string& path)
        {
            const auto star = from.find('*');
            if (star == std::string::npos) return from == path ? std::optional(to) : std::nullopt;
            const auto start = from.substr(0, star), end = from.substr(star + 1);
            if (path.size() < start.size() + end.size() || !path.starts_with(start) || !path.ends_with(end)) return std::nullopt;
            auto out = to;
            if (const auto into = out.find('*'); into != std::string::npos) {
                out.replace(into, 1, path.substr(star, path.size() - start.size() - end.size()));
            }
            return out;
        }

        class Model
        {
        public:
            Model(std::span<const std::byte> nif) : result_(DecodeFallout4NifBlockDirectory(nif))
            {
                if (!result_) throw std::runtime_error(result_.error);
            }

            const NifBlockDirectory& Blocks() const { return result_.directory; }

            std::string Name(std::uint32_t index) const
            {
                const auto strings = Blocks().Strings();
                return index < strings.size() ? strings[index] : std::string{};
            }

            // The file a shader names, or nothing.
            std::string MaterialOf(const NifBlockView& shader) const
            {
                const auto path = MaterialPath(Name(Block(shader.bytes).At<std::uint32_t>(shader.type == "BSLightingShaderProperty" ? 4 : 0)));
                return path.ends_with(".bgsm") || path.ends_with(".bgem") ? path : std::string{};
            }

            // What the shader says itself, where it has no material.
            Material OwnMaterial(const NifBlockView& shader) const
            {
                const Block block(shader.bytes);
                Material out;
                const bool lighting = shader.type == "BSLightingShaderProperty";
                const auto at = AfterName(block, lighting ? 4 : 0);
                const auto first = block.At<std::uint32_t>(at), second = block.At<std::uint32_t>(at + 4);
                out.decal = (first & 0x0C000000u) != 0;
                out.bothSides = (second & 0x10u) != 0;
                for (std::size_t i = 0; i < 2; ++i) {
                    out.uvOffset[i] = block.At<float>(at + 8 + i * 4);
                    out.uvScale[i] = block.At<float>(at + 16 + i * 4);
                }
                if (!lighting) {
                    out.effect = true;
                    return out;
                }
                out.usesPalette = (first & 0x10u) != 0;
                out.smoothness = block.At<float>(at + 60);
                out.shineScale = block.At<float>(at + 76);
                out.paletteRow = block.At<float>(at + 92);
                const auto set = Blocks().Block(block.At<std::uint32_t>(at + 24));
                if (!set || set->type != "BSShaderTextureSet") return out;
                const Block list(set->bytes);
                const auto count = std::min(list.At<std::uint32_t>(0), 10u);
                std::size_t next = 4;
                for (std::uint32_t i = 0; i < count; ++i) {
                    const auto size = list.At<std::uint32_t>(next);
                    if (size > 1024) throw std::runtime_error("the model is damaged");
                    std::string path;
                    for (std::uint32_t c = 0; c < size; ++c) {
                        const char letter = list.At<char>(next + 4 + c);
                        path += letter == '/' ? '\\' : letter >= 'A' && letter <= 'Z' ? char(letter + 32) : letter;
                    }
                    next += 4 + size;
                    if (const auto folder = path.rfind("textures\\"); folder != std::string::npos) path.erase(0, folder + 9);
                    if (i == 0) out.color = path;
                    if (i == 1) out.normals = path;
                    if (i == 3) out.palette = path;
                    if (i == 7) out.shine = path;
                }
                return out;
            }

        private:
            NifBlockDirectoryResult result_;
        };
    }

    const Material* Materials::Get(const std::string& path)
    {
        {
            const std::scoped_lock hold(lock_);
            const auto found = known_.find(path);
            if (found != known_.end()) return found->second ? &*found->second : nullptr;
        }
        std::optional<Material> material;
        try {
            if (const auto file = ResolveDataAsset("materials\\" + path, assets_)) {
                material = ReadMaterial(file.bytes);
                AddMirrored(*material, assets_);
            }
        } catch (const std::runtime_error&) {
        }
        const std::scoped_lock hold(lock_);
        if (!material) missing_.insert(path);
        const auto& kept = known_.try_emplace(path, std::move(material)).first->second;
        return kept ? &*kept : nullptr;
    }

    std::set<std::string> MaterialsOf(std::span<const std::byte> nif)
    {
        const Model model(nif);
        std::set<std::string> out;
        for (std::size_t i = 0; i < model.Blocks().Blocks().size(); ++i) {
            const auto block = model.Blocks().Block(i);
            if (block && (block->type == "BSLightingShaderProperty" || block->type == "BSEffectShaderProperty")) {
                if (auto path = model.MaterialOf(*block); !path.empty()) out.insert(std::move(path));
            }
        }
        return out;
    }

    std::string SwappedMaterial(const std::string& path, const Swaps& swaps, Materials& materials, std::optional<float>& row)
    {
        for (const auto& swap : swaps) {
            const auto to = path.empty() ? std::nullopt : Swapped(MaterialPath(swap.from), MaterialPath(swap.to), path);
            if (!to || (!to->empty() && !materials.Get(*to))) continue;
            if (swap.palette) row = swap.palette;
            return to->empty() ? path : *to;
        }
        return path;
    }

    std::vector<gamebryo::ModelShape> ReadLodShapes(std::span<const std::byte> nif, Materials& materials, const Swaps& swaps,
        std::optional<float> palette, bool asPlaced)
    {
        const Model model(nif);
        const auto& blocks = model.Blocks();
        std::vector<gamebryo::ModelShape> out;
        std::vector<char> seen(blocks.Blocks().size());

        const auto read = [&](const NifBlockView& view, const Way& outer) {
            const Block block(view.bytes);
            const auto placed = AfterName(block, 0);
            const Way way = Joined(outer, PlaceOf(block, placed));
            const auto own = placed + kPlaced;  // sphere, skin, shader, alpha, layout, counts, size, points
            const auto shader = blocks.Block(block.At<std::uint32_t>(own + 20));
            const auto alpha = blocks.Block(block.At<std::uint32_t>(own + 24));
            if (!shader || (shader->type != "BSLightingShaderProperty" && shader->type != "BSEffectShaderProperty")) return;

            auto path = model.MaterialOf(*shader);
            auto row = palette;
            path = SwappedMaterial(path, swaps, materials, row);
            const auto* file = path.empty() ? nullptr : materials.Get(path);
            auto look = file ? *file : model.OwnMaterial(*shader);
            if (row) look.paletteRow = *row;
            if (!file && alpha && alpha->type == "NiAlphaProperty") {
                const Block see(alpha->bytes);
                const auto flags = see.At<std::uint16_t>(AfterName(see, 0));
                look.blended = (flags & 1) != 0;
                look.tested = (flags & 0x200) != 0;
            }
            if ((look.effect && look.blended) || look.color.empty()) return;

            const auto layout = block.At<std::uint64_t>(own + 28);
            const auto triangles = block.At<std::uint32_t>(own + 36);
            const std::size_t points = block.At<std::uint16_t>(own + 40), first = own + 46, stride = (layout & 15) * 4;
            const auto flags = layout >> 44;
            const bool whole = (flags & 0x400) != 0;
            const auto offset = [&](int shift) { return std::size_t(layout >> shift & 15) * 4; };
            if (triangles == 0 || points == 0 || block.At<std::uint32_t>(own + 42) == 0 || (flags & 3) != 3) return;
            if (triangles > (1u << 22) || first + points * stride + std::size_t(triangles) * 6 > block.Size()) {
                throw std::runtime_error("the model is cut off");
            }
            gamebryo::ModelShape shape;
            shape.blended = look.blended;
            shape.tested = look.tested;
            shape.alpha = look.blended || look.tested;
            shape.bothSides = look.bothSides;
            shape.decal = look.decal && look.blended;
            shape.poster = look.decal && !look.blended;
            shape.normals = look.normals;
            shape.gloss = ShineLook(look);
            shape.glow = look.glow;
            shape.glows = look.glows;
            shape.mirrors = look.mirrors;
            shape.lit = look.lit;
            const auto half = [&](std::size_t at) { return DecodeBinary16(block.At<std::uint16_t>(at)); };
            const auto small = [&](std::size_t at) { return float(block.At<std::uint8_t>(at)) / 127.5f - 1; };
            // The colour of a point is wind in a tree, and moves the row in a palette.
            const bool colored = (flags & 0x20) != 0 && !look.tree, directed = (flags & 0x18) == 0x18;
            const bool rows = look.usesPalette && colored;
            std::vector<float> reds(rows ? points : 0);
            shape.vertices.resize(points);
            for (std::size_t i = 0; i < points; ++i) {
                const auto at = first + i * stride;
                auto& vertex = shape.vertices[i];
                Vec position{}, normal{}, tangent{}, across{};
                for (std::size_t c = 0; c < 3; ++c) position[c] = whole ? block.At<float>(at + c * 4) : half(at + c * 2);
                vertex.position = way(position);
                for (std::size_t c = 0; c < 2; ++c) vertex.uv[c] = half(at + offset(8) + c * 2) * look.uvScale[c] + look.uvOffset[c];
                if (flags & 8) {
                    for (std::size_t c = 0; c < 3; ++c) normal[c] = small(at + offset(16) + c);
                    vertex.normal = way.Turn(normal);
                }
                if (directed) {
                    for (std::size_t c = 0; c < 3; ++c) tangent[c] = small(at + offset(20) + c);
                    across = { whole ? block.At<float>(at + 12) : half(at + 6), small(at + offset(16) + 3), small(at + offset(20) + 3) };
                    vertex.tangent = way.Turn(tangent);
                    vertex.bitangent = way.Turn(across);
                }
                if (colored) {
                    for (std::size_t c = 0; c < 3; ++c) vertex.color[c] = float(block.At<std::uint8_t>(at + offset(24) + c));
                    if (rows) {
                        reds[i] = vertex.color[0];
                        vertex.color = { 255, 255, 255 };
                    }
                }
            }
            const auto start = first + points * stride;
            for (std::uint32_t t = 0; t < triangles; ++t) {
                std::array<std::uint32_t, 3> corner{};
                for (std::size_t k = 0; k < 3; ++k) {
                    corner[k] = block.At<std::uint16_t>(start + std::size_t(t) * 6 + k * 2);
                    if (corner[k] >= points) throw std::runtime_error("the model names points it does not have");
                }
                shape.triangles.push_back(corner);
            }
            if (!rows) {
                shape.texture = ColorLook(look);
                out.push_back(std::move(shape));
                return;
            }
            // Parts of one shape may have other rows, such as the stripes of a roof: each is a shape here.
            constexpr float kRows = 32;
            std::map<int, std::vector<std::array<std::uint32_t, 3>>> parts;
            for (const auto& corner : shape.triangles) {
                parts[int((reds[corner[0]] + reds[corner[1]] + reds[corner[2]]) / 3 / 255 * kRows + 0.5f)].push_back(corner);
            }
            for (auto& [number, corners] : parts) {
                auto part = shape;
                part.vertices.clear();
                part.triangles.clear();
                std::map<std::uint32_t, std::uint32_t> kept;
                double red = 0;
                for (auto corner : corners) {
                    for (auto& index : corner) {
                        red += reds[index];
                        const auto [found, added] = kept.try_emplace(index, std::uint32_t(part.vertices.size()));
                        if (added) part.vertices.push_back(shape.vertices[index]);
                        index = found->second;
                    }
                    part.triangles.push_back(corner);
                }
                auto own = look;
                own.paletteRow -= 1 - float(red / double(corners.size() * 3) / 255);
                part.texture = ColorLook(own);
                out.push_back(std::move(part));
            }
        };

        const std::function<void(std::uint32_t, const Way&, bool)> visit = [&](std::uint32_t index, const Way& outer, bool root) {
            const auto view = blocks.Block(index);
            if (!view || seen[index]) return;
            seen[index] = 1;
            const Block block(view->bytes);
            const bool node = IsNode(view->type);
            if (!node && !IsShape(view->type)) return;
            const auto placed = AfterName(block, 0);
            constexpr std::uint32_t hidden = 1;
            if ((block.At<std::uint32_t>(placed) & hidden) != 0 && !root) return;
            if (model.Name(block.At<std::uint32_t>(0)).starts_with("EditorMarker")) return;
            if (!node) return read(*view, outer);
            const Way way = root && asPlaced ? outer : Joined(outer, PlaceOf(block, placed));
            auto count = block.At<std::uint32_t>(placed + kPlaced);
            if (count > blocks.Blocks().size()) throw std::runtime_error("the model is damaged");
            // One of them is there at a time.
            if (view->type == "NiSwitchNode") count = std::min(count, 1u);
            for (std::uint32_t i = 0; i < count; ++i) visit(block.At<std::uint32_t>(placed + kPlaced + 4 + std::size_t(i) * 4), way, false);
        };
        for (const auto root : blocks.RootIndices()) visit(root, {}, true);
        return out;
    }
}
