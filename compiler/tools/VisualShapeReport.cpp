// Research: what the visual-mesh decoder (ExtractNgioVisualSolids) reads
// from NIF files, one TSV line per shape, in the columns of
// research/tools/nifly-shape-report plus the verdict:
//   file block block-type shader-block shader-type flags1 flags2 has-alpha
//   alpha-flags alpha-threshold vertices triangles min-x min-y min-z
//   max-x max-y max-z verdict
// verdict is "solid" or why the shape is left out.

#include "ogc/collision/NgioCollisionWorld.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <fstream>
#include <iterator>
#include <vector>

int main(int argc, char** argv)
{
    for (int a = 1; a < argc; ++a) {
        std::ifstream in(argv[a], std::ios::binary);
        const std::vector<char> raw{ std::istreambuf_iterator<char>(in), {} };
        const std::span<const std::byte> bytes(
            reinterpret_cast<const std::byte*>(raw.data()), raw.size());
        const auto extract = ogc::ExtractNgioVisualSolids(bytes);
        if (!extract.model.error.empty()) {
            std::printf("%s\t-1\tload-failed\t%s\n", argv[a], extract.model.error.c_str());
            continue;
        }
        for (const auto& shape : extract.shapes) {
            std::printf("%s\t%u\t%s\t%s\t%u\t%08X\t%08X\t%d\t%04X\t%u\t%u\t%u"
                "\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%s\n",
                argv[a], shape.block, shape.type.c_str(), shape.shader.c_str(), shape.shaderType,
                shape.flags1, shape.flags2, shape.hasAlpha ? 1 : 0, shape.alphaFlags,
                static_cast<unsigned>(shape.alphaThreshold), shape.vertices, shape.triangles,
                shape.minimum[0], shape.minimum[1], shape.minimum[2],
                shape.maximum[0], shape.maximum[1], shape.maximum[2],
                shape.skipped.empty() ? "solid" : shape.skipped.c_str());
        }
        if (!extract.model.pieces.empty()) {
            std::printf("%s\t-2\tvolume\t%.1f\t%zu\t%.3f\t%s\n", argv[a], extract.volume,
                extract.model.pieces.size(), extract.pairedEdges, extract.closed ? "closed" : "open");
        }
        for (const auto& [type, count] : extract.model.unsupported) {
            std::printf("%s\t-1\tunsupported\t%s\t%u\n", argv[a], type.c_str(), count);
        }
    }
    return 0;
}
