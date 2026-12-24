// Cuts the cards of a grass model to where its texture shows something. Two thirds of
// a typical card are empty, and the graphics card pays for them all the same.
// docs/experiments/E-oblivion-instancing.md
#pragma once

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace trim
{
    struct Vertex
    {
        float position[3], color[4], texture[2], normal[3];
    };
    using Triangles = std::vector<std::array<Vertex, 3>>;

    struct Box
    {
        float low[2]{ 0, 0 }, high[2]{ 1, 1 };  // in texture coordinates
    };

    // The same for a texture that only the graphics card can read, as all are with
    // Oblivion Reloaded: the card copies it into a picture first.
    inline std::vector<std::uint8_t> CopiedAlpha(IDirect3DDevice9* device, IDirect3DTexture9* texture, UINT width,
        UINT height)
    {
        std::vector<std::uint8_t> alpha;
        IDirect3DSurface9 *from{}, *target{}, *copy{};
        D3DLOCKED_RECT data{};
        if (SUCCEEDED(texture->GetSurfaceLevel(0, &from)) &&
            SUCCEEDED(device->CreateRenderTarget(width, height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr)) &&
            SUCCEEDED(device->CreateOffscreenPlainSurface(width, height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr)) &&
            SUCCEEDED(device->StretchRect(from, nullptr, target, nullptr, D3DTEXF_NONE)) &&
            SUCCEEDED(device->GetRenderTargetData(target, copy)) &&
            SUCCEEDED(copy->LockRect(&data, nullptr, D3DLOCK_READONLY))) {
            alpha.resize(std::size_t(width) * height);
            for (std::size_t i = 0; i < alpha.size(); ++i) {
                alpha[i] = static_cast<const std::uint8_t*>(data.pBits)[i / width * std::size_t(data.Pitch) + i % width * 4 + 3];
            }
            copy->UnlockRect();
        }
        for (auto* surface : { from, target, copy }) {
            if (surface) surface->Release();
        }
        return alpha;
    }

    // The alpha of the texture's largest level; empty if it cannot be read.
    inline std::vector<std::uint8_t> Alpha(IDirect3DDevice9* device, IDirect3DTexture9* texture, UINT& width, UINT& height)
    {
        D3DSURFACE_DESC of{};
        D3DLOCKED_RECT data{};
        if (FAILED(texture->GetLevelDesc(0, &of))) {
            return {};
        }
        if (of.Pool == D3DPOOL_DEFAULT) {
            width = of.Width;
            height = of.Height;
            return CopiedAlpha(device, texture, width, height);
        }
        if ((of.Format != D3DFMT_DXT1 && of.Format != D3DFMT_DXT3 && of.Format != D3DFMT_DXT5 &&
                of.Format != D3DFMT_A8R8G8B8) ||
            FAILED(texture->LockRect(0, &data, nullptr, D3DLOCK_READONLY))) {
            return {};
        }
        width = of.Width;
        height = of.Height;
        std::vector<std::uint8_t> alpha(std::size_t(width) * height);
        const auto* const bytes = static_cast<const std::uint8_t*>(data.pBits);
        for (UINT y = 0; y < height; ++y) {
            for (UINT x = 0; x < width; ++x) {
                auto& to = alpha[std::size_t(y) * width + x];
                if (of.Format == D3DFMT_A8R8G8B8) {
                    to = bytes[y * std::size_t(data.Pitch) + x * 4 + 3];
                    continue;
                }
                const unsigned texel = y % 4 * 4 + x % 4;
                const auto* const block = bytes + y / 4 * std::size_t(data.Pitch) +
                    x / 4 * (of.Format == D3DFMT_DXT1 ? 8 : 16);
                std::uint64_t bits;
                std::memcpy(&bits, block, 8);
                if (of.Format == D3DFMT_DXT3) {
                    to = std::uint8_t((bits >> texel * 4 & 15) * 17);
                } else if (of.Format == D3DFMT_DXT5) {
                    const unsigned a = block[0], b = block[1], code = unsigned(bits >> (16 + texel * 3) & 7);
                    to = std::uint8_t(code == 0 ? a : code == 1 ? b : a > b ? ((8 - code) * a + (code - 1) * b) / 7 :
                        code == 6 ? 0 : code == 7 ? 255 : ((6 - code) * a + (code - 1) * b) / 5);
                } else {
                    const bool holes = (bits & 0xFFFF) <= (bits >> 16 & 0xFFFF);
                    to = holes && (bits >> (32 + texel * 2) & 3) == 3 ? 0 : 255;
                }
            }
        }
        texture->UnlockRect(0);
        return alpha;
    }

    // Where a texture is not empty, with some texels around it for the smaller levels
    // and the filter, which spread what is there.
    inline Box BoxOf(const std::vector<std::uint8_t>& alpha, UINT width, UINT height)
    {
        constexpr int kMargin = 8;
        const int size[2] = { int(width), int(height) };
        int low[2] = { size[0], size[1] }, high[2] = { -1, -1 };
        for (int y = 0; y < size[1]; ++y) {
            for (int x = 0; x < size[0]; ++x) {
                if (alpha[std::size_t(y) * width + std::size_t(x)] != 0) {
                    low[0] = std::min(low[0], x);
                    high[0] = std::max(high[0], x);
                    low[1] = std::min(low[1], y);
                    high[1] = std::max(high[1], y);
                }
            }
        }
        Box box;
        for (int axis = 0; axis < 2; ++axis) {
            // The texture repeats: what is at one end also shows at the other.
            if (low[axis] >= kMargin && high[axis] + kMargin < size[axis]) {
                box.low[axis] = float(low[axis] - kMargin) / float(size[axis]);
                box.high[axis] = float(high[axis] + 1 + kMargin) / float(size[axis]);
            } else if (low[axis] >= kMargin * 2) {
                box.low[axis] = float(low[axis] - kMargin) / float(size[axis]);
            } else if (high[axis] + kMargin * 2 < size[axis]) {
                box.high[axis] = float(high[axis] + 1 + kMargin) / float(size[axis]);
            }
        }
        return box;
    }

    // The part of a polygon where texture[axis] is on one side of `limit`.
    inline std::vector<Vertex> Cut(const std::vector<Vertex>& from, int axis, float limit, bool above)
    {
        std::vector<Vertex> to;
        for (std::size_t i = 0; i < from.size(); ++i) {
            const auto &a = from[i], &b = from[(i + 1) % from.size()];
            const float da = (a.texture[axis] - limit) * (above ? 1.0f : -1.0f);
            const float db = (b.texture[axis] - limit) * (above ? 1.0f : -1.0f);
            if (da >= 0) {
                to.push_back(a);
            }
            if ((da > 0 && db < 0) || (da < 0 && db > 0)) {
                const float part = da / (da - db);
                const auto mix = [part](float x, float y) { return x + (y - x) * part; };
                Vertex v;
                for (int k = 0; k < 3; ++k) v.position[k] = mix(a.position[k], b.position[k]);
                for (int k = 0; k < 3; ++k) v.color[k] = mix(a.color[k], b.color[k]);
                // The wind moves a point by the square of this, and the edge stays straight.
                v.color[3] = std::sqrt(mix(a.color[3] * a.color[3], b.color[3] * b.color[3]));
                for (int k = 0; k < 2; ++k) v.texture[k] = mix(a.texture[k], b.texture[k]);
                for (int k = 0; k < 3; ++k) v.normal[k] = mix(a.normal[k], b.normal[k]);
                to.push_back(v);
            }
        }
        return to;
    }

    using Card = std::vector<Vertex>;  // a flat piece, by its outline

    inline bool Same(const Vertex& a, const Vertex& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

    // Some models have each triangle twice, once for each side. Seen from both sides, one
    // is enough. True if all are twice: then the second ones are left out.
    inline bool DropBacks(Triangles& model)
    {
        Triangles once;
        std::vector<bool> used(model.size());
        for (std::size_t i = 0; i < model.size(); ++i) {
            if (used[i]) {
                continue;
            }
            const auto& t = model[i];
            std::size_t twin = i + 1;
            const auto isBack = [&](const std::array<Vertex, 3>& other) {
                for (int k = 0; k < 3; ++k) {
                    if (Same(other[0], t[k]) && Same(other[1], t[(k + 2) % 3]) && Same(other[2], t[(k + 1) % 3])) {
                        return true;
                    }
                }
                return false;
            };
            while (twin < model.size() && (used[twin] || !isBack(model[twin]))) ++twin;
            if (twin == model.size()) {
                return false;
            }
            used[twin] = true;
            once.push_back(t);
        }
        model = std::move(once);
        return true;
    }

    // Two triangles that share a side make one card, wherever they are in the list.
    inline std::vector<Card> CardsOf(const Triangles& model)
    {
        std::vector<Card> cards;
        std::vector<bool> used(model.size());
        for (std::size_t i = 0; i < model.size(); ++i) {
            if (used[i]) {
                continue;
            }
            const auto& t = model[i];
            Card card(t.begin(), t.end());
            for (std::size_t j = i + 1; j < model.size() && card.size() == 3; ++j) {
                for (int side = 0; !used[j] && card.size() == 3 && side < 9; ++side) {
                    const auto &a = t[side / 3], &b = t[(side / 3 + 1) % 3];
                    const auto& other = model[j];
                    if (Same(other[side % 3], b) && Same(other[(side + 1) % 3], a)) {
                        card = { b, t[(side / 3 + 2) % 3], a, other[(side + 2) % 3] };
                    }
                }
                used[j] = used[j] || card.size() == 4;
            }
            cards.push_back(std::move(card));
        }
        return cards;
    }

    // A card's corners on the side of `limit`. A bent card, whose diagonal would move
    // when it is cut, stays whole.
    inline Card CutCard(const Card& card, int axis, float limit, bool above)
    {
        auto cut = Cut(card, axis, limit, above);
        if (card.size() != 4 || cut.size() != 4) {
            return cut.size() <= 4 ? cut : card;
        }
        const auto diagonal = Cut({ card[0], card[2] }, axis, limit, above);
        for (const auto& v : diagonal) {
            if (std::abs(v.texture[axis] - limit) > 1e-4f) {
                continue;
            }
            // v has to lie between the two new corners.
            std::vector<const Vertex*> ends;
            for (const auto& c : cut) {
                if (std::abs(c.texture[axis] - limit) <= 1e-4f) ends.push_back(&c);
            }
            if (ends.size() != 2) {
                return card;
            }
            float along[3], to[3], length = 0, part = 0, off = 0;
            for (int k = 0; k < 3; ++k) {
                along[k] = ends[1]->position[k] - ends[0]->position[k];
                to[k] = v.position[k] - ends[0]->position[k];
                length += along[k] * along[k];
                part += along[k] * to[k];
            }
            part = length > 0 ? part / length : 0;
            for (int k = 0; k < 3; ++k) off += (to[k] - along[k] * part) * (to[k] - along[k] * part);
            if (off > 1) {
                return card;
            }
        }
        return cut;
    }

    inline std::vector<Card> Fit(std::vector<Card> cards, const Box& box)
    {
        for (auto& card : cards) {
            const bool inside = std::all_of(card.begin(), card.end(), [](const Vertex& v) {  // of one copy of the texture
                return std::min(v.texture[0], v.texture[1]) >= -0.01f && std::max(v.texture[0], v.texture[1]) <= 1.01f;
            });
            for (int axis = 0; inside && axis < 2; ++axis) {
                if (box.low[axis] > 0) card = CutCard(card, axis, box.low[axis], true);
                if (box.high[axis] < 1) card = CutCard(card, axis, box.high[axis], false);
            }
        }
        cards.erase(std::remove_if(cards.begin(), cards.end(), [](const Card& c) { return c.size() < 3; }), cards.end());
        return cards;
    }

    struct Mesh
    {
        std::vector<Vertex> vertices;
        std::vector<std::uint16_t> indices;
        UINT half{};  // triangles of about half of the plant's parts: they come first
    };

    // Corners that are the same are kept once. Parts of the plant that share no corner,
    // such as single cards or leaves, are put in an order in which the first half of
    // them makes a plant with fewer.
    inline Mesh MeshOf(const std::vector<Card>& cards)
    {
        const auto less = [](const Vertex& a, const Vertex& b) { return std::memcmp(&a, &b, sizeof a) < 0; };
        std::map<Vertex, std::size_t, decltype(less)> known(less);
        std::vector<std::vector<std::size_t>> corners;
        std::vector<std::size_t> part;  // by corner: another of its part, or itself
        const auto first = [&](std::size_t i) {
            while (part[i] != i) i = part[i];
            return i;
        };
        for (const auto& card : cards) {
            auto& all = corners.emplace_back();
            for (const auto& vertex : card) {
                const auto [at, isNew] = known.try_emplace(vertex, known.size());
                if (isNew) part.push_back(at->second);
                all.push_back(at->second);
                const auto a = first(all[0]), b = first(at->second);
                part[std::max(a, b)] = std::min(a, b);
            }
        }
        std::vector<const Vertex*> vertices(known.size());
        for (const auto& [vertex, at] : known) vertices[at] = &vertex;
        std::vector<std::size_t> parts;
        for (std::size_t i = 0; i < part.size(); ++i) {
            if (first(i) == i) parts.push_back(i);
        }
        Mesh mesh;
        std::vector<std::size_t> placed(known.size(), ~std::size_t(0));
        for (std::size_t half = 0; half < 2; ++half) {
            for (std::size_t p = half; p < parts.size(); p += 2) {
                for (const auto& card : corners) {
                    if (first(card[0]) != parts[p]) {
                        continue;
                    }
                    for (std::size_t k = 2; k < card.size(); ++k) {
                        for (const auto corner : { card[0], card[k - 1], card[k] }) {
                            if (placed[corner] == ~std::size_t(0)) {
                                placed[corner] = mesh.vertices.size();
                                mesh.vertices.push_back(*vertices[corner]);
                            }
                            mesh.indices.push_back(std::uint16_t(placed[corner]));
                        }
                    }
                }
            }
            if (half == 0) mesh.half = UINT(mesh.indices.size() / 3);
        }
        return mesh;
    }

    inline float Area(const Mesh& mesh)
    {
        float area = 0;
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const Vertex t[] = { mesh.vertices[mesh.indices[i]], mesh.vertices[mesh.indices[i + 1]], mesh.vertices[mesh.indices[i + 2]] };
            float a[3], b[3];
            for (int k = 0; k < 3; ++k) {
                a[k] = t[1].position[k] - t[0].position[k];
                b[k] = t[2].position[k] - t[0].position[k];
            }
            const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
            area += std::sqrt(x * x + y * y + z * z) / 2;
        }
        return area;
    }

    // The triangles that a draw of the game shows; empty if there is something in them
    // that is not expected.
    inline Triangles ModelOf(IDirect3DDevice9* device, D3DPRIMITIVETYPE kind, INT base, UINT start, UINT count)
    {
        const bool strip = kind == D3DPT_TRIANGLESTRIP;
        if (!strip && kind != D3DPT_TRIANGLELIST) {
            return {};
        }
        D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
        UINT elementCount = 0;
        IDirect3DVertexDeclaration9* declaration{};
        IDirect3DIndexBuffer9* indices{};
        device->GetVertexDeclaration(&declaration);
        device->GetIndices(&indices);
        Triangles model(count);
        bool good = declaration && indices && SUCCEEDED(declaration->GetDeclaration(elements, &elementCount));
        std::vector<unsigned> order(std::size_t(count) * 3);
        D3DINDEXBUFFER_DESC indexKind{};
        void* data{};
        if (good && SUCCEEDED(indices->GetDesc(&indexKind)) && indexKind.Format == D3DFMT_INDEX16 &&
            SUCCEEDED(indices->Lock(0, 0, &data, D3DLOCK_READONLY))) {
            const auto* const index = static_cast<const std::uint16_t*>(data) + start;
            good = (start + (strip ? count + std::size_t(2) : order.size())) * 2 <= indexKind.Size;
            for (std::size_t i = 0; good && i < order.size(); ++i) {
                // In a strip, a triangle is the last three corners, and every other one is turned round.
                const std::size_t t = i / 3, corner = i % 3;
                const std::size_t at = !strip ? i : t + (t % 2 && corner ? 3 - corner : corner);
                order[i] = unsigned(int(index[at]) + base);
            }
            indices->Unlock();
        } else {
            good = false;
        }
        int found = 0;
        for (UINT e = 0; good && e + 1 < elementCount; ++e) {
            const auto& element = elements[e];
            const int into = element.Usage == D3DDECLUSAGE_POSITION ? 0 : element.Usage == D3DDECLUSAGE_COLOR ? 3 :
                element.Usage == D3DDECLUSAGE_TEXCOORD && element.UsageIndex == 0 ? 7 :
                element.Usage == D3DDECLUSAGE_NORMAL ? 9 : -1;
            if (into < 0) {
                // The number of a plant in its group is not needed; anything else is.
                good = element.Usage == D3DDECLUSAGE_TEXCOORD && element.UsageIndex == 1;
                continue;
            }
            const int width = into == 3 ? 4 : into == 7 ? 2 : 3;
            IDirect3DVertexBuffer9* buffer{};
            D3DVERTEXBUFFER_DESC bufferKind{};
            UINT offset = 0, stride = 0;
            device->GetStreamSource(element.Stream, &buffer, &offset, &stride);
            const bool bytes = element.Type == D3DDECLTYPE_D3DCOLOR || element.Type == D3DDECLTYPE_UBYTE4N;
            good = buffer && (bytes ? into == 3 : element.Type <= D3DDECLTYPE_FLOAT4 && element.Type + 1 >= width) &&
                SUCCEEDED(buffer->GetDesc(&bufferKind)) && SUCCEEDED(buffer->Lock(0, 0, &data, D3DLOCK_READONLY));
            for (std::size_t i = 0; good && i < order.size(); ++i) {
                const std::size_t at = offset + std::size_t(order[i]) * stride + element.Offset;
                if (at + (bytes ? 4 : width * 4) > bufferKind.Size) {
                    good = false;
                    break;
                }
                float* const to = model[i / 3][i % 3].position + into;
                const auto* const from = static_cast<const std::uint8_t*>(data) + at;
                if (bytes) {
                    constexpr int kBlueFirst[] = { 2, 1, 0, 3 };
                    for (int k = 0; k < 4; ++k) {
                        to[k] = float(from[element.Type == D3DDECLTYPE_D3DCOLOR ? kBlueFirst[k] : k]) / 255;
                    }
                } else {
                    std::memcpy(to, from, std::size_t(width) * 4);
                }
            }
            if (buffer) {
                if (bufferKind.Size) buffer->Unlock();
                buffer->Release();
            }
            found += into != 9 ? 1 : 0;  // the others have to be there
        }
        if (declaration) declaration->Release();
        if (indices) indices->Release();
        // Strips are joined by triangles without an area.
        model.erase(std::remove_if(model.begin(), model.end(), [](const auto& t) {
            const auto same = [&](int a, int b) { return std::memcmp(t[a].position, t[b].position, sizeof t[a].position) == 0; };
            return same(0, 1) || same(1, 2) || same(2, 0);
        }), model.end());
        return good && found == 3 ? model : Triangles{};
    }
}
