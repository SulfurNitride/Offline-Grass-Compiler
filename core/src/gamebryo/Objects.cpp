#include "ogc/gamebryo/Objects.h"

#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <exception>
#include <mutex>
#include <set>
#include <thread>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace ogc::gamebryo
{
    void Parallel(std::size_t count, unsigned threads,
        const std::function<void(std::size_t)>& work)
    {
        std::atomic<std::size_t> next{ 0 };
        std::exception_ptr error;
        std::mutex lock;
        const auto run = [&] {
            for (std::size_t i; (i = next++) < count;) {
                try {
                    work(i);
                } catch (...) {
                    const std::scoped_lock hold(lock);
                    if (!error) error = std::current_exception();
                    next = count;
                }
            }
        };
        std::vector<std::thread> pool;
        for (unsigned i = 1; i < threads; ++i) pool.emplace_back(run);
        run();
        for (auto& thread : pool) thread.join();
        if (error) std::rethrow_exception(error);
    }

    void ReturnMemory()
    {
#ifdef __GLIBC__
        malloc_trim(0);
#endif
    }

    ObjectWorld LoadObjects(const Game& game, const World& world,
        std::span<const ogc::AssetSourcePtr> assets, unsigned threads)
    {
        std::map<std::string, std::size_t> slots;
        for (const auto& object : world.objects) slots.emplace(object.model, 0);
        std::vector<const std::string*> paths;
        for (auto& [path, slot] : slots) {
            slot = paths.size();
            paths.push_back(&path);
        }
        std::vector<ogc::NgioModelCollision> models(paths.size());
        Parallel(paths.size(), threads, [&](std::size_t i) {
            if (paths[i]->ends_with(".spt")) {
                models[i].error = "SpeedTree model";
                return;
            }
            const auto asset = ogc::ResolveGrassModelAsset(*paths[i], assets);
            if (!asset) {
                models[i].error = asset.status == ogc::AssetReadStatus::notFound ?
                    "file not found" : asset.error;
                return;
            }
            models[i] = game.collision(asset.bytes);
        });

        ObjectWorld result;
        result.collision = std::make_unique<ogc::NgioCollisionWorld>();
        std::vector<std::optional<std::uint32_t>> index(models.size());
        std::vector<std::string> state(models.size());
        for (std::size_t i = 0; i < models.size(); ++i) {
            for (const auto& [shape, count] : models[i].unsupported) {
                result.notes["shape not read: " + shape] += count;
            }
            if (!models[i].error.empty()) {
                state[i] = models[i].error;
            } else if (models[i].Empty()) {
                state[i] = "no collision";
            } else {
                std::set<int> layers;
                for (const auto& piece : models[i].pieces) layers.insert(piece.layer);
                for (const auto layer : layers) {
                    ++result.notes["models with layer " + std::to_string(layer)];
                }
                index[i] = result.collision->AddModel(std::move(models[i]));
            }
        }
        for (const auto& object : world.objects) {
            const auto slot = slots.at(object.model);
            if (!index[slot]) {
                ++result.notes["object without: " + state[slot]];
                ++result.missing[state[slot] + ": " + object.model];
                continue;
            }
            ++result.notes["object with collision"];
            ogc::NgioInstance instance;
            instance.model = *index[slot];
            instance.angles = object.angles;
            instance.toWorld.rotation = ogc::NgioReferenceRotation(object.angles);
            instance.toWorld.translation = object.position;
            instance.toWorld.scale = object.scale;
            instance.referenceLocalId = object.formId;
            result.collision->AddInstance(0, std::move(instance));
        }
        return result;
    }

    std::optional<std::uint32_t> SealedIn(const ogc::NgioCollisionWorld& collision,
        const std::array<float, 3>& position, std::uint64_t layers)
    {
        constexpr float kReach = 2048.0f;  // a building; not a dome over a map
        constexpr int kDirections = 64;
        constexpr int kWalls = kDirections * 7 / 8;
        // Unit circle by repeated turning: sin and cos may differ in the last
        // bit between platforms. cos and sin of 2 pi / 64.
        static const auto circle = [] {
            std::array<std::array<float, 2>, kDirections> points{};
            double x = 1.0, y = 0.0;
            for (auto& point : points) {
                point = { float(x), float(y) };
                const double next = x * 0.99518472667219693 - y * 0.098017140329560604;
                y = x * 0.098017140329560604 + y * 0.99518472667219693;
                x = next;
            }
            return points;
        }();
        // At the height of the grass, not of the ground, which a threshold hides.
        const std::array<float, 3> eye{ position[0], position[1], position[2] + 32.0f };
        const auto roofs = collision.CastRay(0, eye,
            { eye[0], eye[1], eye[2] + kReach }, layers, [](const auto&) { return true; });
        for (const auto& roof : roofs) {
            // Other objects before its walls, such as doors, change nothing.
            const auto& itself = collision.Instance(roof.instance);
            // Level, and rising, for low walls and holes in walls.
            const auto closed = [&](float rise) {
                return std::ranges::count_if(circle, [&](const std::array<float, 2>& way) {
                    return collision.RayHits(itself, eye, { eye[0] + way[0] * kReach,
                        eye[1] + way[1] * kReach, eye[2] + rise * kReach }, layers);
                }) >= kWalls;
            };
            if (closed(0.0f) && closed(0.35f)) return roof.instance;
        }
        return std::nullopt;
    }

    std::optional<ogc::GrassObjectBounds> GrassBounds(const Game& game,
        std::span<const std::byte> nif)
    {
        const auto directory = game.blocks(nif);
        if (!directory) return std::nullopt;
        std::array<float, 3> low{ 1e9f, 1e9f, 1e9f }, high{ -1e9f, -1e9f, -1e9f };
        for (std::size_t i = 0; i < directory.directory.Blocks().size(); ++i) {
            const auto block = directory.directory.Block(i);
            if (!block || (block->type != "NiTriShapeData" && block->type != "NiTriStripsData")) {
                continue;
            }
            // Group id (from 10.1.0.114), vertex count, two flags (from 10.1.0.0),
            // "has vertices", the vertices.
            const auto version = directory.directory.FileVersion();
            const std::size_t start = version >= 0x0A010072u ? 4 : 0;
            const std::size_t has = start + (version >= 0x0A010000u ? 4 : 2);
            std::uint16_t count{};
            if (block->bytes.size() < has + 1 || block->bytes[has] == std::byte{ 0 }) continue;
            std::memcpy(&count, block->bytes.data() + start, 2);
            if (block->bytes.size() < has + 1 + std::size_t(count) * 12) return std::nullopt;
            for (std::size_t vertex = 0; vertex < count; ++vertex) {
                float point[3];
                std::memcpy(point, block->bytes.data() + has + 1 + vertex * 12, sizeof point);
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    if (!std::isfinite(point[axis])) return std::nullopt;
                    low[axis] = std::min(low[axis], point[axis]);
                    high[axis] = std::max(high[axis], point[axis]);
                }
            }
        }
        if (low[0] > high[0]) return std::nullopt;
        ogc::GrassObjectBounds bounds;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            bounds.minimum[axis] = std::int16_t(std::clamp(std::floor(low[axis]), -32768.0f, 32767.0f));
            bounds.maximum[axis] = std::int16_t(std::clamp(std::ceil(high[axis]), -32768.0f, 32767.0f));
        }
        return bounds;
    }

    ogc::GrassObjectBounds Largest(ogc::GrassObjectBounds bounds, const ogc::GrassData& data)
    {
        const float most = 1.0f + std::clamp(std::abs(data.heightRange), 0.0f, 10.0f);
        for (std::size_t axis = (data.flags & ogc::kGrassUniformScale) ? 0 : 2; axis < 3; ++axis) {
            const auto grow = [most](std::int16_t value) {
                const float grown = float(value) * most;
                return std::int16_t(std::clamp(grown < 0 ? std::floor(grown) : std::ceil(grown),
                    -32768.0f, 32767.0f));
            };
            bounds.minimum[axis] = grow(bounds.minimum[axis]);
            bounds.maximum[axis] = grow(bounds.maximum[axis]);
        }
        return bounds;
    }
}
