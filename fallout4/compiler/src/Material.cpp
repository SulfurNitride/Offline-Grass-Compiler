#include "ogc/fallout4/Material.h"

#include "ogc/gamebryo/LandTexture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace ogc::fallout4
{
    namespace
    {
        class Reader
        {
        public:
            explicit Reader(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <class T>
            T Get()
            {
                T value;
                Need(sizeof value);
                std::memcpy(&value, bytes_.data() + at_, sizeof value);
                at_ += sizeof value;
                return value;
            }

            bool Flag() { return Get<std::uint8_t>() != 0; }

            void Skip(std::size_t count)
            {
                Need(count);
                at_ += count;
            }

            std::string Path()
            {
                const auto size = Get<std::uint32_t>();
                Need(size);
                std::string text(reinterpret_cast<const char*>(bytes_.data()) + at_, size);
                at_ += size;
                text.resize(std::min(text.find('\0'), text.size()));
                for (auto& c : text) c = c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
                return text;
            }

        private:
            void Need(std::size_t count) const
            {
                if (count > bytes_.size() - at_) throw std::runtime_error("the material is cut off");
            }

            std::span<const std::byte> bytes_;
            std::size_t at_{};
        };

        constexpr char kPalette[] = "ogc#palette", kShine[] = "ogc#shine", kHoles[] = "ogc#holes", kMirror[] = "ogc#mirror";

        std::string Flat(std::string path)
        {
            std::replace(path.begin(), path.end(), '\\', '|');
            return path;
        }

        int Byte(float value) { return int(std::clamp(value, 0.0f, 1.0f) * 255 + 0.5f); }

        // An uncompressed file.
        std::vector<std::byte> Dds(const gamebryo::Picture& picture)
        {
            std::array<std::uint32_t, 32> header{ 0x20534444, 124, 0x100F, std::uint32_t(picture.height), std::uint32_t(picture.width) };
            header[19] = 32;
            header[20] = 0x41;
            header[22] = 32;
            header[23] = 0xFF;
            header[24] = 0xFF00;
            header[25] = 0xFF0000;
            header[26] = 0xFF000000;
            header[27] = 0x1000;
            std::vector<std::byte> file(sizeof header + picture.pixels.size());
            std::memcpy(file.data(), header.data(), sizeof header);
            std::memcpy(file.data() + sizeof header, picture.pixels.data(), picture.pixels.size());
            return file;
        }

        class Looks final : public AssetSource
        {
        public:
            explicit Looks(std::vector<AssetSourcePtr> assets) : assets_(std::move(assets)) {}

            AssetReadResult Read(std::string_view path) const override
            {
                AssetReadResult result;
                result.virtualPath = path;
                std::vector<std::string> parts(1);
                for (const char c : path) {
                    if (c == '/') parts.emplace_back();
                    else parts.back() += c == '|' && parts.size() > 2 ? '\\' : c;
                }
                if (parts.size() != 5 || (parts[1] != kPalette && parts[1] != kShine && parts[1] != kHoles && parts[1] != kMirror)) return result;
                const auto load = [&](const std::string& name) {
                    const auto file = ResolveTextureAsset(name, assets_);
                    return file ? gamebryo::DecodeDds(file.bytes) : std::nullopt;
                };
                auto picture = load(parts[4]);
                if (!picture) return result;
                const int first = std::stoi(parts[2]);
                const auto cut = [&](int limit) {
                    for (std::size_t i = 3; i < picture->pixels.size(); i += 4) {
                        auto& alpha = picture->pixels[i];
                        alpha = std::uint8_t(alpha < limit ? alpha * 127 / limit : 128 + (alpha - limit) * 127 / std::max(255 - limit, 1));
                    }
                };
                if (parts[1] == kHoles) {
                    cut(first);
                } else if (parts[1] == kMirror) {
                    for (std::size_t i = 0; i < picture->pixels.size(); i += 4) {
                        picture->pixels[i + 1] = picture->pixels[i + 2] = picture->pixels[i];
                        picture->pixels[i + 3] = 255;
                    }
                } else if (parts[1] == kPalette) {
                    const auto palette = load(parts[3]);
                    if (!palette) return result;
                    // In the game's shader the green part says how far along, and the setting which row.
                    const auto row = std::size_t(first * (palette->height - 1) / 255) * std::size_t(palette->width);
                    for (std::size_t i = 0; i < picture->pixels.size(); i += 4) {
                        const auto column = std::size_t(picture->pixels[i + 1]) * std::size_t(palette->width - 1) / 255;
                        std::memcpy(&picture->pixels[i], &palette->pixels[(row + column) * 4], 3);
                    }
                    if (const int limit = std::stoi(parts[2].substr(parts[2].find(',') + 1)); limit != 128) cut(limit);
                } else {
                    const int second = std::stoi(parts[3]);
                    for (std::size_t i = 0; i < picture->pixels.size(); i += 4) {
                        picture->pixels[i] = std::uint8_t((picture->pixels[i] * first + 127) / 255);
                        picture->pixels[i + 1] = std::uint8_t((picture->pixels[i + 1] * second + 127) / 255);
                        picture->pixels[i + 2] = 0;
                    }
                }
                result.status = AssetReadStatus::found;
                result.bytes = Dds(*picture);
                return result;
            }

        private:
            std::vector<AssetSourcePtr> assets_;
        };
    }

    Material ReadMaterial(std::span<const std::byte> file)
    {
        Reader in(file);
        Material out;
        const auto kind = in.Get<std::uint32_t>();
        constexpr std::uint32_t bgsm = 0x4D534742, bgem = 0x4D454742;
        if (kind != bgsm && kind != bgem) throw std::runtime_error("not a binary material");
        out.effect = kind == bgem;
        const auto version = in.Get<std::uint32_t>();
        if (version < 1 || version > 2) throw std::runtime_error("material of version " + std::to_string(version));
        in.Skip(4);  // whether it repeats
        for (auto& value : out.uvOffset) value = in.Get<float>();
        for (auto& value : out.uvScale) value = in.Get<float>();
        in.Skip(4);  // alpha
        out.blended = in.Flag();
        in.Skip(8);  // how it is blended
        out.limit = in.Get<std::uint8_t>();
        out.tested = in.Flag();
        in.Skip(4);  // depth, reflections
        out.decal = in.Flag();
        out.bothSides = in.Flag();
        in.Skip(4 + 4);  // decals that stay, refraction
        const bool mirrors = in.Flag();
        out.mirrorScale = in.Get<float>();
        if (!mirrors || !std::isfinite(out.mirrorScale)) out.mirrorScale = 0;
        out.usesPalette = in.Flag();
        out.color = in.Path();
        if (out.effect) {
            out.palette = in.Path();
            in.Path();  // what it mirrors
            out.normals = in.Path();
            return out;
        }
        out.normals = in.Path();
        out.shine = in.Path();
        out.palette = in.Path();
        out.mirror = in.Path();
        out.glow = in.Path();
        for (int i = 0; i < 3; ++i) in.Path();
        in.Skip(1 + 1 + 4 + 4 + 1 + 4);  // light at the rim and from behind
        const bool shines = in.Flag();
        in.Skip(12);
        out.shineScale = shines ? in.Get<float>() : (in.Skip(4), 0.0f);
        out.smoothness = in.Get<float>();
        in.Skip(4 + 24);
        in.Path();  // the material it is made from
        in.Skip(1);
        if (in.Flag()) {
            for (auto& value : out.glows) value = in.Get<float>();
        }
        const auto strength = in.Get<float>();
        for (auto& value : out.glows) value = std::isfinite(value * strength) ? std::clamp(value * strength, 0.0f, 8.0f) : 0.0f;
        in.Skip(8);
        const bool glowMap = in.Flag();
        // Without a picture of what glows, all of it does, in its own colours.
        if (!glowMap || out.glow.empty()) {
            out.glow = out.color;
            out.lit = std::any_of(out.glows.begin(), out.glows.end(), [](float value) { return value >= 1; });
        }
        in.Skip(3 + 12);
        out.tree = in.Flag();
        in.Skip(3 + 20);
        out.paletteRow = in.Get<float>();
        return out;
    }

    std::string MaterialPath(std::string name)
    {
        for (auto& c : name) c = c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
        const std::string folder = "materials\\";
        const auto at = name.rfind("\\" + folder);
        if (at != std::string::npos) name.erase(0, at + 1);
        if (name.starts_with(folder)) name.erase(0, folder.size());
        return name;
    }

    std::string ColorLook(const Material& material)
    {
        // Our atlases have holes below 128, a material where it wants.
        const bool other = material.tested && material.limit != 128 && material.limit != 0;
        const auto limit = std::to_string(other ? int(material.limit) : 128);
        if (!material.usesPalette || material.palette.empty()) {
            return other ? std::string(kHoles) + "\\" + limit + "\\-\\" + Flat(material.color) : material.color;
        }
        return std::string(kPalette) + "\\" + std::to_string(Byte(material.paletteRow)) + "," + limit + "\\" + Flat(material.palette) + "\\" +
            Flat(material.color);
    }

    std::string ShineLook(const Material& material)
    {
        if (material.shine.empty()) return {};
        return std::string(kShine) + "\\" + std::to_string(Byte(material.shineScale)) + "\\" + std::to_string(Byte(material.smoothness)) + "\\" +
            Flat(material.shine);
    }

    void AddMirrored(Material& material, const std::vector<AssetSourcePtr>& assets)
    {
        if (material.mirror.empty() || !(material.mirrorScale > 0) || material.shine.empty()) return;
        if (std::any_of(material.glows.begin(), material.glows.end(), [](float value) { return value > 0; })) return;
        const auto file = ResolveTextureAsset(material.mirror, assets);
        constexpr std::size_t kFaces = 6, kShortHeader = 128, kLongHeader = 148, kKind = 84;
        if (!file || file.bytes.size() <= kLongHeader) return;
        // Those from the game's archives have the longer header, the loose ones of mods often the shorter.
        const auto header = std::memcmp(file.bytes.data() + kKind, "DX10", 4) == 0 ? kLongHeader : kShortHeader;
        const auto size = (file.bytes.size() - header) / kFaces;
        std::array<double, 3> sum{};
        double pixels = 0;
        for (std::size_t face = 0; face < kFaces; ++face) {
            std::vector<std::byte> one(file.bytes.begin(), file.bytes.begin() + std::ptrdiff_t(header));
            const auto first = file.bytes.begin() + std::ptrdiff_t(header + face * size);
            one.insert(one.end(), first, first + std::ptrdiff_t(size));
            const auto picture = gamebryo::DecodeDds(one);
            if (!picture) return;
            for (std::size_t i = 0; i < picture->pixels.size(); i += 4) {
                for (std::size_t c = 0; c < 3; ++c) sum[c] += double(picture->pixels[i + c]) * picture->pixels[i + c];
            }
            pixels += double(picture->pixels.size() / 4);
        }
        for (std::size_t c = 0; c < 3; ++c) {
            material.glows[c] = std::clamp(float(sum[c] / pixels / (255.0 * 255)) * material.mirrorScale, 0.0f, 8.0f);
        }
        material.mirrors = true;
        material.glow = std::string(kMirror) + "\\0\\-\\" + Flat(material.shine);
    }

    std::vector<AssetSourcePtr> AddLooks(const std::vector<AssetSourcePtr>& assets)
    {
        auto all = assets;
        all.push_back(std::make_shared<Looks>(assets));
        return all;
    }
}
