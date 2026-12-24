// Experimental: draws the cache's grass with instancing, as Fallout 4 does.
// docs/experiments/E-oblivion-instancing.md
//
// The game keeps one plant of each grass, far below the world. Whenever it draws that
// plant, all of its state is set: textures, light, fog, fade, wind. The plugin then
// repeats the draw with the plants from its own buffers. The game's shaders, or those a
// mod put in their place, read a plant from a constant; a copy of them is changed to
// read it from the buffer.
#pragma once

#include "ShaderModel3.h"

#include <d3d9.h>

namespace
{
    class Instancing
    {
    public:
        bool Ready()
        {
            if (state_ == State::unknown) {
                state_ = Install() ? State::on : State::off;
                Log(state_ == State::on ? "instancing is on" : "instancing is not possible: the game draws the grass");
            }
            return state_ == State::on;
        }

        // The same numbers as the game's AddGrass (0x007C4F50) makes.
        bool Add(int cellX, int cellY, const GrassParameters& parameters, const Point* points,
            const float* lights, std::size_t count)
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
            for (auto& [form, type] : types_) {
                // The nodes above it too: the game leaves out a node with all it holds.
                for (char* object = type.object; object;
                    object = *reinterpret_cast<char**>(object + kParent)) {
                    auto* const bound = reinterpret_cast<float*>(object + kWorldBound);
                    bound[0] = eye.x;
                    bound[1] = eye.y;
                    bound[2] = eye.z;
                    bound[3] = 100000;
                    if (object == *kGrassNode) {
                        break;
                    }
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
        struct Block  // the plants of one type in one cell
        {
            ~Block()
            {
                if (buffer) buffer->Release();
            }
            std::vector<Instance> added;
            IDirect3DVertexBuffer9* buffer{};
            UINT capacity{}, count{};
            float low[3]{}, high[3]{};
            bool changed{};
        };
        struct Type
        {
            GrassParameters parameters{};
            Group* sample{};
            char* object{};  // the sample's, held by the plugin
            std::map<Key, Block> blocks;
        };

        static constexpr std::size_t kParent = 0x1C, kWorldBound = 0x20;  // center, radius
        static constexpr int kSampleCell = 30000;
        static constexpr std::uintptr_t kRenderer = 0x00B3F928;
        static constexpr std::size_t kDevice = 0x280;
        // The two calls of the function that copies a group's plants to the shader (0x007E6A90).
        static constexpr std::uintptr_t kPrepareCalls[] = { 0x007E91F8, 0x007F7D31 };
        static constexpr std::uintptr_t kPrepare = 0x007E6A90;
        static constexpr std::size_t kGroupOfProperty = 0x9C;
        static constexpr std::size_t kDrawIndexedPrimitive = 82;  // in the device's table
        static constexpr BYTE kInstanceUsage = 7;                 // TEXCOORD7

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
                using Delete = void(__thiscall*)(void* object, int free);
                (**reinterpret_cast<Delete**>(type.object))(type.object, 1);
            }
            type.sample = nullptr;
            type.object = nullptr;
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
            self_ = this;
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
                            InterlockedIncrement(&References(type.object));
                            bySample_[type.sample] = &type;
                            return true;
                        }
                    }
                }
            }
            return false;
        }

        // Fills a block's buffer again when plants were added.
        static bool Fill(IDirect3DDevice9* device, Block& block)
        {
            if (!block.changed) {
                return block.count != 0;
            }
            block.changed = false;
            const std::size_t count = block.added.size();
            block.count = 0;
            if (count == 0) {
                return false;
            }
            if (count > block.capacity) {
                if (block.buffer) block.buffer->Release();
                block.buffer = nullptr;
                block.capacity = UINT(count + count / 4);
                // Managed: it survives a lost device.
                if (FAILED(device->CreateVertexBuffer(block.capacity * sizeof(Instance), D3DUSAGE_WRITEONLY, 0,
                        D3DPOOL_MANAGED, &block.buffer, nullptr))) {
                    block.capacity = 0;
                    return false;
                }
            }
            void* to;
            if (FAILED(block.buffer->Lock(0, UINT(count * sizeof(Instance)), &to, 0))) {
                return false;
            }
            std::copy(block.added.begin(), block.added.end(), static_cast<Instance*>(to));
            std::fill_n(block.low, 3, 1e30f);
            std::fill_n(block.high, 3, -1e30f);
            for (const auto& plant : block.added) {
                const float at[3] = { plant.x, plant.y, plant.z };
                for (int i = 0; i < 3; ++i) {
                    block.low[i] = std::min(block.low[i], at[i] - 200);
                    block.high[i] = std::max(block.high[i], at[i] + 200);
                }
            }
            block.buffer->Unlock();
            block.count = UINT(count);
            return true;
        }

        // `view` holds the rows of ModelViewProj, c9 to c12 in every grass shader.
        static bool InView(const Block& block, const float (&view)[4][4])
        {
            unsigned outside = 0x1F;
            for (int corner = 0; corner < 8; ++corner) {
                const float at[4] = { corner & 1 ? block.high[0] : block.low[0],
                    corner & 2 ? block.high[1] : block.low[1], corner & 4 ? block.high[2] : block.low[2], 1 };
                float clip[4]{};
                for (int row = 0; row < 4; ++row) {
                    for (int i = 0; i < 4; ++i) clip[row] += view[row][i] * at[i];
                }
                outside &= (clip[0] < -clip[3] ? 1u : 0) | (clip[0] > clip[3] ? 2u : 0) |
                    (clip[1] < -clip[3] ? 4u : 0) | (clip[1] > clip[3] ? 8u : 0) | (clip[2] < 0 ? 16u : 0);
            }
            return outside == 0;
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

        void DrawType(IDirect3DDevice9* device, Type& type, D3DPRIMITIVETYPE kind, INT base, UINT lowest,
            UINT vertices, UINT start, UINT count)
        {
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
                if (newVertex && newPixel && layout) {
                    float view[4][4];
                    device->GetVertexShaderConstantF(9, view[0], 4);
                    device->SetVertexShader(newVertex);
                    device->SetPixelShader(newPixel);
                    device->SetVertexDeclaration(layout->declaration);
                    visible_.clear();
                    for (auto& [key, block] : type.blocks) {
                        if (Fill(device, block) && InView(block, view)) {
                            // Depth of the middle: near blocks first, so that they hide pixels of far ones.
                            float depth = view[3][3];
                            for (int i = 0; i < 3; ++i) depth += view[3][i] * (block.low[i] + block.high[i]) / 2;
                            visible_.push_back({ depth, &block });
                        }
                    }
                    std::sort(visible_.begin(), visible_.end(),
                        [](const auto& a, const auto& b) { return a.first < b.first; });
                    for (const auto& [depth, shown] : visible_) {
                        const Block& block = *shown;
                        for (UINT i = 0; i < layout->stream; ++i) {
                            device->SetStreamSourceFreq(i, D3DSTREAMSOURCE_INDEXEDDATA | block.count);
                        }
                        device->SetStreamSourceFreq(layout->stream, UINT(D3DSTREAMSOURCE_INSTANCEDATA) | 1u);
                        device->SetStreamSource(layout->stream, block.buffer, 0, sizeof(Instance));
                        gameDraw_(device, kind, base, lowest, vertices, start, count);
                        ++draws;
                        plants += block.count;
                    }
                    for (UINT i = 0; i <= layout->stream; ++i) {
                        device->SetStreamSourceFreq(i, 1);
                    }
                    device->SetStreamSource(layout->stream, nullptr, 0, 0);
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
        std::map<std::uint32_t, Type> types_;  // by FormID
        std::unordered_map<const Group*, Type*> bySample_;
        std::vector<std::pair<float, Block*>> visible_;
        std::unordered_map<IDirect3DVertexShader9*, IDirect3DVertexShader9*> vertexShaders_;
        std::unordered_map<IDirect3DPixelShader9*, IDirect3DPixelShader9*> pixelShaders_;
        std::unordered_map<IDirect3DVertexDeclaration9*, Layout> layouts_;
    };
}
