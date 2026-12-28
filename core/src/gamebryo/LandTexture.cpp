#include "ogc/gamebryo/LandTexture.h"

#include "ogc/gamebryo/LandLod.h"
#include "ogc/gamebryo/Objects.h"

#define BCDEC_IMPLEMENTATION
#define BCDEC_STATIC
#include <bcdec.h>
#include <rgbcx.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <set>
#include <stdexcept>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr float kCellSize = 4096.0f;

        std::uint32_t U32(std::span<const std::byte> bytes, std::size_t at)
        {
            std::uint32_t value;
            std::memcpy(&value, bytes.data() + at, sizeof value);
            return value;
        }

        std::array<int, 3> Rgb565(unsigned value)
        {
            const int r = int(value >> 11 & 31), g = int(value >> 5 & 63), b = int(value & 31);
            return { r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2 };
        }

        // The four colours of a DXT block; the last is transparent in the mode with three.
        std::array<std::array<int, 4>, 4> Palette(unsigned first, unsigned second, bool four)
        {
            const auto a = Rgb565(first), b = Rgb565(second);
            std::array<std::array<int, 4>, 4> colors{};
            for (std::size_t c = 0; c < 3; ++c) {
                colors[0][c] = a[c];
                colors[1][c] = b[c];
                colors[2][c] = four ? (2 * a[c] + b[c]) / 3 : (a[c] + b[c]) / 2;
                colors[3][c] = four ? (a[c] + 2 * b[c]) / 3 : 0;
            }
            for (auto& color : colors) color[3] = 255;
            if (!four) colors[3][3] = 0;
            return colors;
        }

        using Block = std::array<std::uint8_t, 64>;  // 4 x 4 pixels

        constexpr std::uint32_t kEffort = 10;  // of 18; more takes 8 times as long for 0.1 dB

        void PrepareEncoder()
        {
            static std::once_flag once;
            std::call_once(once, [] { rgbcx::init(); });
        }

        // Opaque DXT1. Not the mode with three colours: its black is transparent.
        std::array<std::uint8_t, 8> EncodeBlock(const Block& pixels)
        {
            std::array<std::uint8_t, 8> out;
            rgbcx::encode_bc1(kEffort, out.data(), pixels.data(), false, false);
            return out;
        }

        // A colour without its transparent parts, and how much is not transparent.
        std::pair<Color, float> Average(const Picture& picture)
        {
            std::array<std::uint64_t, 3> sum{};
            std::uint64_t weight = 0;
            for (std::size_t i = 0; i < picture.pixels.size(); i += 4) {
                const std::uint64_t alpha = picture.pixels[i + 3];
                for (std::size_t c = 0; c < 3; ++c) sum[c] += picture.pixels[i + c] * alpha;
                weight += alpha;
            }
            Color color{};
            if (weight == 0) return { color, 0.0f };
            for (std::size_t c = 0; c < 3; ++c) color[c] = float(double(sum[c]) / double(weight));
            return { color, float(double(weight) / (255.0 * double(picture.pixels.size() / 4))) };
        }

        // The picture without its mean, as squares of 64 pixels, 32, and so on to 2.
        std::vector<std::vector<Color>> Pattern(const Picture& picture, const Color& mean)
        {
            constexpr int side = 64;
            if (picture.width < side || picture.height < side || picture.width % side != 0 || picture.height % side != 0) return {};
            const int stepX = picture.width / side, stepY = picture.height / side;
            std::vector<std::vector<Color>> levels(1, std::vector<Color>(side * side));
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    std::array<std::uint32_t, 3> sum{};
                    for (int j = y * stepY; j < (y + 1) * stepY; ++j) {
                        for (int i = x * stepX; i < (x + 1) * stepX; ++i) {
                            const auto at = (std::size_t(j) * std::size_t(picture.width) + std::size_t(i)) * 4;
                            for (std::size_t c = 0; c < 3; ++c) sum[c] += picture.pixels[at + c];
                        }
                    }
                    for (std::size_t c = 0; c < 3; ++c) {
                        levels[0][std::size_t(y * side + x)][c] = float(sum[c]) / float(stepX * stepY) - mean[c];
                    }
                }
            }
            for (int size = side / 2; size >= 2; size /= 2) {
                const auto& fine = levels.back();
                std::vector<Color> half(std::size_t(size * size));
                for (int y = 0; y < size; ++y) {
                    for (int x = 0; x < size; ++x) {
                        const auto at = std::size_t(y * 2 * size * 2 + x * 2);
                        const auto up = at + std::size_t(size * 2);
                        for (std::size_t c = 0; c < 3; ++c) {
                            half[std::size_t(y * size + x)][c] = (fine[at][c] + fine[at + 1][c] + fine[up][c] + fine[up + 1][c]) / 4;
                        }
                    }
                }
                levels.push_back(std::move(half));
            }
            return levels;
        }

        // The first texture a model names that is not a normal or glow map.
        std::string TextureOfModel(std::span<const std::byte> nif)
        {
            for (std::size_t at = 0; at + 9 < nif.size(); ++at) {
                const auto size = U32(nif, at);
                if (size < 5 || size > 260 || at + 4 + size > nif.size()) continue;
                std::string text(reinterpret_cast<const char*>(nif.data()) + at + 4, size);
                bool readable = true;
                for (auto& c : text) {
                    readable &= c >= ' ' && c <= '~';
                    if (c >= 'A' && c <= 'Z') c = char(c + 32);
                    if (c == '/') c = '\\';
                }
                if (!readable || !text.ends_with(".dds") || text.ends_with("_n.dds") || text.ends_with("_g.dds")) continue;
                const auto folder = text.rfind("textures\\");
                return folder == std::string::npos ? text : text.substr(folder);
            }
            return {};
        }

        const Land* LandAt(const World& world, int cellX, int cellY)
        {
            const auto found = world.lands.find({ cellY, cellX });
            return found == world.lands.end() ? nullptr : &found->second;
        }
    }

    namespace
    {
        // The formats of Fallout 4, by DXGI number, in 4 x 4 blocks. Nothing for others.
        std::optional<Picture> DecodeBlocks(std::span<const std::byte> data, std::uint32_t width, std::uint32_t height, std::uint32_t format)
        {
            const bool one = format == 80, two = format == 83, seven = format == 98 || format == 99;
            const std::size_t size = one ? 8 : 16, across = (width + 3) / 4, down = (height + 3) / 4;
            if ((!one && !two && !seven) || data.size() < across * down * size) return std::nullopt;
            Picture picture{ int(width), int(height), std::vector<std::uint8_t>(std::size_t(width) * height * 4) };
            for (std::size_t block = 0; block < across * down; ++block) {
                Block pixels{};
                const auto* from = data.data() + block * size;
                if (one) rgbcx::unpack_bc4(from, pixels.data());
                if (two) rgbcx::unpack_bc5(from, pixels.data());
                if (seven) bcdec_bc7(from, pixels.data(), 16);
                for (std::size_t i = 0; i < 16; ++i) {
                    const std::size_t x = block % across * 4 + i % 4, y = block / across * 4 + i / 4;
                    if (x >= width || y >= height) continue;
                    auto* pixel = &pixels[i * 4];
                    if (one) pixel[1] = pixel[2] = pixel[0];
                    if (two) {
                        // The third part of a normal. In other pictures nobody reads it.
                        const float a = float(pixel[0]) / 127.5f - 1, b = float(pixel[1]) / 127.5f - 1;
                        pixel[2] = std::uint8_t(std::sqrt(std::max(1 - a * a - b * b, 0.0f)) * 127.5f + 127.5f);
                    }
                    if (!seven) pixel[3] = 255;
                    std::memcpy(&picture.pixels[(y * width + x) * 4], pixel, 4);
                }
            }
            return picture;
        }
    }

    std::optional<Picture> DecodeDds(std::span<const std::byte> file)
    {
        if (file.size() < 128 || std::memcmp(file.data(), "DDS ", 4) != 0) return std::nullopt;
        const auto height = U32(file, 12), width = U32(file, 16);
        auto flags = U32(file, 80), code = U32(file, 84), bits = U32(file, 88);
        if (width == 0 || height == 0 || width > 16384 || height > 16384) return std::nullopt;
        std::array<std::uint32_t, 4> masks{ U32(file, 92), U32(file, 96), U32(file, 100), U32(file, 104) };
        std::size_t start = 128;
        constexpr std::uint32_t ati2 = 0x32495441, bc5 = 0x55354342, ati1 = 0x31495441, bc4 = 0x55344342, dx10 = 0x30315844;
        if ((flags & 4) && (code == ati2 || code == bc5)) return DecodeBlocks(file.subspan(start), width, height, 83);
        if ((flags & 4) && (code == ati1 || code == bc4)) return DecodeBlocks(file.subspan(start), width, height, 80);
        if ((flags & 4) && code == dx10) {
            start = 148;
            if (file.size() < start) return std::nullopt;
            const auto format = U32(file, 128);
            if (format == 71 || format == 72) code = 0x31545844;
            else if (format == 74 || format == 75) code = 0x33545844;
            else if (format == 77 || format == 78) code = 0x35545844;
            else if (format == 28 || format == 29 || format == 87 || format == 91 || format == 61) {
                flags = format == 61 ? 0x40 : 0x41;
                bits = format == 61 ? 8 : 32;
                masks = { 0xFF, 0xFF00, 0xFF0000, 0xFF000000 };
                if (format == 87 || format == 91) std::swap(masks[0], masks[2]);
                if (format == 61) masks = { 0xFF, 0xFF, 0xFF, 0 };
            } else {
                return DecodeBlocks(file.subspan(start), width, height, format);
            }
        }
        Picture picture{ int(width), int(height), std::vector<std::uint8_t>(std::size_t(width) * height * 4) };
        const auto data = file.subspan(start);
        const auto put = [&](std::size_t x, std::size_t y, std::size_t channel, int value) {
            picture.pixels[(y * width + x) * 4 + channel] = std::uint8_t(value);
        };
        if (flags & 4) {
            constexpr std::uint32_t dxt1 = 0x31545844, dxt3 = 0x33545844, dxt5 = 0x35545844;
            if (code != dxt1 && code != dxt3 && code != dxt5) return std::nullopt;
            const std::size_t size = code == dxt1 ? 8 : 16;
            const std::size_t across = (width + 3) / 4, down = (height + 3) / 4;
            if (data.size() < across * down * size) return std::nullopt;
            for (std::size_t block = 0; block < across * down; ++block) {
                const auto bytes = data.subspan(block * size, size);
                const auto ends = U32(bytes, size - 8), indices = U32(bytes, size - 4);
                const unsigned first = ends & 0xFFFF, second = ends >> 16;
                const auto colors = Palette(first, second, code != dxt1 || first > second);
                std::uint64_t alphas = 0;
                if (code != dxt1) std::memcpy(&alphas, bytes.data(), 8);
                const int a0 = int(alphas & 255), a1 = int(alphas >> 8 & 255);
                for (std::size_t i = 0; i < 16; ++i) {
                    const std::size_t x = block % across * 4 + i % 4, y = block / across * 4 + i / 4;
                    if (x >= width || y >= height) continue;
                    const auto& color = colors[indices >> (2 * i) & 3];
                    int alpha = color[3];
                    if (code == dxt3) alpha = int(alphas >> (4 * i) & 15) * 17;
                    if (code == dxt5) {
                        const int k = int(alphas >> (16 + 3 * i) & 7);
                        alpha = k == 0 ? a0 : k == 1 ? a1 :
                            a0 > a1 ? ((8 - k) * a0 + (k - 1) * a1) / 7 :
                            k == 6 ? 0 : k == 7 ? 255 : ((6 - k) * a0 + (k - 1) * a1) / 5;
                    }
                    for (std::size_t c = 0; c < 3; ++c) put(x, y, c, color[c]);
                    put(x, y, 3, alpha);
                }
            }
            return picture;
        }
        const std::size_t size = bits / 8;
        if (!(flags & 0x40) || (size != 1 && size != 3 && size != 4) || data.size() < std::size_t(width) * height * size) return std::nullopt;
        for (std::size_t c = 0; c < 4; ++c) {
            const auto mask = masks[c];
            const std::size_t byte = mask == 0xFF ? 0 : mask == 0xFF00 ? 1 : mask == 0xFF0000 ? 2 : 3;
            const bool there = c < 3 || ((flags & 1) && size == 4);
            if (there && byte >= size) return std::nullopt;
            for (std::size_t i = 0; i < std::size_t(width) * height; ++i) {
                picture.pixels[i * 4 + c] = there ? std::uint8_t(data[i * size + byte]) : std::uint8_t(255);
            }
        }
        return picture;
    }

    std::string EncodeDds(std::vector<Color> pixels, int side)
    {
        if (side < 4 || (side & (side - 1)) != 0 || pixels.size() != std::size_t(side) * std::size_t(side)) {
            throw std::runtime_error("bad size of a texture");
        }
        std::uint32_t levels = 1;
        for (int size = side; size > 1; size /= 2) ++levels;
        std::array<std::uint32_t, 32> header{};
        header[0] = 0x20534444;
        header[1] = 124;
        header[2] = 0x000A1007;  // caps, height, width, format, levels, size
        header[3] = header[4] = std::uint32_t(side);
        header[5] = std::uint32_t(side) * std::uint32_t(side) / 2;
        header[7] = levels;
        header[19] = 32;
        header[20] = 4;
        header[21] = 0x31545844;  // DXT1
        header[27] = 0x00401008;  // texture, with levels
        PrepareEncoder();
        std::string file(reinterpret_cast<const char*>(header.data()), sizeof header);
        for (int size = side;; size /= 2) {
            const auto at = [&](int x, int y) -> const Color& {
                return pixels[std::size_t(std::min(y, size - 1)) * std::size_t(size) + std::size_t(std::min(x, size - 1))];
            };
            for (int y = 0; y < size; y += 4) {
                for (int x = 0; x < size; x += 4) {
                    Block block;
                    for (int i = 0; i < 16; ++i) {
                        const auto& pixel = at(x + i % 4, y + i / 4);
                        for (std::size_t c = 0; c < 3; ++c) {
                            block[std::size_t(i) * 4 + c] = std::uint8_t(std::clamp(pixel[c] + 0.5f, 0.0f, 255.0f));
                        }
                        block[std::size_t(i) * 4 + 3] = 255;
                    }
                    const auto bytes = EncodeBlock(block);
                    file.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
                }
            }
            if (size == 1) return file;
            std::vector<Color> half(std::size_t(size / 2) * std::size_t(size / 2));
            for (int y = 0; y < size / 2; ++y) {
                for (int x = 0; x < size / 2; ++x) {
                    auto& pixel = half[std::size_t(y) * std::size_t(size / 2) + std::size_t(x)];
                    for (std::size_t c = 0; c < 3; ++c) {
                        pixel[c] = (at(2 * x, 2 * y)[c] + at(2 * x + 1, 2 * y)[c] +
                            at(2 * x, 2 * y + 1)[c] + at(2 * x + 1, 2 * y + 1)[c]) / 4;
                    }
                }
            }
            pixels = std::move(half);
        }
    }

    Picture Resized(const Picture& from, int width, int height)
    {
        if (from.width == width && from.height == height) return from;
        Picture out{ width, height, std::vector<std::uint8_t>(std::size_t(width) * std::size_t(height) * 4) };
        for (int y = 0; y < height; ++y) {
            const int top = int(std::int64_t(y) * from.height / height);
            const int bottom = std::max(top + 1, int(std::int64_t(y + 1) * from.height / height));
            for (int x = 0; x < width; ++x) {
                const int left = int(std::int64_t(x) * from.width / width);
                const int right = std::max(left + 1, int(std::int64_t(x + 1) * from.width / width));
                std::array<std::uint64_t, 4> sum{};
                for (int j = top; j < bottom; ++j) {
                    for (int i = left; i < right; ++i) {
                        for (std::size_t c = 0; c < 4; ++c) {
                            sum[c] += from.pixels[(std::size_t(j) * std::size_t(from.width) + std::size_t(i)) * 4 + c];
                        }
                    }
                }
                const auto count = std::uint64_t(bottom - top) * std::uint64_t(right - left);
                for (std::size_t c = 0; c < 4; ++c) {
                    out.pixels[(std::size_t(y) * std::size_t(width) + std::size_t(x)) * 4 + c] =
                        std::uint8_t((sum[c] + count / 2) / count);
                }
            }
        }
        return out;
    }

    namespace
    {
        constexpr int kLeastShown = 129;  // LOD Fixes shows alpha above 128

        // The game shows a pixel or not. Halved, thin bars mix with the holes between them, and a mast
        // or a fence would vanish from afar: of each part as much stays shown as in the full picture.
        // `solid`: how much of each pixel that is there. `sharp`: alpha is all or nothing. The game mixes
        // neighbours before it looks at the limit, and a line of 144 between zeros is a quarter as wide.
        void KeepShown(Picture& picture, const std::vector<float>& solid, unsigned threads, bool sharp)
        {
            constexpr int kPart = 8;    // pixels
            constexpr int kClear = 16;  // from the limit, for the encoder moves values a little
            Parallel(std::size_t((picture.height + kPart - 1) / kPart), threads, [&](std::size_t row) {
                const int top = int(row) * kPart, bottom = std::min(top + kPart, picture.height);
                for (int left = 0; left < picture.width; left += kPart) {
                    const int right = std::min(left + kPart, picture.width);
                    // Of equal ones, as of a fence's wires, a fixed pattern, not all or none.
                    std::array<int, std::size_t(kPart) * kPart> all{};
                    std::size_t count = 0;
                    float sum = 0;
                    const auto each = [&](const auto& visit) {
                        for (int y = top; y < bottom; ++y) {
                            for (int x = left; x < right; ++x) {
                                const auto i = std::size_t(y) * std::size_t(picture.width) + std::size_t(x);
                                int order = 0;
                                for (int bit = 0; bit < 3; ++bit) order = order * 4 + ((x ^ y) >> bit & 1) * 2 + (y >> bit & 1);
                                visit(i, int(picture.pixels[i * 4 + 3]) * 64 + order);
                            }
                        }
                    };
                    each([&](std::size_t i, int rank) {
                        all[count++] = rank;
                        sum += solid[i];
                    });
                    const auto due = std::size_t(sum + 0.5f);
                    if (due >= count) continue;
                    std::sort(all.begin(), all.begin() + std::ptrdiff_t(count), std::greater<>());
                    const int last = due == 0 ? 256 * 64 : all[due - 1];
                    each([&](std::size_t i, int rank) {
                        auto& alpha = picture.pixels[i * 4 + 3];
                        const bool there = rank >= last && alpha > 0;
                        if (sharp) alpha = there ? 255 : 0;
                        else alpha = std::uint8_t(there ? std::max(int(alpha), kLeastShown + kClear) : std::min(int(alpha), kLeastShown - kClear));
                    });
                }
            });
        }
    }

    namespace
    {
        Picture Shrunk(const Picture& from, int width, int height, bool sharp)
        {
            auto out = Resized(from, width, height);
            if (out.pixels.size() >= from.pixels.size()) return out;
            auto shown = from;
            for (std::size_t i = 3; i < shown.pixels.size(); i += 4) shown.pixels[i] = shown.pixels[i] >= kLeastShown ? 255 : 0;
            shown = Resized(shown, width, height);
            std::vector<float> solid(shown.pixels.size() / 4);
            for (std::size_t i = 0; i < solid.size(); ++i) solid[i] = float(shown.pixels[i * 4 + 3]) / 255;
            KeepShown(out, solid, 1, sharp);
            return out;
        }
    }

    Picture ResizedWithHoles(const Picture& from, int width, int height) { return Shrunk(from, width, height, false); }

    Picture ResizedSharply(const Picture& from, int width, int height) { return Shrunk(from, width, height, true); }

    void FillBlue(Picture& normals)
    {
        for (std::size_t i = 0; i < normals.pixels.size(); i += 4) {
            auto* pixel = &normals.pixels[i];
            if (pixel[2] >= 64) continue;  // no bump points inwards
            const float x = float(pixel[0]) / 127.5f - 1, y = float(pixel[1]) / 127.5f - 1;
            pixel[2] = std::uint8_t((std::sqrt(std::max(1 - x * x - y * y, 0.0f)) + 1) * 127.5f + 0.5f);
        }
    }

    void MakeUnit(Picture& normals)
    {
        for (std::size_t i = 0; i < normals.pixels.size(); i += 4) {
            auto* pixel = &normals.pixels[i];
            std::array<float, 3> v{};
            float length = 0;
            for (std::size_t c = 0; c < 3; ++c) {
                v[c] = float(pixel[c]) / 127.5f - 1;
                length += v[c] * v[c];
            }
            length = std::sqrt(length);
            if (length < 1e-3f) v = { 0, 0, length = 1 };
            for (std::size_t c = 0; c < 3; ++c) pixel[c] = std::uint8_t(std::clamp((v[c] / length + 1) * 127.5f + 0.5f, 0.0f, 255.0f));
        }
    }

    std::string EncodeDds(Picture picture, bool transparent, unsigned threads, bool normals, bool twoChannels, bool sharp)
    {
        const bool wide = transparent || twoChannels;
        const auto power = [](int side) { return side >= 4 && (side & (side - 1)) == 0; };
        if (!power(picture.width) || !power(picture.height)) throw std::runtime_error("bad size of a texture");
        std::uint32_t levels = 1;
        for (int size = std::max(picture.width, picture.height); size > 1; size /= 2) ++levels;
        std::array<std::uint32_t, 32> header{};
        header[0] = 0x20534444;
        header[1] = 124;
        header[2] = 0x000A1007;
        header[3] = std::uint32_t(picture.height);
        header[4] = std::uint32_t(picture.width);
        const std::size_t blockSize = wide ? 16 : 8;
        header[5] = header[3] * header[4] / (wide ? 1 : 2);
        header[7] = levels;
        header[19] = 32;
        header[20] = 4;
        header[21] = twoChannels ? 0x30315844 : transparent ? 0x35545844 : 0x31545844;  // DX10, DXT5, DXT1
        header[27] = 0x00401008;
        PrepareEncoder();
        std::string file(reinterpret_cast<const char*>(header.data()), sizeof header);
        if (twoChannels) {
            const std::array<std::uint32_t, 5> more{ 83, 3, 0, 1, 0 };  // BC5, two dimensions, one picture
            file.append(reinterpret_cast<const char*>(more.data()), sizeof more);
        }
        const bool holes = transparent && !normals;
        std::vector<float> solid;
        if (holes) {
            solid.resize(picture.pixels.size() / 4);
            for (std::size_t i = 0; i < solid.size(); ++i) solid[i] = picture.pixels[i * 4 + 3] >= kLeastShown ? 1.0f : 0.0f;
        }
        for (std::uint32_t level = 0; level < levels; ++level) {
            const int width = picture.width, height = picture.height;
            Picture shown;  // the smaller ones are halved from what it is without this
            if (holes && level > 0) KeepShown(shown = picture, solid, threads, sharp);
            const auto& written = holes && level > 0 ? shown : picture;
            const auto look = [&](int x, int y) {
                return &written.pixels[(std::size_t(std::min(y, height - 1)) * std::size_t(width) + std::size_t(std::min(x, width - 1))) * 4];
            };
            const auto at = [&](int x, int y) {
                return &picture.pixels[(std::size_t(std::min(y, height - 1)) * std::size_t(width) + std::size_t(std::min(x, width - 1))) * 4];
            };
            const int across = (width + 3) / 4, down = (height + 3) / 4;
            const auto start = file.size();
            file.resize(start + std::size_t(across) * std::size_t(down) * blockSize);
            Parallel(std::size_t(down), threads, [&](std::size_t row) {
                for (int column = 0; column < across; ++column) {
                    Block pixels;
                    for (int i = 0; i < 16; ++i) std::memcpy(&pixels[std::size_t(i) * 4], look(column * 4 + i % 4, int(row) * 4 + i / 4), 4);
                    std::array<std::uint8_t, 16> block{};
                    if (twoChannels) rgbcx::encode_bc5(block.data(), pixels.data());
                    else if (transparent) rgbcx::encode_bc3(kEffort, block.data(), pixels.data());
                    const auto opaque = wide ? std::array<std::uint8_t, 8>{} : EncodeBlock(pixels);
                    std::memcpy(file.data() + start + (row * std::size_t(across) + std::size_t(column)) * blockSize,
                        wide ? block.data() : opaque.data(), blockSize);
                }
            });
            if (level + 1 == levels) break;
            Picture half{ std::max(width / 2, 1), std::max(height / 2, 1), {} };
            half.pixels.resize(std::size_t(half.width) * std::size_t(half.height) * 4);
            std::vector<float> less(holes ? half.pixels.size() / 4 : 0);
            Parallel(std::size_t(half.height), threads, [&](std::size_t row) {
                const int y = int(row);
                for (int x = 0; x < half.width; ++x) {
                    const std::uint8_t* four[4] = { at(2 * x, 2 * y), at(2 * x + 1, 2 * y), at(2 * x, 2 * y + 1), at(2 * x + 1, 2 * y + 1) };
                    // What is seen through has no colour of its own.
                    std::array<unsigned, 3> sum{}, plain{};
                    unsigned weight = 0;
                    for (const auto* pixel : four) {
                        for (std::size_t c = 0; c < 3; ++c) {
                            sum[c] += unsigned(pixel[c]) * pixel[3];
                            plain[c] += pixel[c];
                        }
                        weight += pixel[3];
                    }
                    const auto clear = weight;
                    if (normals) weight = 0;  // the alpha is shine
                    auto* pixel = &half.pixels[(row * std::size_t(half.width) + std::size_t(x)) * 4];
                    for (std::size_t c = 0; c < 3; ++c) {
                        pixel[c] = std::uint8_t(weight > 0 ? (sum[c] + weight / 2) / weight : (plain[c] + 2) / 4);
                    }
                    pixel[3] = std::uint8_t((clear + 2) / 4);
                    if (!holes) continue;
                    const auto from = [&](int i, int j) {
                        return solid[std::size_t(std::min(j, height - 1)) * std::size_t(width) + std::size_t(std::min(i, width - 1))];
                    };
                    less[row * std::size_t(half.width) + std::size_t(x)] =
                        (from(2 * x, 2 * y) + from(2 * x + 1, 2 * y) + from(2 * x, 2 * y + 1) + from(2 * x + 1, 2 * y + 1)) / 4;
                }
            });
            if (normals) MakeUnit(half);
            picture = std::move(half);
            solid = std::move(less);
        }
        return file;
    }

    std::vector<Color> LandNoise(int side)
    {
        const auto random = [](std::uint32_t x, std::uint32_t y, std::uint32_t octave) {
            std::uint32_t h = x * 0x9E3779B1u ^ y * 0x85EBCA77u ^ octave * 0xC2B2AE3Du;
            h = (h ^ h >> 15) * 0x2C1B3C6Du;
            h = (h ^ h >> 12) * 0x297A2D39u;
            h ^= h >> 15;
            return float(h >> 16) / 65535.0f - 0.5f;
        };
        std::vector<Color> pixels(std::size_t(side) * std::size_t(side));
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                float value = 0;
                std::uint32_t octave = 0;
                // Patches of 32 pixels, about 200 units, down to single ones.
                for (int size = 32; size >= 1; size /= 2, ++octave) {
                    const int count = side / size;
                    const auto at = [&](int gx, int gy) {
                        return random(std::uint32_t(gx % count), std::uint32_t(gy % count), octave);
                    };
                    const auto smooth = [](float t) { return t * t * (3 - 2 * t); };
                    const float fx = smooth(float(x % size) / float(size)), fy = smooth(float(y % size) / float(size));
                    const int gx = x / size, gy = y / size;
                    value += (at(gx, gy) * (1 - fx) + at(gx + 1, gy) * fx) * (1 - fy) +
                        (at(gx, gy + 1) * (1 - fx) + at(gx + 1, gy + 1) * fx) * fy;
                }
                const float level = std::clamp(190.0f + value * 28.0f, 0.0f, 255.0f);
                pixels[std::size_t(y) * std::size_t(side) + std::size_t(x)] = { level, level, level };
            }
        }
        return pixels;
    }

    LandLook LoadLandLook(const Game& game, const World& world, const std::vector<ogc::AssetSourcePtr>& assets)
    {
        LandLook look;
        look.repeat = game.landTextureRepeat;
        const auto pattern = [&](std::uint32_t id, const Picture& picture) {
            if (look.repeat > 0) look.patterns[id] = Pattern(picture, look.textures.at(id));
        };
        const auto read = [&](const std::string& path) -> std::optional<Picture> {
            if (path.empty()) return std::nullopt;
            const auto asset = ogc::ResolveTextureAsset(path, assets);
            auto picture = asset ? DecodeDds(asset.bytes) : std::nullopt;
            if (!picture) {
                ++look.notes["texture not read: " + path + " (" + (asset ? "not a DDS file we know" :
                    asset.error.empty() ? "not found" : asset.error) + ")"];
            }
            return picture;
        };
        const auto opaque = [](Picture picture) {  // the alpha of ground is its shine
            for (std::size_t i = 3; i < picture.pixels.size(); i += 4) picture.pixels[i] = 255;
            return Average(picture).first;
        };
        Color plain{ 96, 88, 66 };
        const auto common = read(game.defaultLandTexture);
        if (common) plain = opaque(*common);
        look.textures[0] = plain;
        if (common) pattern(0, *common);

        std::set<std::uint32_t> used, grown;
        for (const auto& [cell, land] : world.lands) {
            for (std::size_t quadrant = 0; quadrant < 4; ++quadrant) {
                used.insert(land.base[quadrant]);
                used.insert(land.layer[quadrant].begin(), land.layer[quadrant].end());
            }
        }
        for (const auto id : used) {
            const auto path = world.texturePaths.find(id);
            if (id == 0 || path == world.texturePaths.end()) continue;
            const auto picture = read(path->second);
            look.textures[id] = picture ? opaque(*picture) : plain;
            if (picture) pattern(id, *picture);
            if (const auto list = world.textureGrasses.find(id); list != world.textureGrasses.end()) {
                grown.insert(list->second.begin(), list->second.end());
            }
        }
        for (const auto id : grown) {
            const auto grass = world.grasses.find(id);
            if (grass == world.grasses.end()) continue;
            const auto model = ogc::ResolveGrassModelAsset(grass->second.record.model, assets);
            if (!model) continue;
            const auto picture = read(TextureOfModel(model.bytes));
            const auto bounds = GrassBounds(game, model.bytes);
            if (!picture || !bounds) continue;
            const auto [color, solid] = Average(*picture);
            const float width = float(bounds->maximum[0] - bounds->minimum[0]);
            const float depth = float(bounds->maximum[1] - bounds->minimum[1]);
            const float height = float(bounds->maximum[2] - bounds->minimum[2]);
            // Seen from afar at a low angle: the sides count, not only the top.
            look.grasses[id] = { color, solid * (width * depth + (width + depth) / 2 * height) / 2 };
        }
        return look;
    }

    std::vector<Color> LandColors(const World& world, const LandLook& look,
        const std::map<CellCoordinates, const PlacedCell*>& placed, int x, int y, int side, int size)
    {
        const auto textureColor = [&](std::uint32_t id) -> const Color& {
            const auto found = look.textures.find(id);
            return found == look.textures.end() ? look.textures.at(0) : found->second;
        };
        std::vector<Color> colors(std::size_t(side) * std::size_t(side), textureColor(0));
        const int perCell = side / size;
        const float step = kCellSize / float(perCell);
        // The pixels of one repeat, and which squares of the patterns have that many.
        const int repeat = int(look.repeat / step);
        std::size_t fineness = 0;
        for (int pixels = 64; pixels > repeat; pixels /= 2) ++fineness;
        const auto patternOf = [&](std::uint32_t id) -> const std::vector<Color>* {
            const auto found = look.patterns.find(look.textures.contains(id) ? id : 0);
            return repeat < 2 || found == look.patterns.end() || fineness >= found->second.size() ? nullptr : &found->second[fineness];
        };
        for (int cy = 0; cy < size; ++cy) {
            for (int cx = 0; cx < size; ++cx) {
                const auto* land = LandAt(world, x + cx, y + cy);
                if (!land) continue;
                // The colour of the ground at every land point of every quadrant.
                std::array<std::array<Color, kSide * kSide>, 4> ground;
                // There too: how much of it is the base and each layer, for the patterns.
                constexpr std::size_t kTextures = kLayers + 1;
                std::array<std::array<std::array<float, kTextures>, kSide * kSide>, 4> shares;
                std::array<std::array<const std::vector<Color>*, kTextures>, 4> patterns;
                for (std::size_t quadrant = 0; quadrant < 4; ++quadrant) {
                    for (std::size_t layer = 0; layer < kTextures; ++layer) {
                        patterns[quadrant][layer] = patternOf(layer == 0 ? land->base[quadrant] : land->layer[quadrant][layer - 1]);
                    }
                    for (std::size_t point = 0; point < kSide * kSide; ++point) {
                        const auto& opacity = land->OpacityAt(quadrant, point);
                        float base = 1, positive = 0;
                        for (const float value : opacity) {
                            base -= value;
                            positive += std::max(value, 0.0f);
                        }
                        base = std::max(base, 0.0f);
                        for (std::size_t layer = 0; layer < kTextures; ++layer) {
                            shares[quadrant][point][layer] =
                                (layer == 0 ? base : std::max(opacity[layer - 1], 0.0f)) / (base + positive);
                        }
                        float total = base;
                        Color sum = textureColor(land->base[quadrant]);
                        for (auto& c : sum) c *= base;
                        for (std::size_t layer = 0; layer < opacity.size(); ++layer) {
                            if (opacity[layer] <= 0) continue;
                            const auto& color = textureColor(land->layer[quadrant][layer]);
                            for (std::size_t c = 0; c < 3; ++c) sum[c] += color[c] * opacity[layer];
                            total += opacity[layer];
                        }
                        const std::size_t px = point % kSide + (quadrant & 1) * (kSide - 1);
                        const std::size_t py = point / kSide + (quadrant >> 1) * (kSide - 1);
                        const std::size_t vertex = (py * (2 * kSide - 1) + px) * 3;
                        for (std::size_t c = 0; c < 3; ++c) {
                            ground[quadrant][point][c] = sum[c] / total * float(land->colors[vertex + c]) / 255.0f;
                        }
                    }
                }
                for (int py = 0; py < perCell; ++py) {
                    for (int px = 0; px < perCell; ++px) {
                        const float gx = (float(px) + 0.5f) * step / kLodSpacing, gy = (float(py) + 0.5f) * step / kLodSpacing;
                        const int left = int(gx), low = int(gy);
                        const std::size_t quadrant = std::size_t(left >= 16) + 2 * std::size_t(low >= 16);
                        const auto point = std::size_t(low % 16 * kSide + left % 16);
                        const float fx = gx - float(left), fy = gy - float(low);
                        const auto& square = ground[quadrant];
                        auto& pixel = colors[std::size_t(cy * perCell + py) * std::size_t(side) + std::size_t(cx * perCell + px)];
                        for (std::size_t c = 0; c < 3; ++c) {
                            pixel[c] = (square[point][c] * (1 - fx) + square[point + 1][c] * fx) * (1 - fy) +
                                (square[point + kSide][c] * (1 - fx) + square[point + kSide + 1][c] * fx) * fy;
                        }
                        if (repeat < 2) continue;
                        // The pattern of every texture there, as strong as the texture is.
                        const int squares = 64 >> fineness;
                        const auto along = [&](int pixel) { return int((float(pixel) + 0.5f) * step / look.repeat * float(squares)) % squares; };
                        const auto spot = std::size_t(along(py) * squares + along(px));
                        const std::array<const float*, 4> corners{ shares[quadrant][point].data(), shares[quadrant][point + 1].data(),
                            shares[quadrant][point + kSide].data(), shares[quadrant][point + kSide + 1].data() };
                        for (std::size_t layer = 0; layer < kTextures; ++layer) {
                            const auto* pattern = patterns[quadrant][layer];
                            if (!pattern || std::all_of(corners.begin(), corners.end(), [&](const float* s) { return s[layer] == 0; })) continue;
                            Color strength{};
                            for (int corner = 0; corner < 4; ++corner) {
                                const int column = left % 16 + (corner & 1), row = low % 16 + (corner >> 1);
                                const float part = corners[std::size_t(corner)][layer] *
                                    (corner & 1 ? fx : 1 - fx) * (corner >> 1 ? fy : 1 - fy);
                                const auto vertex = std::size_t(((low / 16) * 16 + row) * (2 * kSide - 1) + (left / 16) * 16 + column) * 3;
                                for (std::size_t c = 0; c < 3; ++c) strength[c] += part * float(land->colors[vertex + c]) / 255.0f;
                            }
                            for (std::size_t c = 0; c < 3; ++c) pixel[c] += (*pattern)[spot][c] * strength[c];
                        }
                        for (auto& c : pixel) c = std::max(c, 0.0f);
                    }
                }
            }
        }

        // The grass that stands there. A plant is shared by the four pixels around it.
        std::vector<Color> grass(colors.size());
        std::vector<float> cover(colors.size());
        for (int cy = -1; cy <= size; ++cy) {
            for (int cx = -1; cx <= size; ++cx) {
                const auto found = placed.find({ y + cy, x + cx });
                if (found == placed.end()) continue;
                for (const auto& chunk : found->second->chunks) {
                    const auto type = look.grasses.find(chunk.grass);
                    if (type == look.grasses.end()) continue;
                    const float cornerX = float(cx) * kCellSize + float(chunk.chunk % kChunksPerSide * kChunkSize);
                    const float cornerY = float(cy) * kCellSize + float(chunk.chunk / kChunksPerSide * kChunkSize);
                    for (const auto& plant : chunk.plants) {
                        const float gx = (cornerX + float(plant.x)) / step - 0.5f, gy = (cornerY + float(plant.y)) / step - 0.5f;
                        const int left = int(std::floor(gx)), low = int(std::floor(gy));
                        const float fx = gx - float(left), fy = gy - float(low);
                        for (int corner = 0; corner < 4; ++corner) {
                            const int px = left + (corner & 1), py = low + (corner >> 1);
                            if (px < 0 || py < 0 || px >= side || py >= side) continue;
                            const auto at = std::size_t(py) * std::size_t(side) + std::size_t(px);
                            const float part = (corner & 1 ? fx : 1 - fx) * (corner >> 1 ? fy : 1 - fy) *
                                type->second.area / (step * step);
                            cover[at] += part;
                            const float lit = part * float(plant.light) / 255.0f;
                            for (std::size_t c = 0; c < 3; ++c) grass[at][c] += type->second.color[c] * lit;
                        }
                    }
                }
            }
        }
        for (std::size_t i = 0; i < colors.size(); ++i) {
            // Plants hide each other: twice as many do not hide twice as much.
            const float hidden = cover[i] / (cover[i] + 1);
            for (std::size_t c = 0; c < 3; ++c) {
                if (cover[i] > 0) colors[i][c] += (grass[i][c] / cover[i] - colors[i][c]) * hidden;
                colors[i][c] = std::min(colors[i][c] / look.noise, 255.0f);
            }
        }
        return colors;
    }

    std::vector<Color> LandNormals(const World& world, int x, int y, int side, int size)
    {
        std::vector<Color> colors(std::size_t(side) * std::size_t(side), Color{ 127.5f, 127.5f, 255.0f });
        const int perCell = side / size;
        const float step = kCellSize / float(perCell);
        constexpr int points = 2 * kSide - 1;
        for (int cy = 0; cy < size; ++cy) {
            for (int cx = 0; cx < size; ++cx) {
                const auto* land = LandAt(world, x + cx, y + cy);
                if (!land) continue;
                for (int py = 0; py < perCell; ++py) {
                    for (int px = 0; px < perCell; ++px) {
                        const float gx = (float(px) + 0.5f) * step / kLodSpacing, gy = (float(py) + 0.5f) * step / kLodSpacing;
                        const int left = int(gx), low = int(gy);
                        const float fx = gx - float(left), fy = gy - float(low);
                        Color normal{};
                        for (int corner = 0; corner < 4; ++corner) {
                            const auto vertex = std::size_t((low + (corner >> 1)) * points + left + (corner & 1)) * 3;
                            const float part = (corner & 1 ? fx : 1 - fx) * (corner >> 1 ? fy : 1 - fy);
                            for (std::size_t c = 0; c < 3; ++c) {
                                normal[c] += part * float(std::int8_t(land->normals[vertex + c]));
                            }
                        }
                        const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
                        if (length < 1) continue;
                        auto& pixel = colors[std::size_t(cy * perCell + py) * std::size_t(side) + std::size_t(cx * perCell + px)];
                        for (std::size_t c = 0; c < 3; ++c) pixel[c] = (normal[c] / length + 1) * 127.5f;
                    }
                }
            }
        }
        return colors;
    }
}
