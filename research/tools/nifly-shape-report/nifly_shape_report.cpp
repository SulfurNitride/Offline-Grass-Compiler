// Research oracle for the Improved mode's visual meshes (ADR 0125, #7):
// per shape, what nifly (https://github.com/ousnius/nifly, pinned 965a1da,
// GPL-3.0, the build the Radium project uses) reads from a NIF. The
// compiler's own decoder prints the same fields (offline_visual_shape_report)
// so the two can be diffed. Not part of the product.
//
// Build against a nifly build (headers and libnifly.a):
//   g++ -std=c++20 -O2 -I$NIFLY/include/nifly nifly_shape_report.cpp \
//       $NIFLY/lib/libnifly.a -o nifly_shape_report
//
// Usage: nifly_shape_report FILE.nif...  -> one TSV line per shape:
//   file block-index block-type shader-block shader-type flags1 flags2
//   has-alpha alpha-flags alpha-threshold vertices triangles
//   min-x min-y min-z max-x max-y max-z
// Coordinates are triangle vertices after every node transform below the
// root (the root's own transform is replaced by the reference's in game).

#include "NifFile.hpp"
#include "Shaders.hpp"

#include <cfloat>
#include <cstdio>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    for (int a = 1; a < argc; ++a) {
        nifly::NifFile nif;
        if (nif.Load(std::string(argv[a])) != 0 || !nif.IsValid()) {
            std::printf("%s\t-1\tload-failed\n", argv[a]);
            continue;
        }
        auto* root = nif.GetRootNode();
        for (auto* shape : nif.GetShapes()) {
            if (!shape) {
                continue;
            }
            std::string shaderBlock = "-";
            std::uint32_t shaderType = 0;
            std::uint32_t flags1 = 0;
            std::uint32_t flags2 = 0;
            if (auto* shader = nif.GetShader(shape)) {
                shaderBlock = shader->GetBlockName();
                shaderType = shader->GetShaderType();
                if (auto* bs = dynamic_cast<nifly::BSShaderProperty*>(shader)) {
                    flags1 = bs->shaderFlags1;
                    flags2 = bs->shaderFlags2;
                }
            }
            const auto* alpha = nif.GetAlphaProperty(shape);
            // Shape to root: compose each parent's transform, stopping below
            // the root node.
            nifly::MatTransform global = shape->GetTransformToParent();
            for (auto* parent = nif.GetParentNode(shape); parent && parent != root;
                 parent = nif.GetParentNode(parent)) {
                global = parent->GetTransformToParent().ComposeTransforms(global);
            }
            std::vector<nifly::Vector3> verts;
            nif.GetVertsForShape(shape, verts);
            std::vector<nifly::Triangle> tris;
            shape->GetTriangles(tris);
            float lo[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
            float hi[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
            for (const auto& t : tris) {
                for (const auto i : { t.p1, t.p2, t.p3 }) {
                    if (i >= verts.size()) {
                        continue;
                    }
                    const auto v = global.ApplyTransform(verts[i]);
                    const float c[3] = { v.x, v.y, v.z };
                    for (int k = 0; k < 3; ++k) {
                        lo[k] = c[k] < lo[k] ? c[k] : lo[k];
                        hi[k] = c[k] > hi[k] ? c[k] : hi[k];
                    }
                }
            }
            std::printf("%s\t%d\t%s\t%s\t%u\t%08X\t%08X\t%d\t%04X\t%u\t%zu\t%zu"
                "\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n",
                argv[a], static_cast<int>(nif.GetBlockID(shape)), shape->GetBlockName(), shaderBlock.c_str(), shaderType,
                flags1, flags2, alpha ? 1 : 0, alpha ? alpha->flags : 0,
                alpha ? static_cast<unsigned>(alpha->threshold) : 0u, verts.size(), tris.size(),
                lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
        }
    }
    return 0;
}
