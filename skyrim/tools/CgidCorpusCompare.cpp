// Compare a reference CGID corpus (for example engine-written caches) with a
// candidate corpus (for example this compiler's output), leaf by leaf.
//
// Classes, per leaf name present on either side:
//   identical          byte-for-byte equal
//   aux-only           equal after decoding except patch instanceAux fields
//                      (the engine leaves the factor behind them uninitialised;
//                      see docs/research/cgid-format.md)
//   different          decoded documents differ elsewhere; the first divergence
//                      is reported
//   undecodable        one side fails strict decoding
//   reference-only / candidate-only
//
// Usage: offline_cgid_corpus_compare REFERENCE_DIR CANDIDATE_DIR [--details]
// Writes one NDJSON line per non-identical leaf (all leaves with --details)
// and a final summary line. Exit status 0 when every shared leaf is identical
// or aux-only and no leaf is missing on either side, 1 otherwise, 2 on usage
// or I/O errors.

#include "ogc/cgid/Cgid.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    namespace fs = std::filesystem;

    std::optional<std::vector<std::byte>> ReadAll(const fs::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            return std::nullopt;
        }
        std::vector<char> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<std::byte> bytes(raw.size());
        std::transform(raw.begin(), raw.end(), bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
        return bytes;
    }

    std::map<std::string, fs::path> ListLeaves(const fs::path& root)
    {
        std::map<std::string, fs::path> leaves;
        for (const auto& entry : fs::directory_iterator(root)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            auto name = entry.path().filename().string();
            if (name.size() > 5 && name.ends_with(".cgid")) {
                leaves.emplace(std::move(name), entry.path());
            }
        }
        return leaves;
    }

    std::string Json(const std::string& text)
    {
        std::string out = "\"";
        for (const char c : text) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                    out += buffer;
                } else {
                    out += c;
                }
            }
        }
        return out + "\"";
    }

    std::uint32_t FloatBits(float value)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }

    struct Divergence
    {
        std::string where;
        std::string reference;
        std::string candidate;
    };

    std::size_t CountInstances(const ogc::CgidFile& file)
    {
        std::size_t total = 0;
        for (const auto& type : file.grassTypes) {
            for (const auto& patch : type.patches) {
                total += patch.InstanceCount();
            }
        }
        return total;
    }

    // Returns the first divergence outside instanceAux, and counts aux differences.
    std::optional<Divergence> CompareDocuments(const ogc::CgidFile& ref, const ogc::CgidFile& cand, std::size_t& auxDifferences)
    {
        auto str = [](auto value) { return std::to_string(value); };
        if (ref.grassTypes.size() != cand.grassTypes.size()) {
            return Divergence{ "type_count", str(ref.grassTypes.size()), str(cand.grassTypes.size()) };
        }
        for (std::size_t t = 0; t < ref.grassTypes.size(); ++t) {
            const auto& a = ref.grassTypes[t];
            const auto& b = cand.grassTypes[t];
            const auto at = "type[" + str(t) + "]";
            if (a.modelPath != b.modelPath) {
                return Divergence{ at + ".model", a.modelPath, b.modelPath };
            }
            if (FloatBits(a.wavePeriod) != FloatBits(b.wavePeriod)) {
                return Divergence{ at + ".wave_period", str(a.wavePeriod), str(b.wavePeriod) };
            }
            if (a.runtimeFormId != b.runtimeFormId) {
                return Divergence{ at + ".form_id", str(a.runtimeFormId), str(b.runtimeFormId) };
            }
            if (a.uniformScale != b.uniformScale || a.fitToSlope != b.fitToSlope || a.vertexLighting != b.vertexLighting) {
                return Divergence{ at + ".flags", str(a.uniformScale) + str(a.fitToSlope) + str(a.vertexLighting),
                    str(b.uniformScale) + str(b.fitToSlope) + str(b.vertexLighting) };
            }
            if (a.patches.size() != b.patches.size()) {
                return Divergence{ at + ".patch_count", str(a.patches.size()), str(b.patches.size()) };
            }
            for (std::size_t p = 0; p < a.patches.size(); ++p) {
                const auto& pa = a.patches[p];
                const auto& pb = b.patches[p];
                const auto ap = at + ".patch[" + str(p) + "]";
                for (int i = 0; i < 3; ++i) {
                    if (FloatBits(pa.center[i]) != FloatBits(pb.center[i])) {
                        return Divergence{ ap + ".center[" + str(i) + "]", str(pa.center[i]), str(pb.center[i]) };
                    }
                    if (FloatBits(pa.halfExtent[i]) != FloatBits(pb.halfExtent[i])) {
                        return Divergence{ ap + ".half_extent[" + str(i) + "]", str(pa.halfExtent[i]), str(pb.halfExtent[i]) };
                    }
                }
                if (pa.halfwordStride != pb.halfwordStride) {
                    return Divergence{ ap + ".stride", str(pa.halfwordStride), str(pb.halfwordStride) };
                }
                if (pa.packedWords.size() != pb.packedWords.size()) {
                    return Divergence{ ap + ".instance_count", str(pa.InstanceCount()), str(pb.InstanceCount()) };
                }
                for (std::size_t w = 0; w < pa.packedWords.size(); ++w) {
                    if (pa.packedWords[w] != pb.packedWords[w]) {
                        const auto stride = std::max<std::size_t>(pa.halfwordStride, 1);
                        return Divergence{ ap + ".instance[" + str(w / stride) + "].word[" + str(w % stride) + "]",
                            str(pa.packedWords[w]), str(pb.packedWords[w]) };
                    }
                }
                if (pa.instanceAux != pb.instanceAux) {
                    ++auxDifferences;
                }
            }
        }
        return std::nullopt;
    }
}

