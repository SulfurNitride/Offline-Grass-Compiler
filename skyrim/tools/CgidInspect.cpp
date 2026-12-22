#include "ogc/cgid/Cgid.h"
#include "ogc/grass/PackedInstance.h"

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    std::string JsonString(std::string_view value)
    {
        std::ostringstream output;
        output << '"';
        for (const unsigned char byte : value) {
            if (byte == '"' || byte == '\\') {
                output << '\\' << static_cast<char>(byte);
            } else if (byte >= 0x20u) {
                output << static_cast<char>(byte);
            } else {
                output << "\\u" << std::hex << std::setw(4)
                       << std::setfill('0') << static_cast<unsigned>(byte)
                       << std::dec;
            }
        }
        output << '"';
        return output.str();
    }

    bool ReadFile(const std::filesystem::path& path, std::vector<std::byte>& bytes)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) {
            return false;
        }
        const auto size = stream.tellg();
        if (size < 0) {
            return false;
        }
        bytes.resize(static_cast<std::size_t>(size));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        return static_cast<bool>(stream) || bytes.empty();
    }

    std::string Hex64(std::uint64_t value)
    {
        std::ostringstream output;
        output << std::hex << std::setw(16) << std::setfill('0') << value;
        return output.str();
    }
}

int main(int argc, char** argv)
{
    // --instances prints each instance's decoded block coordinates.
    bool listInstances = false;
    if (argc == 3 && std::string_view(argv[1]) == "--instances") {
        listInstances = true;
        ++argv;
        --argc;
    }
    if (argc != 2) {
        std::cerr << "usage: offline_cgid_inspect [--instances] <cache.cgid>\n";
        return EXIT_FAILURE;
    }
    std::vector<std::byte> bytes;
    if (!ReadFile(argv[1], bytes)) {
        std::cerr << "could not read " << argv[1] << '\n';
        return EXIT_FAILURE;
    }
    const auto decoded = ogc::DecodeCgid(bytes);
    if (!decoded) {
        std::cerr << "CGID decode failed at byte " << decoded.errorOffset
                  << ": " << decoded.error << '\n';
        return EXIT_FAILURE;
    }
    std::size_t patches = 0;
    std::size_t instances = 0;
    for (std::size_t index = 0;
         index < decoded.value.grassTypes.size();
         ++index) {
        const auto& type = decoded.value.grassTypes[index];
        std::size_t typeInstances = 0;
        auto packedDigest = ogc::kPackedWordsFnv1a64Offset;
        for (std::size_t patchIndex = 0;
             patchIndex < type.patches.size();
             ++patchIndex) {
            const auto& patch = type.patches[patchIndex];
            typeInstances += patch.InstanceCount();
            if (listInstances && patch.halfwordStride >= ogc::kPackedInstanceWordCount) {
                for (std::size_t item = 0; item < patch.InstanceCount(); ++item) {
                    ogc::PackedInstance packed{};
                    for (std::size_t word = 0;
                         word < ogc::kPackedInstanceWordCount;
                         ++word) {
                        packed.words[word] =
                            patch.packedWords[item * patch.halfwordStride + word];
                    }
                    const auto decodedInstance = ogc::DecodeInstance(packed);
                    std::cout << "{\"event\":\"instance\",\"type\":" << index
                              << ",\"patch\":" << patchIndex
                              << ",\"item\":" << item << ",\"block\":["
                              << std::setprecision(9)
                              << decodedInstance.blockCoordinates[0] << ','
                              << decodedInstance.blockCoordinates[1] << ','
                              << decodedInstance.blockCoordinates[2] << "],\"orientation\":[";
                    for (std::size_t k = 0; k < 9; ++k) {
                        std::cout << (k ? "," : "") << decodedInstance.orientation[k];
                    }
                    std::cout << "],\"lighting\":" << decodedInstance.lighting
                              << ",\"height\":" << decodedInstance.heightVariation << "}\n";
                }
            }
            packedDigest = ogc::UpdatePackedWordsFnv1a64(
                packedDigest,
                patch.packedWords);
        }
        patches += type.patches.size();
        instances += typeInstances;
        std::cout << "{\"event\":\"grass_type\",\"index\":" << index
                  << ",\"model\":" << JsonString(type.modelPath)
                  << ",\"runtime_form_id\":" << type.runtimeFormId
                  << ",\"wave_period\":" << type.wavePeriod
                  << ",\"uniform_scale\":"
                  << static_cast<unsigned>(type.uniformScale)
                  << ",\"fit_to_slope\":"
                  << static_cast<unsigned>(type.fitToSlope)
                  << ",\"vertex_lighting\":"
                  << static_cast<unsigned>(type.vertexLighting)
                  << ",\"patches\":" << type.patches.size()
                  << ",\"instances\":" << typeInstances
                  << ",\"packed_fnv1a64\":"
                  << JsonString(Hex64(packedDigest)) << "}\n";
    }
    const auto measured = ogc::MeasureCgid(decoded.value);
    const auto encoded = ogc::EncodeCgid(decoded.value);
    const bool exactBytes = measured && measured.value == bytes.size() &&
        encoded && encoded.value == bytes;
    std::cout << "{\"event\":\"complete\",\"file\":"
              << JsonString(argv[1]) << ",\"bytes\":" << bytes.size()
              << ",\"grass_types\":" << decoded.value.grassTypes.size()
              << ",\"patches\":" << patches
              << ",\"instances\":" << instances
              << ",\"measured_bytes\":"
              << (measured ? std::to_string(measured.value) : "null")
              << ",\"roundtrip_bytes_exact\":"
              << (exactBytes ? "true" : "false") << "}\n";
    return exactBytes ? EXIT_SUCCESS : EXIT_FAILURE;
}
