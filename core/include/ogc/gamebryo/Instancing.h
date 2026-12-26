// Draws the cache's grass with instancing, as Fallout 4 does.
// docs/experiments/E-oblivion-instancing.md, E-fnv-instancing.md
//
// The game keeps one plant of each grass, far below the world. Whenever it draws that
// plant, all of its state is set: textures, light, fog, fade, wind. The plugin then
// repeats the draw with the plants from its own buffers. The game's shaders, or those a
// mod put in their place, read a plant from a constant; a copy of them is changed to
// read it from the buffer.
//
// The model may be drawn in a shape of the plugin's: its cards cut to where the texture
// shows something (Trim.h), and far away only every other card, wider.
//
// Needs the game's Engine.h and GrassPlugin.h first.
#pragma once

#include "ShaderModel3.h"
#include "Trim.h"

#include <d3d9.h>

#include <cstddef>

namespace
{
    class Instancing
    {
    public:
        bool fitCards = true, simpleFar = true;
        bool thin{};             // fewer and wider plants the farther away, without steps
        int smoothCells = 99;  // grass farther away is drawn without multisampling
        bool failed{};  // a shader or layout it cannot use: the game has to draw the grass

        bool Ready()
        {
            if (state_ == State::unknown) {
                state_ = Install() ? State::on : State::off;
                Log(state_ == State::on ? "instancing is on" : "instancing is not possible: the game draws the grass");
            }
            return state_ == State::on;
        }

        // The same numbers as the game's AddGrass makes.
        bool Add(int cellX, int cellY, const GrassParameters& parameters, const Point* points,
            const float* lights, std::size_t count, bool last)
        {
            if (!Ready()) {
                return false;
            }
            auto& type = types_[parameters.formId];
            type.parameters = parameters;
            if (!type.sample && !MakeSample(type)) {
                return false;
            }
            auto& block = type.blocks[{ cellY, cellX }];
            auto& cell = block.added;
            for (std::size_t i = 0; i < count; ++i) {
                const Point& at = points[i];
                std::uint32_t random = std::uint32_t(int(std::floor(at.x))) << 16 |
                    (std::uint32_t(int(std::floor(at.y))) & 0xFFFF);
                const auto next = [&] { return float((random = random * 214013 + 2531011) >> 16 & 0x7FFF); };
                float color = 1 - parameters.colorRange + parameters.colorRange * 0.5f * (next() / 65534 - 1);
                color *= lights[i];
                color = color >= 1 ? 0.99f : std::max(color, 0.0f);
                const float height = (next() / 32767 * 2 - 1) * parameters.heightRange * 100;
                cell.push_back({ at.x, at.y, at.z, std::floor(height) + color });
            }
            block.changed = true;
            if (last) {
                block.ring = RingOf({ cellY, cellX });
                block.large = thin && block.ring >= kLargeRing;
                Fill(device_, block);  // now, within the time for adding: many at once would stop the game
            }
            return true;
        }

        void Remove(int cellX, int cellY)
        {
            for (auto& [form, type] : types_) {
                type.blocks.erase({ cellY, cellX });
            }
        }

        // The game has dropped all grass, the samples too.
        void Forget()
        {
            for (auto& [form, type] : types_) Release(type);
            types_.clear();
        }

        void EachPart(OwnGrass::Use use, void* to)
        {
            for (auto& [form, type] : types_) {
                for (auto& [key, block] : type.blocks) {
                    for (auto& part : block.parts) {
                        if (!use(to, reinterpret_cast<const float(*)[4]>(block.added.data() + part.first), part.count, part.hidden)) {
                            return;
                        }
                    }
                }
            }
        }

        std::size_t Samples() const { return bySample_.size(); }

        // After each frame. The game also drops the grass of single cells, the samples'
        // too: then it makes them again.
        void Restore()
        {
            if (!*kGrassNode) {
                return;
            }
            bool made = false;
            for (auto& [form, type] : types_) {
                if (type.object && References(type.object) == 1) {  // only the plugin holds it
                    Release(type);
                    ++dropped;
                }
                if (!type.object && !type.blocks.empty() &&
                    reinterpret_cast<CachedGeometry>(kCachedGeometry)(&type.parameters)) {
                    made = MakeSample(type) || made;
                }
            }
            if (made) {
                RefreshGrass(*kGrassNode);
            }
        }

