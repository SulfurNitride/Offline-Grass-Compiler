#include "ogc/gamebryo/Placement.h"

#include <algorithm>
#include <cmath>

namespace ogc::gamebryo
{
    namespace
    {
        // SplitMix64: small, and the same on every platform.
        class Random
        {
        public:
            explicit Random(std::uint64_t seed) : state_(seed) {}
            std::uint64_t Next()
            {
                auto z = (state_ += 0x9E3779B97F4A7C15u);
                z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
                z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
                return z ^ (z >> 31);
            }
            float Unit() { return float(Next() >> 40) / 16777216.0f; }  // [0, 1)
            float Signed() { return Unit() * 2.0f - 1.0f; }

        private:
            std::uint64_t state_;
        };

        float Cosine(int degrees)
        {
            return float(std::cos(degrees * 0.017453292519943295));
        }

        float DensityAt(const std::array<float, 9>& d, float u, float v)
        {
            const int column = int(u), row = int(v);
            const int right = std::min(column + 1, 2), up = std::min(row + 1, 2);
            const float fx = u - float(column), fy = v - float(row);
            const auto at = [&](int c, int r) { return d[std::size_t(r * 3 + c)]; };
            return (at(column, row) * (1 - fx) + at(right, row) * fx) * (1 - fy) +
                (at(column, up) * (1 - fx) + at(right, up) * fx) * fy;
        }

        struct Corner
        {
            int x, y;
        };

        // TESObjectLAND::GetCoordData: the land triangle under a point. A point on
        // a line between squares counts for the lower one. `x` and `y` from the
        // cell's corner.
        struct Triangle
        {
            int column, row;
            float x, y;  // in the square
            std::array<Corner, 3> corners;

            std::size_t Vertex(Corner corner) const
            {
                return std::size_t((row + corner.y) * 33 + column + corner.x);
            }
        };

        Triangle TriangleAt(float x, float y)
        {
            const auto square = [](float value) {
                const int whole = int(value / 128);
                return whole > 0 && float(whole * 128) == value ? whole - 1 : whole;
            };
            Triangle result{ square(x), square(y), 0, 0, {} };
            const float fx = result.x = x - float(result.column * 128);
            const float fy = result.y = y - float(result.row * 128);
            if ((result.column + result.row) % 2 == 0) {
                result.corners = { fx > fy ? Corner{ 1, 0 } : Corner{ 0, 1 }, Corner{ 0, 0 }, Corner{ 1, 1 } };
            } else {
                result.corners = { fx + fy > 128 ? Corner{ 1, 1 } : Corner{ 0, 0 }, Corner{ 1, 0 }, Corner{ 0, 1 } };
            }
            return result;
        }

        std::size_t NearestVertex(const Triangle& triangle)
        {
            float best = 0;
            Corner nearest{};
            for (std::size_t i = 0; i < 3; ++i) {
                const auto corner = triangle.corners[i];
                const float dx = float(corner.x * 128) - triangle.x, dy = float(corner.y * 128) - triangle.y;
                const float distance = dx * dx + dy * dy;
                if (i == 0 || distance < best) {
                    best = distance;
                    nearest = corner;
                }
            }
            return triangle.Vertex(nearest);
        }

        // Oblivion blends the corners' normals at the nearest vertex instead of at
        // the point, which leaves one corner: the square's first, or its second for
        // the upper triangle of a square cut the other way.
        std::size_t FixedVertex(const Triangle& triangle)
        {
            const bool other = (triangle.column + triangle.row) % 2 != 0;
            return triangle.Vertex({ other && triangle.corners[0].x == 1 ? 1 : 0, 0 });
        }

        void Normalize(std::array<float, 3>& vector)
        {
            const float length = std::sqrt(vector[0] * vector[0] + vector[1] * vector[1] +
                vector[2] * vector[2]);
            for (auto& value : vector) value = length > 0 ? value / length : 0;
            if (length == 0) vector[2] = 1;
        }

        // Of the triangle itself, upwards.
        std::array<float, 3> FaceNormal(const Land& land, const Triangle& triangle)
        {
            const auto edge = [&](std::size_t i) {
                const auto a = triangle.corners[0], b = triangle.corners[i];
                return std::array<float, 3>{ float((b.x - a.x) * 128), float((b.y - a.y) * 128),
                    land.heights[triangle.Vertex(b)] - land.heights[triangle.Vertex(a)] };
            };
            const auto a = edge(1), b = edge(2);
            std::array<float, 3> normal{ a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0] };
            if (normal[2] < 0) {
                for (auto& value : normal) value = -value;
            }
            Normalize(normal);
            return normal;
        }