int main(int argc, char** argv)
{
    if (argc < 3 || argc > 4 || (argc == 4 && std::string(argv[3]) != "--details")) {
        std::cerr << "usage: offline_cgid_corpus_compare REFERENCE_DIR CANDIDATE_DIR [--details]\n";
        return 2;
    }
    const bool details = argc == 4;
    std::map<std::string, fs::path> reference;
    std::map<std::string, fs::path> candidate;
    try {
        reference = ListLeaves(argv[1]);
        candidate = ListLeaves(argv[2]);
    } catch (const std::exception& error) {
        std::cerr << "could not list directories: " << error.what() << '\n';
        return 2;
    }

    std::set<std::string> names;
    for (const auto& [name, path] : reference) names.insert(name);
    for (const auto& [name, path] : candidate) names.insert(name);

    std::map<std::string, std::size_t> counts;
    std::size_t auxFieldDifferences = 0;
    std::size_t referenceEmpty = 0;
    for (const auto& name : names) {
        const auto r = reference.find(name);
        const auto c = candidate.find(name);
        std::ostringstream line;
        line << "{\"leaf\":" << Json(name);
        std::string cls;
        if (r == reference.end() || c == candidate.end()) {
            cls = r == reference.end() ? "candidate-only" : "reference-only";
            const auto& path = r == reference.end() ? c->second : r->second;
            line << ",\"bytes\":" << fs::file_size(path);
        } else {
            const auto a = ReadAll(r->second);
            const auto b = ReadAll(c->second);
            if (!a || !b) {
                std::cerr << "could not read " << name << '\n';
                return 2;
            }
            if (a->size() == 4) {
                ++referenceEmpty;
            }
            line << ",\"reference_bytes\":" << a->size() << ",\"candidate_bytes\":" << b->size();
            if (*a == *b) {
                cls = "identical";
            } else {
                const auto da = ogc::DecodeCgid(*a);
                const auto db = ogc::DecodeCgid(*b);
                if (!da || !db) {
                    cls = "undecodable";
                    line << ",\"reference_error\":" << Json(da.error) << ",\"candidate_error\":" << Json(db.error);
                } else {
                    std::size_t aux = 0;
                    const auto divergence = CompareDocuments(da.value, db.value, aux);
                    line << ",\"reference_instances\":" << CountInstances(da.value)
                         << ",\"candidate_instances\":" << CountInstances(db.value);
                    if (divergence) {
                        cls = "different";
                        line << ",\"first_divergence\":" << Json(divergence->where)
                             << ",\"reference_value\":" << Json(divergence->reference)
                             << ",\"candidate_value\":" << Json(divergence->candidate);
                    } else if (aux > 0) {
                        cls = "aux-only";
                        auxFieldDifferences += aux;
                        line << ",\"aux_fields\":" << aux;
                    } else {
                        // Decoded equal but bytes differ: should not happen with a
                        // lossless codec; report it rather than hide it.
                        cls = "different";
                        line << ",\"first_divergence\":\"encoding\"";
                    }
                }
            }
        }
        ++counts[cls];
        line << ",\"class\":" << Json(cls) << "}";
        if (details || cls != "identical") {
            std::cout << line.str() << '\n';
        }
    }

    std::cout << "{\"summary\":true,\"leaves\":" << names.size()
              << ",\"reference_leaves\":" << reference.size()
              << ",\"candidate_leaves\":" << candidate.size()
              << ",\"reference_empty_documents\":" << referenceEmpty
              << ",\"aux_field_differences\":" << auxFieldDifferences;
    for (const auto& cls : { "identical", "aux-only", "different", "undecodable", "reference-only", "candidate-only" }) {
        std::cout << ",\"" << cls << "\":" << counts[cls];
    }
    std::cout << "}\n";
    const bool clean = counts["different"] == 0 && counts["undecodable"] == 0 &&
        counts["reference-only"] == 0 && counts["candidate-only"] == 0;
    return clean ? 0 : 1;
}