        // Keeps the samples in view.
        void Frame(const Point& eye)
        {
            eye_ = eye;
            resized_ = 0;
            cellX_ = CellOf(eye.x);
            cellY_ = CellOf(eye.y);
            for (auto& [form, type] : types_) {
                // The nodes above it too: the game leaves out a node with all it holds.
                for (char* object = type.drawn; object;
                    object = *reinterpret_cast<char**>(object + kParent)) {
                    if (auto* const bound = WorldBound(object)) {  // center, radius
                        bound[0] = eye.x;
                        bound[1] = eye.y;
                        bound[2] = eye.z;
                        bound[3] = 100000;
                    }
                    if (object == *kGrassNode) {
                        break;
                    }
                }
                if (type.object) {
                    WidenBox(type.object, eye);
                }
            }
        }

        std::uint64_t draws{}, plants{};
        std::uint64_t dropped{};
        std::uint64_t prepared{}, gameDraws{}, matched{};  // to see where it stops

    private:
        enum class State { unknown, on, off };
        using Key = std::pair<int, int>;  // y, x
        struct Instance
        {
            float x, y, z, sizeAndColor;
        };
        struct Part  // of a block: what is left out together
        {
            UINT first{}, count{};
            float middle[3]{}, reach[3]{};
            bool hidden{};  // behind the land
        };
        struct Block  // the plants of one type in one cell
        {
            ~Block()
            {
                if (buffer) buffer->Release();
            }
            std::vector<Instance> added;
            IDirect3DVertexBuffer9* buffer{};
            UINT capacity{};
            std::vector<Part> parts;
            bool changed{};
            bool large{};  // in 2 x 2 parts, not 4 x 4: each thinned part is a draw
            int ring{};  // cells from the camera's
        };
        struct Run  // plants to draw at once
        {
            float depth;
            const Block* block;
            UINT first, count;
            float width;
        };
        struct Shape  // the model, fitted
        {
            ~Shape()
            {
                if (vertices) vertices->Release();
                if (indices) indices->Release();
            }
            bool tried{};
            IDirect3DVertexBuffer9* vertices{};
            IDirect3DIndexBuffer9* indices{};
            UINT vertexCount{}, triangles{}, half{};  // 0 triangles: draw the game's model
            bool bothSides{};  // one triangle in place of a front and a back
        };
        struct Type
        {
            Shape shape;
            GrassParameters parameters{};
            Group* sample{};
            // The sample's, held by the plugin: the game may free the sample itself at any time.
            char* object{};
            char* drawn{};  // the object, or what it holds
            std::map<Key, Block> blocks;
        };

        static constexpr int kSampleCell = 30000;
        static constexpr std::size_t kDrawIndexedPrimitive = 82;  // in the device's table
        static constexpr BYTE kInstanceUsage = 7;                 // TEXCOORD7
        // From the second ring of cells on, half of the cards do, 1.4 times as wide.
        static constexpr int kSimpleRing = 2;
        static constexpr float kSimpleWidth = 1.4f;
        static constexpr int kLargeRing = 4, kResized = 2;
        static constexpr float kThinFrom = 10240;  // units
        static constexpr float kWidest = 2;        // times, of the plants that stay
        static constexpr std::size_t kWhole = 256;  // plants: more of them are drawn in parts