        // TESGrass water states 0 to 5.
        bool WaterForbids(std::uint32_t state, float ground, float water, float distance)
        {
            switch (state) {
            case 0: return water - distance > ground;
            case 1: return ground < water || water + distance < ground;
            case 2: return water - distance < ground;
            case 3: return ground > water || water - distance > ground;
            case 4: return water + distance > ground && water - distance < ground;
            case 5: return water + distance < ground || water - distance > ground;
            default: return false;
            }
        }
    }

    std::vector<ChunkGrass> GrassOfChunk(const World& world, const Land& land,
        int chunkX, int chunkY, const Settings& settings)
    {
        constexpr std::size_t kMost = 16;
        const auto quad = std::size_t((chunkY / 4) * 2 + chunkX / 4);
        const int center = ((chunkY % 4) * 4 + 2) * kSide + (chunkX % 4) * 4 + 2;
        const float threshold = std::clamp(settings.textureThreshold, 0.0f, 0.9f);
        // Vertices of the 3 x 3 pattern are one apart here and lie in the middle
        // of the chunk, though the game spreads them over all of it.
        std::array<std::size_t, 9> vertex{};
        for (int i = 0; i < 9; ++i) {
            vertex[std::size_t(i)] = std::size_t(center + (i / 3 - 1) * kSide + i % 3 - 1);
        }
        std::vector<ChunkGrass> result;
        const auto add = [&](std::uint32_t texture, const std::array<float, 9>& cover) {
            const auto grasses = world.textureGrasses.find(texture);
            if (grasses == world.textureGrasses.end()) return;
            int used = 0;
            for (const auto id : grasses->second) {
                if (result.size() >= kMost || used > settings.grassesPerTexture) break;
                const auto grass = world.grasses.find(id);
                if (grass == world.grasses.end()) continue;
                ++used;
                ChunkGrass entry{ id, {} };
                float sum = 0;
                for (std::size_t i = 0; i < 9; ++i) {
                    entry.density[i] = cover[i] > threshold ?
                        float(grass->second.record.data.density / 100.0) : 0.0f;
                    sum += entry.density[i];
                }
                if (sum / 9.0 < threshold) entry.density = {};
                result.push_back(entry);
            }
        };
        const auto& opacity = land.opacity[quad];
        std::array<float, 9> cover{};
        for (std::size_t i = 0; i < 9; ++i) {
            float covered = 0;
            for (const auto value : opacity[vertex[i]]) covered += value;
            cover[i] = 1.0f - covered;
        }
        add(land.base[quad], cover);
        for (std::size_t layer = 0; layer < kLayers; ++layer) {
            bool any = false;
            for (std::size_t i = 0; i < 9; ++i) {
                cover[i] = opacity[vertex[i]][layer];
                any |= cover[i] > 0.1f;
            }
            if (any) add(land.layer[quad][layer], cover);
        }
        return result;
    }

    std::optional<Surface> SurfaceAt(const World& world, float x, float y,
        std::uint8_t grassFlags)
    {
        const int cellX = int(std::floor(x / 4096)), cellY = int(std::floor(y / 4096));
        const auto found = world.lands.find({ cellY, cellX });
        if (found == world.lands.end()) return std::nullopt;
        const auto& land = found->second;
        Surface surface;
        surface.height = ogc::SampleLandscapeHeight(land.heights, cellX, cellY, x, y);
        const auto triangle = TriangleAt(x - float(cellX * 4096), y - float(cellY * 4096));
        const auto at = NearestVertex(triangle) * 3;
        const auto normalAt = world.rules.normalOfFixedCorner ? FixedVertex(triangle) * 3 : at;
        for (std::size_t i = 0; i < 3; ++i) {
            surface.normal[i] = float(std::int8_t(land.normals[normalAt + i]));
        }
        Normalize(surface.normal);
        if (world.rules.fitToSlope && (grassFlags & ogc::kGrassFitToSlope)) {
            const auto face = FaceNormal(land, triangle);
            if (grassFlags & ogc::kGrassVertexLighting) {
                surface.normal = face;
            } else {
                for (std::size_t i = 0; i < 3; ++i) surface.normal[i] += face[i];
                Normalize(surface.normal);
            }
        }
        surface.light = (float(land.colors[at]) * 0.31f + float(land.colors[at + 1]) * 0.37f +
            float(land.colors[at + 2]) * 0.32f) / 255.0f;
        return surface;
    }

    PlacedCell PlaceCell(const World& world, CellCoordinates cell, const Settings& settings,
        const Allowed& allowed, Counts& counts)
    {
        const auto& land = world.lands.at(cell);
        PlacedCell result;
        // Plants can stand a little outside the cell.
        result.baseHeight = std::floor(
            *std::min_element(land.heights.begin(), land.heights.end())) - 4096;
        for (int chunk = 0; chunk < kChunksPerSide * kChunksPerSide; ++chunk) {
            const int chunkX = chunk % kChunksPerSide, chunkY = chunk / kChunksPerSide;
            const float cornerX = float(cell.second * 4096 + chunkX * kChunkSize);
            const float cornerY = float(cell.first * 4096 + chunkY * kChunkSize);
            // The game makes a grass once per chunk; join its texture layers.
            std::vector<ChunkGrass> types;
            for (const auto& entry : GrassOfChunk(world, land, chunkX, chunkY, settings)) {
                const auto same = std::find_if(types.begin(), types.end(),
                    [&](const ChunkGrass& other) { return other.grass == entry.grass; });
                if (same == types.end()) {
                    types.push_back(entry);
                    continue;
                }
                for (std::size_t i = 0; i < 9; ++i) {
                    same->density[i] = std::max(same->density[i], entry.density[i]);
                }
            }
            for (const auto& type : types) {
                const auto& grass = world.grasses.at(type.grass);
                const auto& data = grass.record.data;
                if (!(data.positionRange > 0)) continue;
                const int own = int(float(kChunkSize) / data.positionRange);
                const int game = std::min(own, kChunkSize / std::max(settings.minGrassSize, 1));
                const int steps = int(std::lround(game * std::sqrt(settings.density)));
                auto density = type.density;
                if (world.rules.keepDensityWhenCapped && own > game) {
                    for (auto& value : density) value /= float(game) / float(own);
                }
                const float minimum = Cosine(data.minimumSlopeDegrees);
                const float maximum = Cosine(data.maximumSlopeDegrees);
                PlacedChunk placed{ std::uint16_t(chunk), type.grass, {} };
                Random random(grass.key ^ (std::uint64_t(std::uint32_t(cell.first)) << 32 |
                    std::uint32_t(cell.second)) * 0x2545F4914F6CDD1Du ^
                    std::uint64_t(chunk) * 0xD6E8FEB86659FD93u);
                for (int i = 0; i < steps; ++i) {
                    for (int j = 0; j < steps; ++j) {
                        // The same draws whatever is rejected.
                        const float chance = random.Unit();
                        const float moveX = random.Signed(), moveY = random.Signed();
                        if (chance >= DensityAt(density, float(i) * 3 / float(steps),
                                          float(j) * 3 / float(steps))) {
                            continue;
                        }
                        ++counts.tried;
                        const float spread = float(kChunkSize) / float(steps);
                        const float x = std::floor(cornerX + float(i) * spread + moveX * data.positionRange);
                        const float y = std::floor(cornerY + float(j) * spread + moveY * data.positionRange);
                        const auto surface = SurfaceAt(world, x, y, data.flags);
                        if (!surface) {
                            ++counts.noLand;
                            continue;
                        }
                        if (WaterForbids(data.waterState, surface->height, land.water,
                                data.unitsFromWater)) {
                            ++counts.water;
                            continue;
                        }
                        if (surface->normal[2] < maximum || surface->normal[2] > minimum) {
                            ++counts.slope;
                            continue;
                        }
                        const float z = std::floor(surface->height);
                        if (allowed && !allowed(type.grass, { x, y, z }, surface->normal)) {
                            ++counts.blocked;
                            continue;
                        }
                        const float above = z - result.baseHeight;
                        if (above < 0 || above > 65535) {
                            ++counts.noLand;
                            continue;
                        }
                        Plant plant{};
                        plant.x = std::int16_t(x - cornerX);
                        plant.y = std::int16_t(y - cornerY);
                        plant.z = std::uint16_t(above);
                        for (std::size_t axis = 0; axis < 3; ++axis) {
                            plant.normal[axis] = std::uint8_t(std::min(247.0f,
                                (surface->normal[axis] * 0.5f + 0.5f) * 255.0f + 0.5f));
                        }
                        plant.light = std::uint8_t(surface->light * 255.0f + 0.5f);
                        placed.plants.push_back(plant);
                        ++counts.placed;
                    }
                }
                if (!placed.plants.empty()) result.chunks.push_back(std::move(placed));
            }
        }
        return result;
    }
}
