#include "ogc/fallout4/Placement.h"

#include "ogc/grass/Half.h"

#include <bit>
#include <cstdio>

using namespace ogc;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }

    std::vector<std::uint16_t> Place(const fallout4::PatchInput& input, std::int32_t draw)
    {
        LandscapeRecord land;
        land.normals.emplace();
        for (std::size_t i = 2; i < land.normals->size(); i += 3) {
            (*land.normals)[i] = 127;
        }
        std::array<float, kLandscapeVertexCount> heights;
        heights.fill(100.0F);
        std::vector<std::uint16_t> output;
        fallout4::PlacePatch(input, land, heights, fallout4::BuildRandomTable(), BuildGrassSlopeTable(),
            [&] { return draw; }, output);
        return output;
    }
}

int main()
{
    // Bits read from the running game (1.11.240, 0x339EC10).
    const auto table = fallout4::BuildRandomTable();
    Check(std::bit_cast<std::uint32_t>(table[0]) == 0x3ED5835Cu, "first entry of the table");
    Check(std::bit_cast<std::uint32_t>(table[511]) == 0x3E5684C0u, "last entry of the table");

    fallout4::PatchInput input;
    input.cell = { 3, -2 };
    input.corner = { 3 * 4096.0F, -2 * 4096.0F };
    input.counter = static_cast<std::uint32_t>(-6);
    input.positionRange = 32.0F;
    input.maximumSlope = 90;
    input.waterState = 6;
    input.density.fill(0.5F);
    const auto all = Place(input, 0);
    Check(all.size() == 8 * 8 * 16, "a draw of 0 places every plant");
    Check(Place(input, 16384).empty(), "a draw at the threshold places none");
    Check(DecodeBinary16(all[2]) == 100.0F, "plants stand on the ground");
    Check(all[14] == 0 && all[15] == 0, "the last two words are 0");
    input.waterState = 0;  // above only, at least 50 over water at 200
    input.waterLevel = 200.0F;
    input.waterDistance = 50.0F;
    Check(Place(input, 0).empty(), "the water rule removes plants");
    return failures == 0 ? 0 : 1;
}