        using Prepare = void(__thiscall*)(void* shader, void* geometry, const char* property);
        using Draw = HRESULT(__stdcall*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
        static inline Instancing* self_{};
        static inline Group* drawing_{};
        static inline Draw gameDraw_{};

        static long& References(char* object) { return *reinterpret_cast<long*>(object + 4); }

        void Release(Type& type)
        {
            bySample_.erase(type.sample);
            if (type.object && InterlockedDecrement(&References(type.object)) == 0) {
                DeleteObject(type.object);
            }
            if (type.drawn != type.object && InterlockedDecrement(&References(type.drawn)) == 0) {
                DeleteObject(type.drawn);
            }
            type.sample = nullptr;
            type.object = type.drawn = nullptr;
        }

        static void __fastcall OnPrepare(void* shader, void*, void* geometry, const char* property)
        {
            drawing_ = *reinterpret_cast<Group* const*>(property + kGroupOfProperty);
            ++self_->prepared;
            reinterpret_cast<Prepare>(kPrepare)(shader, geometry, property);
        }

        static HRESULT __stdcall OnDraw(IDirect3DDevice9* device, D3DPRIMITIVETYPE kind, INT base, UINT lowest,
            UINT vertices, UINT start, UINT count)
        {
            const HRESULT result = gameDraw_(device, kind, base, lowest, vertices, start, count);
            ++self_->gameDraws;
            if (drawing_) {
                const auto type = self_->bySample_.find(drawing_);
                drawing_ = nullptr;
                if (type != self_->bySample_.end()) {
                    ++self_->matched;
                    self_->DrawType(device, *type->second, kind, base, lowest, vertices, start, count);
                }
            }
            return result;
        }

        bool Install()
        {
            const char* renderer = *reinterpret_cast<const char* const*>(kRenderer);
            auto* const device = renderer ? *reinterpret_cast<IDirect3DDevice9* const*>(renderer + kDevice) : nullptr;
            D3DCAPS9 caps{};
            if (!device || FAILED(device->GetDeviceCaps(&caps)) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0) ||
                caps.PixelShaderVersion < D3DPS_VERSION(3, 0)) {
                return false;
            }
            for (const auto call : kPrepareCalls) {
                if (Target(call) != kPrepare) {
                    return false;
                }
            }
            // Managed buffers survive a lost device. A Direct3D 9Ex device, which a mod may
            // make, has none, and keeps the others.
            static constexpr GUID kExtended{ 0xB18B10CE, 0x2649, 0x405A, { 0x87, 0x0F, 0x95, 0xF7, 0x77, 0xD4, 0x31, 0x3A } };
            IUnknown* extended{};
            if (SUCCEEDED(device->QueryInterface(kExtended, reinterpret_cast<void**>(&extended)))) {
                extended->Release();
                pool_ = D3DPOOL_DEFAULT;
            }
            Log("the device is Direct3D 9%s", extended ? "Ex" : "");
            self_ = this;
            device_ = device;
            for (const auto call : kPrepareCalls) {
                Redirect(call, reinterpret_cast<std::uintptr_t>(&OnPrepare));
            }
            auto* const slot = *reinterpret_cast<Draw**>(device) + kDrawIndexedPrimitive;
            gameDraw_ = *slot;
            const Draw ours = &OnDraw;
            Write(reinterpret_cast<std::uintptr_t>(slot), &ours, sizeof ours);
            return true;
        }

        bool MakeSample(Type& type)
        {
            const auto& parameters = type.parameters;
            const Point below{ float(kSampleCell), float(kSampleCell), -1000000 };
            const float light = 1;
            const auto seed = std::uint32_t(kSampleCell) << 16 | std::uint32_t(kSampleCell);
            reinterpret_cast<AddGrass>(kAddGrass)(seed, kSampleCell, kSampleCell, *kGrassNode, &parameters,
                &below, &light, 1);
            struct Item
            {
                Item *next, *previous;
                Group* group;
            };
            struct Node
            {
                Node* next;
                std::uint32_t grass;
                char* groups;
            };
            const auto* map = GameGrasses();
            auto* const* buckets = reinterpret_cast<Node* const*>(map[2]);
            for (std::uint32_t i = 0; map[3] != 0 && i < map[1]; ++i) {
                for (auto* node = buckets[i]; node; node = node->next) {
                    if (node->grass != parameters.formId || !node->groups) {
                        continue;
                    }
                    for (auto* item = *reinterpret_cast<Item**>(node->groups + kGroups); item; item = item->next) {
                        if (item->group && item->group->count == 1 && item->group->plants[0][2] == below.z) {
                            type.sample = item->group;
                            type.object = type.sample->object;
                            type.drawn = DrawnObject(*type.sample);
                            InterlockedIncrement(&References(type.object));
                            if (type.drawn != type.object) InterlockedIncrement(&References(type.drawn));
                            bySample_[type.sample] = &type;
                            return true;
                        }
                    }
                }
            }
            return false;
        }

        void Fail(const char* why)
        {
            if (!failed) Log("instancing: %s, the game draws the grass", why);
            failed = true;
        }

