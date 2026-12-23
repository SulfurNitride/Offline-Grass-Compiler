// The compiler writes the shapes, the plugin's own code reads and uses them.
#include "ogc/fallout4/Settlement.h"

#include "../../plugin/src/Settlement.h"

#include <iostream>
#include <numbers>

using namespace ogc;

namespace
{
    int failures = 0;

    void Check(bool good, const char* what)
    {
        if (!good) {
            std::cerr << "FAILED: " << what << "\n";
            ++failures;
        }
    }

    // A box as one hull.
    void AddBox(NgioModelCollision& model, std::array<float, 3> low, std::array<float, 3> high, std::uint8_t layer)
    {
        NgioConvexPiece piece;
        piece.firstPoint = std::uint32_t(model.points.size());
        piece.pointCount = 8;
        piece.layer = layer;
        piece.bounds = { low, high };
        for (int i = 0; i < 8; ++i) {
            model.points.push_back({ i & 1 ? high[0] : low[0], i & 2 ? high[1] : low[1], i & 4 ? high[2] : low[2] });
        }
        model.pieces.push_back(piece);
    }
}

int main()
{
    // A shed: a floor in one half, a roof over both, and stairs the game has for feet only.
    NgioModelCollision shed;
    AddBox(shed, { 0, -64, 0 }, { 128, 64, 16 }, 1);
    AddBox(shed, { -128, -64, 192 }, { 128, 64, 208 }, 4);
    AddBox(shed, { -128, 100, 0 }, { 128, 164, 16 }, 31);
    auto shape = fallout4::BuildItemShape(shed);
    shape.formId = 0x1234;
    Check(shape.Touches(4, 0, 0) && !shape.Touches(-4, 0, 0), "the floor is in one half");
    Check(shape.Touches(-4, 0, 12) && !shape.Touches(-4, 0, 8), "the roof is over both");
    Check(!shape.Touches(0, 8, 0), "a ramp for feet does not count");
    Check(fallout4::BuildItemShape({}).blocks.empty(), "nothing has no shape");

    GrassObjectBounds bounds;
    bounds.minimum = { -20, -10, -5 };
    bounds.maximum = { 12, 10, 40 };
    const auto bytes = fallout4::EncodeSettlement({ { 0x77, bounds } }, { shape });
    const auto* data = reinterpret_cast<const std::uint8_t*>(bytes.data());
    const auto shapes = settlement::Read({ data, bytes.size() });
    Check(shapes && shapes->items.size() == 1 && shapes->plants.size() == 1, "it reads back");
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        Check(!settlement::Read({ data, size }), "a cut file is refused");
    }
    if (!shapes) {
        return 1;
    }
    const auto plant = shapes->plants.at(0x77);
    Check(plant.height == 40 && plant.halfWidth == 20, "the size of the plant");

    settlement::Item item;
    item.shape = &shapes->items.at(0x1234);
    item.position = { 1000, 2000, 300 };
    const auto hides = [&](float x, float y, float z) { return settlement::Placed(item).Hides({ x, y, z }, plant); };
    Check(hides(1064, 2000, 295), "grass in the floor");
    Check(!hides(936, 2000, 295), "none under the open roof");
    Check(hides(1064, 2000, 200), "grass under a floor too low to stand below");
    Check(!hides(1064, 2000, 150), "none far below the floor");
    Check(!hides(1140, 2000, 200), "none beside a raised floor");
    Check(hides(936, 2000, 460), "a hill that reaches the roof");
    Check(!hides(1064, 2090, 295) && hides(1064, 2070, 295), "leaves count for half their length");
    item.angles[2] = std::numbers::pi_v<float> / 2;  // +X turns to -Y
    Check(hides(1000, 1936, 295) && !hides(1000, 2064, 295), "turned as the game does");
    item.angles[2] = 0;
    item.scale = 2;
    Check(hides(1200, 2000, 295), "twice as large");
    return failures != 0;
}
