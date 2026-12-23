#include "ogc/fallout4/Placement.h"

#include "ogc/grass/Half.h"
#include "ogc/grass/LandscapeSurface.h"

#include <algorithm>
#include <cmath>

namespace ogc::fallout4
{
    namespace
    {
        constexpr std::uint32_t kPatchHalfExtent = 128;

        using Vector = std::array<float, 3>;

        // 0x33CF56..0x33CFC2
        float Lighting(const std::array<float, 4>& color, float range, float random)
        {
            float light = color[0] * 0.31F + color[1] * 0.37F;
            light += color[2] * 0.32F;
            float factor = range * 0.5F;
            factor *= random - 0.5F;
            factor += 1.0F - range;
            light *= factor;
            return light >= 1.0F ? 0.99F : std::max(light, 0.0F);
        }

        // 0x33D0C2..0x33D2FD: the rows (sine, -cosine, 0), (cosine, sine, 0) and
        // (0, 0, 1) in a frame whose third axis is the ground normal. The products
        // with zero stay, for the sign of zero.
        std::array<Vector, 3> Orientation(float sine, const Vector& normal, bool fitsToSlope)
        {
            const float cosine = std::sqrt(1.0F - sine * sine);
            const std::array<Vector, 3> turn{ { { sine, cosine, 0.0F }, { -cosine, sine, 0.0F },
                { 0.0F, 0.0F, 1.0F } } };
            if (!fitsToSlope) {
                return turn;
            }
            const float x = std::fabs(normal[0]), y = std::fabs(normal[1]), z = std::fabs(normal[2]);
            Vector first{};
            if (!(x > y) && !(x > z)) {
                first = { 0.0F, -normal[2], normal[1] };
            } else if (!(y > x) && !(y > z)) {
                first = { -normal[2], 0.0F, normal[0] };
            } else {
                first = { -normal[1], normal[0], 0.0F };
            }
            const float length = std::sqrt(first[1] * first[1] + first[0] * first[0] + first[2] * first[2]);
            if (length > 1.0E-6F) {
                const float inverse = 1.0F / length;
                for (float& value : first) {
                    value *= inverse;
                }
            } else {
                first = {};
            }
            const Vector second{ first[1] * normal[2] - first[2] * normal[1],
                first[2] * normal[0] - first[0] * normal[2],
                first[0] * normal[1] - first[1] * normal[0] };
            std::array<Vector, 3> result{};
            for (std::size_t row = 0; row < 3; ++row) {
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    float value = turn[row][1] * first[axis] + turn[row][0] * second[axis];
                    value += turn[row][2] * normal[axis];
                    result[row][axis] = value;
                }
            }
            return result;
        }
    }

    RandomTable BuildRandomTable()
    {
        // 0x165B196..0x165B236: a Mersenne Twister with other tempering masks.
        // 0x165B6A0 turns one output into a float below 1.
        std::array<std::uint32_t, 624> state{};
        state[0] = 1;
        for (std::uint32_t i = 1; i < state.size(); ++i) {
            state[i] = 0x6C078965u * (state[i - 1] ^ (state[i - 1] >> 30)) + i;
        }
        for (std::size_t i = 0; i < state.size(); ++i) {
            const auto mixed = (state[i] & 0x80000000u) | (state[(i + 1) % 624] & 0x7FFFFFFFu);
            state[i] = state[(i + 397) % 624] ^ (mixed >> 1) ^ ((mixed & 1) != 0 ? 0x9908B0DFu : 0u);
        }
        RandomTable result{};
        for (std::size_t i = 0; i < result.size(); ++i) {
            auto value = state[i];
            value ^= value >> 11;
            value ^= (value & 0xFF3A58ADu) << 7;
            value ^= (value & 0xFFFFDF8Cu) << 15;
            value ^= value >> 18;
            result[i] = static_cast<float>(value) / 4294967296.0F * 0.99998999F;
        }
        return result;
    }

    void PlacePatch(const PatchInput& input, const LandscapeRecord& land,
        const std::array<float, kLandscapeVertexCount>& heights, const RandomTable& table,
        const GrassSlopeTable& slopes, const DrawPlant& draw, std::vector<std::uint16_t>& output,
        const KeepPlant& keep)
    {
        const auto grid = BuildGrassCandidateGrid(kPatchHalfExtent, input.positionRange, input.minimumGrassSize);
        if (grid.dimension == 0) {
            return;
        }
        auto counter = input.counter;
        const auto next = [&] { return table[counter++ & (kRandomTableSize - 1)]; };
        const float half = grid.halfCellWidth;
        const float inverse = 1.0F / static_cast<float>(grid.dimension);
        const float step = inverse + inverse;
        const auto block = ComputeGrassBlockOrigin(input.cell);
        const float flattest = LookupGrassSlopeCosine(slopes, static_cast<std::int32_t>(input.minimumSlope));
        const float steepest = LookupGrassSlopeCosine(slopes, static_cast<std::int32_t>(input.maximumSlope));
        for (std::uint32_t column = 0; column < grid.dimension; ++column) {
            const float centerX = static_cast<float>(column) + 0.5F;
            const float gridX = step * centerX;
            const auto x0 = static_cast<std::int32_t>(gridX);
            const float tx = gridX - static_cast<float>(x0);
            const float x = (half + half) * centerX + input.corner[0];
            for (std::uint32_t row = 0; row < grid.dimension; ++row) {
                const float centerY = static_cast<float>(row) + 0.5F;
                const float gridY = step * centerY;
                const auto y0 = static_cast<std::int32_t>(gridY);
                const float ty = gridY - static_cast<float>(y0);
                float y = centerY * half;
                y += y;
                y += input.corner[1];
                const auto* density = input.density.data() + x0 + 3 * y0;
                const float upper = ((1.0F - tx) * density[3] + tx * density[4]) * ty;
                const float lower = (tx * density[1] + (1.0F - tx) * density[0]) * (1.0F - ty);
                const auto threshold = static_cast<std::int32_t>((upper + lower) * 32768.0F);
                if (threshold == 0 || draw() >= threshold) {
                    continue;
                }

                float localX = (next() * 2.0F - 1.0F) * half;
                localX += x;
                localX -= block[0];
                float localY = (next() * 2.0F - 1.0F) * half;
                localY += y;
                localY -= block[1];
                localX = DecodeBinary16(EncodeBinary16(localX));
                localY = DecodeBinary16(EncodeBinary16(localY));
                const auto surface = ComposePrimaryLandscapeSurface(
                    land, heights, input.cell, { block[0] + localX, localY + block[1] });
                if (!surface) {
                    continue;
                }
                const auto& ground = surface.value;
                const auto& normal = ground.faceNormal;
                if (!EvaluateGrassRuntimeHeightConstraint(static_cast<GrassRuntimeHeightMode>(
                        std::min(input.waterState, 6u)), ground.height, input.waterLevel, input.waterDistance) ||
                    !(normal[2] >= steepest) || normal[2] > flattest) {
                    continue;
                }

                const float light = Lighting(ground.color, input.colorRange, next());
                const auto turn = Orientation(next() * 2.0F - 1.0F, normal, input.fitsToSlope);
                const float size = (next() * 2.0F - 1.0F) * input.heightRange;
                if (keep && !keep({ block[0] + localX, localY + block[1], ground.height }, normal)) {
                    continue;
                }
                for (const float value : { localX, localY, ground.height, light,
                         turn[0][0], turn[1][0], turn[2][0], turn[1][2], turn[0][1], turn[1][1],
                         turn[2][1], turn[2][2], turn[0][2], size }) {
                    output.push_back(EncodeBinary16(value));
                }
                output.insert(output.end(), 2, 0);
            }
        }
    }
}