        // Fills a block's buffer again when plants were added.
        bool Fill(IDirect3DDevice9* device, Block& block)
        {
            if (!block.changed) {
                return !block.parts.empty();
            }
            const longframes::Scope time(longframes::fillBuffer);
            block.changed = false;
            block.parts.clear();
            const std::size_t count = block.added.size();
            if (count == 0) {
                return false;
            }
            // A cell with many plants in parts, each together in the buffer. Within a part
            // the plants have a random order that stays: the first ones stand all over it.
            const float side = block.large ? 2048.0f : 1024.0f;
            const auto square = [&](const Instance& plant) {
                const auto at = [&](float x) { return int(std::floor(x / side)) & 3; };
                return count > kWhole ? at(plant.y) * 4 + at(plant.x) : 0;
            };
            const auto rank = [](const Instance& plant) {
                std::uint32_t bits[2];
                std::memcpy(bits, &plant, sizeof bits);
                const auto mixed = (bits[0] * 2654435761u ^ bits[1]) * 2246822519u;
                return (mixed ^ mixed >> 15) * 3266489917u;
            };
            struct Place
            {
                std::uint64_t key;
                Instance plant;
            };
            static std::vector<Place> order;
            order.clear();
            for (const auto& plant : block.added) {
                order.push_back({ std::uint64_t(square(plant)) << 32 | (thin ? rank(plant) : 0), plant });
            }
            std::stable_sort(order.begin(), order.end(), [](const Place& a, const Place& b) { return a.key < b.key; });
            for (std::size_t i = 0; i < count; ++i) block.added[i] = order[i].plant;
            for (std::size_t from = 0, to; from < count; from = to) {
                float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f };
                for (to = from; to < count && square(block.added[to]) == square(block.added[from]); ++to) {
                    const float at[3] = { block.added[to].x, block.added[to].y, block.added[to].z };
                    for (int i = 0; i < 3; ++i) {
                        low[i] = std::min(low[i], at[i] - 200);
                        high[i] = std::max(high[i], at[i] + 200);
                    }
                }
                Part part{ UINT(from), UINT(to - from) };
                for (int i = 0; i < 3; ++i) {
                    part.middle[i] = (low[i] + high[i]) / 2;
                    part.reach[i] = (high[i] - low[i]) / 2;
                }
                block.parts.push_back(part);
            }
            if (count > block.capacity) {
                if (block.buffer) block.buffer->Release();
                block.buffer = nullptr;
                block.capacity = UINT(count + count / 4);
                if (FAILED(device->CreateVertexBuffer(block.capacity * sizeof(Instance), D3DUSAGE_WRITEONLY, 0,
                        pool_, &block.buffer, nullptr))) {
                    block.capacity = 0;
                    block.parts.clear();
                    Fail("no buffer for grass");
                    return false;
                }
            }
            void* to;
            if (FAILED(block.buffer->Lock(0, UINT(count * sizeof(Instance)), &to, 0))) {
                block.parts.clear();
                Fail("a grass buffer cannot be written");
                return false;
            }
            std::copy(block.added.begin(), block.added.end(), static_cast<Instance*>(to));
            block.buffer->Unlock();
            return true;
        }

        // The sides of what is in view: a point is outside where `side` gives less than 0.
        // `view` holds the rows of ModelViewProj, c9 to c12 in every grass shader.
        using Sides = float[5][4];
        static void SidesOf(const float (&view)[4][4], Sides& sides)
        {
            for (int i = 0; i < 4; ++i) {
                sides[0][i] = view[3][i] + view[0][i];
                sides[1][i] = view[3][i] - view[0][i];
                sides[2][i] = view[3][i] + view[1][i];
                sides[3][i] = view[3][i] - view[1][i];
                sides[4][i] = view[2][i];
            }
        }
        static bool InView(const Part& part, const Sides& sides)
        {
            for (const auto& side : sides) {
                float most = side[3];
                for (int i = 0; i < 3; ++i) most += side[i] * part.middle[i] + std::abs(side[i]) * part.reach[i];
                if (most < 0) {
                    return false;
                }
            }
            return true;
        }

        int RingOf(const Key& key) const
        {
            return std::max(std::abs(key.first - cellY_), std::abs(key.second - cellX_));
        }

        // How much of a part is drawn: all of it up to kThinFrom, then the same number of
        // plants for the same area on screen.
        float ShareOf(const Part& part) const
        {
            if (!thin) {
                return 1;
            }
            const float x = part.middle[0] - eye_.x, y = part.middle[1] - eye_.y;
            return std::min(1.0f, kThinFrom * kThinFrom / std::max(x * x + y * y, 1.0f));
        }

        struct Layout
        {
            IDirect3DVertexDeclaration9* declaration{};
            UINT stream{};  // of the instances
        };

        const Layout* LayoutOf(IDirect3DDevice9* device, IDirect3DVertexDeclaration9* game)
        {
            const auto [found, isNew] = layouts_.try_emplace(game);
            if (isNew) {
                game->AddRef();
                D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 2];
                UINT count = 0;
                if (SUCCEEDED(game->GetDeclaration(elements, &count)) && count >= 2 && count <= MAXD3DDECLLENGTH) {
                    UINT stream = 0;
                    for (UINT i = 0; i + 1 < count; ++i) stream = std::max(stream, UINT(elements[i].Stream) + 1);
                    elements[count] = elements[count - 1];  // the end mark
                    elements[count - 1] = { WORD(stream), 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT,
                        D3DDECLUSAGE_TEXCOORD, kInstanceUsage };
                    if (SUCCEEDED(device->CreateVertexDeclaration(elements, &found->second.declaration))) {
                        found->second.stream = stream;
                    }
                }
                Log("a grass layout of %u elements: %s", count, found->second.declaration ? "ready" : "failed");
            }
            return found->second.declaration ? &found->second : nullptr;
        }

        template <class Shader>
        static std::vector<DWORD> CodeOf(Shader* shader)
        {
            UINT size = 0;
            std::vector<DWORD> code;
            if (SUCCEEDED(shader->GetFunction(nullptr, &size))) {
                code.resize(size / 4);
                if (FAILED(shader->GetFunction(code.data(), &size))) code.clear();
            }
            return code;
        }

        IDirect3DVertexShader9* Changed(IDirect3DDevice9* device, IDirect3DVertexShader9* game)
        {
            const auto [found, isNew] = vertexShaders_.try_emplace(game);
            if (isNew) {
                const longframes::Scope time(longframes::changeShader);
                game->AddRef();
                const auto code = InstancedVertexShader(CodeOf(game), kInstanceUsage);
                if (code.empty() || FAILED(device->CreateVertexShader(code.data(), &found->second))) {
                    found->second = nullptr;
                }
                Log("a grass vertex shader: %s", found->second ? "changed" : "not understood");
            }
            return found->second;
        }

        IDirect3DPixelShader9* Changed(IDirect3DDevice9* device, IDirect3DPixelShader9* game)
        {
            const auto [found, isNew] = pixelShaders_.try_emplace(game);
            if (isNew) {
                const longframes::Scope time(longframes::changeShader);
                game->AddRef();
                const auto old = CodeOf(game);
                if (!old.empty() && old[0] >= D3DPS_VERSION(3, 0)) {
                    found->second = game;
                } else {
                    const auto code = PixelShaderModel3(old);
                    if (code.empty() || FAILED(device->CreatePixelShader(code.data(), &found->second))) {
                        found->second = nullptr;
                    }
                }
                Log("a grass pixel shader: %s", found->second ? "ready" : "not understood");
            }
            return found->second;
        }

        template <class Buffer>
        static bool Store(Buffer* buffer, const void* from, std::size_t size)
        {
            void* to;
            if (FAILED(buffer->Lock(0, 0, &to, 0))) {
                return false;
            }
            std::memcpy(to, from, size);
            buffer->Unlock();
            return true;
        }

        // Once for each type, when the game has set its model and texture.
        void MakeShape(IDirect3DDevice9* device, Type& type, D3DPRIMITIVETYPE kind, INT base, UINT start, UINT count)
        {
            auto& shape = type.shape;
            shape.tried = true;
            const longframes::Scope time(longframes::cutModel);
            if (!shapeLayout_) {
                const D3DVERTEXELEMENT9 elements[] = {
                    { 0, offsetof(trim::Vertex, position), D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0 },
                    { 0, offsetof(trim::Vertex, color), D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_COLOR, 0 },
                    { 0, offsetof(trim::Vertex, texture), D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_TEXCOORD, 0 },
                    { 0, offsetof(trim::Vertex, normal), D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_NORMAL, 0 },
                    // The number of the plant in its group. Not used any more, but the shader asks for it.
                    { 0, offsetof(trim::Vertex, texture), D3DDECLTYPE_FLOAT1, 0, D3DDECLUSAGE_TEXCOORD, 1 },
                    { 1, 0, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, kInstanceUsage }, D3DDECL_END()
                };
                device->CreateVertexDeclaration(elements, &shapeLayout_);
            }
            trim::Triangles model;
            {
                const longframes::Scope reading(longframes::readModel);
                model = trim::ModelOf(device, kind, base, start, count);
            }
            shape.bothSides = !model.empty() && trim::DropBacks(model);
            const auto cards = trim::CardsOf(model);
            trim::Box box;
            IDirect3DBaseTexture9* texture{};
            device->GetTexture(0, &texture);
            if (fitCards && texture && texture->GetType() == D3DRTYPE_TEXTURE) {
                const longframes::Scope reading(longframes::readTexture);
                UINT width = 0, height = 0;
                const auto alpha = trim::Alpha(device, static_cast<IDirect3DTexture9*>(texture), width, height);
                if (!alpha.empty()) box = trim::BoxOf(alpha, width, height);
            }
            if (texture) texture->Release();
            const auto mesh = trim::MeshOf(trim::Fit(cards, box));
            const auto vertexSize = mesh.vertices.size() * sizeof(trim::Vertex);
            const auto indexSize = mesh.indices.size() * sizeof mesh.indices[0];
            if (mesh.indices.empty() || !shapeLayout_ ||
                FAILED(device->CreateVertexBuffer(UINT(vertexSize), D3DUSAGE_WRITEONLY, 0, pool_,
                    &shape.vertices, nullptr)) ||
                FAILED(device->CreateIndexBuffer(UINT(indexSize), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16,
                    pool_, &shape.indices, nullptr)) ||
                !Store(shape.vertices, mesh.vertices.data(), vertexSize) ||
                !Store(shape.indices, mesh.indices.data(), indexSize)) {
                Log("%s: drawn as it is", type.parameters.model);
                return;
            }
            shape.vertexCount = UINT(mesh.vertices.size());
            shape.triangles = UINT(mesh.indices.size() / 3);
            shape.half = simpleFar && mesh.half * 4 >= shape.triangles && mesh.half * 4 <= shape.triangles * 3 ? mesh.half : shape.triangles;
            Log("%s: %u triangles of %u, %u corners, far away %u; %.0f%% of the area kept", type.parameters.model,
                shape.triangles, count, shape.vertexCount, shape.half, 100 * trim::Area(mesh) / trim::Area(trim::MeshOf(cards)));
        }

        void DrawType(IDirect3DDevice9* device, Type& type, D3DPRIMITIVETYPE kind, INT base, UINT lowest,
            UINT vertices, UINT start, UINT count)
        {
            const longframes::Scope time(longframes::drawPlants);
            IDirect3DVertexShader9* vertexShader{};
            IDirect3DPixelShader9* pixelShader{};
            IDirect3DVertexDeclaration9* declaration{};
            device->GetVertexShader(&vertexShader);
            device->GetPixelShader(&pixelShader);
            device->GetVertexDeclaration(&declaration);
            if (vertexShader && pixelShader && declaration) {
                auto* const newVertex = Changed(device, vertexShader);
                auto* const newPixel = Changed(device, pixelShader);
                const auto* const layout = LayoutOf(device, declaration);
                failed = failed || !newVertex || !newPixel || !layout;
                if (!failed) {
                    float view[4][4];
                    device->GetVertexShaderConstantF(9, view[0], 4);
                    if (!type.shape.tried && (fitCards || simpleFar)) {
                        MakeShape(device, type, kind, base, start, count);
                    }
                    const auto& shape = type.shape;
                    const bool own = shape.triangles != 0;
                    const UINT stream = own ? 1 : layout->stream;
                    // The game may keep a stream of its own where ours goes.
                    IDirect3DVertexBuffer9* gameSecond{};
                    UINT secondOffset = 0, secondStride = 0;
                    device->GetStreamSource(stream, &gameSecond, &secondOffset, &secondStride);
                    IDirect3DVertexBuffer9* gameVertices{};
                    IDirect3DIndexBuffer9* gameIndices{};
                    UINT gameOffset = 0, gameStride = 0;
                    if (own) {
                        device->GetStreamSource(0, &gameVertices, &gameOffset, &gameStride);
                        device->GetIndices(&gameIndices);
                        device->SetStreamSource(0, shape.vertices, 0, sizeof(trim::Vertex));
                        device->SetIndices(shape.indices);
                    }
                    DWORD gameCull = D3DCULL_NONE;
                    if (own && shape.bothSides) {
                        device->GetRenderState(D3DRS_CULLMODE, &gameCull);
                        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
                    }
                    DWORD gameSmooth = TRUE;
                    device->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &gameSmooth);
                    float gameSize[4];
                    device->GetVertexShaderConstantF(shader::kSize, gameSize, 1);
                    device->SetVertexShader(newVertex);
                    device->SetPixelShader(newPixel);
                    device->SetVertexDeclaration(own ? shapeLayout_ : layout->declaration);
                    visible_.clear();
                    Sides sides;
                    SidesOf(view, sides);
                    for (auto& [key, block] : type.blocks) {
                        block.ring = RingOf(key);
                        // Not all at once after a step into another cell; either size of parts will do meanwhile.
                        const bool large = thin && (block.ring >= kLargeRing || (block.large && block.ring == kLargeRing - 1));
                        if (large != block.large && resized_ < kResized) {
                            block.large = large;
                            block.changed = true;
                            ++resized_;
                        }
                        if (!Fill(device, block)) {
                            continue;
                        }
                        // Parts that follow each other in the buffer are drawn at once.
                        Run run{ 0, &block, 0, 0, 1 };
                        const auto done = [&] {
                            if (run.count != 0) visible_.push_back(run);
                            run.count = 0;
                        };
                        for (const auto& part : block.parts) {
                            if (part.hidden || !InView(part, sides)) {
                                done();
                                continue;
                            }
                            if (run.count != 0 && ShareOf(part) < 1) {
                                done();
                            }
                            if (run.count == 0) {
                                run.first = part.first;
                                run.depth = view[3][3];
                                for (int i = 0; i < 3; ++i) run.depth += view[3][i] * part.middle[i];
                            }
                            const float share = ShareOf(part);
                            if (share < 1) {
                                run.count += std::max(1u, UINT(float(part.count) * share));
                                run.width = std::min(kWidest, 1 / std::sqrt(share));
                                done();
                                run.width = 1;
                                continue;
                            }
                            run.count += part.count;
                        }
                        done();
                    }
                    std::sort(visible_.begin(), visible_.end(),
                        [](const Run& a, const Run& b) { return a.depth < b.depth; });
                    for (const auto& run : visible_) {
                        const Block& block = *run.block;
                        const bool half = own && block.ring >= kSimpleRing && shape.half < shape.triangles;
                        device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, block.ring > smoothCells ? FALSE : gameSmooth);
                        const float width = run.width * (half ? kSimpleWidth : 1);
                        const float size[4] = { width, width, 1, 1 };
                        device->SetVertexShaderConstantF(shader::kSize, size, 1);
                        for (UINT i = 0; i < stream; ++i) {
                            device->SetStreamSourceFreq(i, D3DSTREAMSOURCE_INDEXEDDATA | run.count);
                        }
                        device->SetStreamSourceFreq(stream, UINT(D3DSTREAMSOURCE_INSTANCEDATA) | 1u);
                        device->SetStreamSource(stream, block.buffer, run.first * UINT(sizeof(Instance)), sizeof(Instance));
                        if (own) {
                            gameDraw_(device, D3DPT_TRIANGLELIST, 0, 0, shape.vertexCount, 0,
                                half ? shape.half : shape.triangles);
                        } else {
                            gameDraw_(device, kind, base, lowest, vertices, start, count);
                        }
                        ++draws;
                        plants += run.count;
                    }
                    for (UINT i = 0; i <= stream; ++i) {
                        device->SetStreamSourceFreq(i, 1);
                    }
                    device->SetStreamSource(stream, gameSecond, secondOffset, secondStride);
                    if (gameSecond) gameSecond->Release();
                    if (own) {
                        device->SetStreamSource(0, gameVertices, gameOffset, gameStride);
                        device->SetIndices(gameIndices);
                        if (gameVertices) gameVertices->Release();
                        if (gameIndices) gameIndices->Release();
                    }
                    if (own && shape.bothSides) device->SetRenderState(D3DRS_CULLMODE, gameCull);
                    device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, gameSmooth);
                    device->SetVertexShaderConstantF(shader::kSize, gameSize, 1);
                    device->SetVertexDeclaration(declaration);
                    device->SetVertexShader(vertexShader);
                    device->SetPixelShader(pixelShader);
                }
            }
            if (vertexShader) vertexShader->Release();
            if (pixelShader) pixelShader->Release();
            if (declaration) declaration->Release();
        }

        State state_{ State::unknown };
        IDirect3DDevice9* device_{};
        D3DPOOL pool_{ D3DPOOL_MANAGED };
        Point eye_{};
        int resized_{};  // blocks, in this frame
        int cellX_{}, cellY_{};  // where the camera is
        IDirect3DVertexDeclaration9* shapeLayout_{};
        std::map<std::uint32_t, Type> types_;  // by FormID
        std::unordered_map<const Group*, Type*> bySample_;
        std::vector<Run> visible_;
        std::unordered_map<IDirect3DVertexShader9*, IDirect3DVertexShader9*> vertexShaders_;
        std::unordered_map<IDirect3DPixelShader9*, IDirect3DPixelShader9*> pixelShaders_;
        std::unordered_map<IDirect3DVertexDeclaration9*, Layout> layouts_;
    };

    Instancing instancing;
    constexpr OwnGrass kInstanced{
        [](int x, int y, const GrassParameters& parameters, const Point* points, const float* lights, std::size_t count,
            bool last) {
            return instancing.Add(x, y, parameters, points, lights, count, last);
        },
        [](int x, int y) { instancing.Remove(x, y); },
        [] { instancing.Forget(); },
        [](const Point& eye) { instancing.Frame(eye); },
        [](OwnGrass::Use use, void* to) { instancing.EachPart(use, to); },
    };

    void ReadInstancingSettings(bool byDefault, bool fitCards, int smoothCells)
    {
        const auto isOn = [](const char* key, bool otherwise) {
            return GetPrivateProfileIntA("Performance", key, otherwise, kSettingsFile) != 0;
        };
        if (isOn("Instancing", byDefault)) {
            ownGrass = &kInstanced;
            instancing.thin = GetPrivateProfileIntA("DistantGrass", "ThinWithDistance", kThinByDefault, kSettingsFile) != 0;
            instancing.fitCards = isOn("FitCards", fitCards);
            instancing.simpleFar = isOn("SimpleFarPlants", true);
            instancing.smoothCells = int(GetPrivateProfileIntA("Performance", "SmoothCells", smoothCells, kSettingsFile));
        }
    }

    void BeforeInstancedFrame()
    {
        const char* scene = ownGrass ? *kSceneGraph : nullptr;
        const char* camera = scene ? *reinterpret_cast<char* const*>(scene + kCamera) : nullptr;
        if (camera) {
            ownGrass->frame(*reinterpret_cast<const Point*>(camera + kWorldPosition));
        }
    }

    void AfterInstancedFrame()
    {
        static unsigned frames;
        if (ownGrass && instancing.failed) {
            Log("instancing is off: the game draws the grass");
            farGrass.Restart();
            instancing.Forget();
            ownGrass = nullptr;
        }
        if (ownGrass) {
            instancing.Restore();
        }
        if (ownGrass && ++frames % 1200 == 0) {
            Log("instanced: %llu draws and %llu plants a frame", instancing.draws / 1200, instancing.plants / 1200);
            Log("a frame: %llu grass groups prepared, %llu draws by the game, %llu samples; %zu samples made, %llu dropped by the game",
                instancing.prepared / 1200, instancing.gameDraws / 1200, instancing.matched / 1200, instancing.Samples(),
                instancing.dropped);
            instancing.draws = instancing.plants = 0;
            instancing.prepared = instancing.gameDraws = instancing.matched = 0;
        }
    }
}
