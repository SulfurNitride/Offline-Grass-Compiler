#include "ogc/assets/AssetProvider.h"
#include "ogc/grass/BaseLandCompiler.h"
#include "ogc/cgid/Cgid.h"
#include "ogc/cgid/CgidFile.h"
#include "ogc/grass/Half.h"
#include "ogc/records/GrassRecords.h"
#include "ogc/grass/GrassRandom.h"
#include "ogc/grass/GrassPlacement.h"
#include "ogc/cgid/GrassCacheFilename.h"
#include "ogc/grass/LandscapeGrass.h"
#include "ogc/records/LandscapeRecords.h"
#include "ogc/grass/LandscapeSurface.h"
#include "ogc/records/LoadOrder.h"
#include "ogc/cgid/LogicalCgidAssembler.h"
#include "ogc/collision/NgioTaskSchedule.h"
#include "ogc/grass/PackedInstance.h"
#include "ogc/records/PlacedReferenceRecords.h"
#include "ogc/records/PluginScanner.h"
#include "ogc/records/RecordReader.h"
#include "ogc/records/WorldspaceRecords.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <zlib.h>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    ogc::CgidFile BuildSyntheticCgid()
    {
        ogc::CgidFile source;
        ogc::CgidGrassType type;
        type.modelPath = "Landscape\\Grass\\Example.nif";
        type.wavePeriod = 60.0F;
        type.runtimeFormId = 0x00048749u;
        type.uniformScale = 1;
        type.fitToSlope = 1;
        type.vertexLighting = 0;
        ogc::CgidPatch patch;
        patch.center = { 100.0F, -200.0F, 300.0F };
        patch.halfExtent = { 10.0F, 20.0F, 30.0F };
        patch.instanceAux = 0x1FC81E30u;
        patch.halfwordStride = 16;
        patch.packedWords.resize(32);
        for (std::size_t index = 0; index < patch.packedWords.size(); ++index) {
            patch.packedWords[index] = static_cast<std::uint16_t>(index * 17u);
        }
        type.patches.push_back(std::move(patch));
        source.grassTypes.push_back(std::move(type));
        return source;
    }

    std::vector<std::byte> ReadTestFile(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        Require(static_cast<bool>(stream), "open delivered CGID for test");
        const auto end = stream.tellg();
        Require(end >= 0, "measure delivered CGID for test");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(
            static_cast<bool>(stream) || bytes.empty(),
            "read delivered CGID for test");
        return bytes;
    }

    void WriteTestBytes(
        const std::filesystem::path& path,
        std::span<const std::byte> bytes)
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        Require(!error, "create test asset directory");
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        Require(static_cast<bool>(stream), "open test asset for write");
        if (!bytes.empty()) {
            stream.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
        }
        Require(static_cast<bool>(stream), "write test asset bytes");
    }

    class TestDirectory
    {
    public:
        TestDirectory()
        {
            const auto root = std::filesystem::temp_directory_path();
            for (std::uint64_t attempt = 0; attempt < 128; ++attempt) {
                path_ = root /
                    ("offline-grass-cgid-delivery-" +
                     std::to_string(attempt) + "-" +
                     std::to_string(reinterpret_cast<std::uintptr_t>(this)));
                std::error_code error;
                if (std::filesystem::create_directory(path_, error)) {
                    return;
                }
            }
            Require(false, "create unique CGID delivery test directory");
        }

        TestDirectory(const TestDirectory&) = delete;
        TestDirectory& operator=(const TestDirectory&) = delete;

        ~TestDirectory()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }

        [[nodiscard]] const std::filesystem::path& Path() const noexcept
        {
            return path_;
        }

    private:
        std::filesystem::path path_;
    };

    std::size_t CountDeliveryTemporaryFiles(
        const std::filesystem::path& directory)
    {
        std::size_t count = 0;
        for (const auto& entry : std::filesystem::directory_iterator(directory)) {
            if (entry.path().filename().string().find(".ogc-tmp-") !=
                std::string::npos) {
                ++count;
            }
        }
        return count;
    }

    void TestSpecialValues()
    {
        Require(ogc::EncodeBinary16(0.0F) == 0x0000, "+0 encoding");
        Require(ogc::EncodeBinary16(-0.0F) == 0x8000, "-0 encoding");
        Require(ogc::EncodeBinary16(1.0F) == 0x3C00, "+1 encoding");
        Require(ogc::EncodeBinary16(-1.0F) == 0xBC00, "-1 encoding");
        Require(
            ogc::EncodeBinary16(std::numeric_limits<float>::infinity()) ==
                0x7C00,
            "+infinity encoding");
        Require(
            ogc::EncodeBinary16(-std::numeric_limits<float>::infinity()) ==
                0xFC00,
            "-infinity encoding");
        Require(
            ogc::EncodeBinary16(std::numeric_limits<float>::quiet_NaN()) ==
                0x7FFF,
            "Skyrim-compatible NaN encoding");
        Require(ogc::DecodeBinary16(0x3C00) == 1.0F, "+1 decoding");
        Require(ogc::DecodeBinary16(0xBC00) == -1.0F, "-1 decoding");
        constexpr std::array<std::uint16_t, 2> digestWords{
            0x1234u,
            0xABCDu,
        };
        const auto digest = ogc::UpdatePackedWordsFnv1a64(
            ogc::kPackedWordsFnv1a64Offset,
            digestWords);
        Require(
            digest == 0x462038D925B18C13ull,
            "packed-word digest has defined little-endian byte order");
        auto chunkedDigest = ogc::UpdatePackedWordsFnv1a64(
            ogc::kPackedWordsFnv1a64Offset,
            std::span(digestWords).first(1));
        chunkedDigest = ogc::UpdatePackedWordsFnv1a64(
            chunkedDigest,
            std::span(digestWords).last(1));
        Require(
            chunkedDigest == digest,
            "packed-word digest composes across ordered batches");
    }

    void TestCapturedRecord()
    {
        constexpr ogc::PackedInstance captured{
            { 0x701C, 0xEFD5, 0x65B3, 0x3B4F,
              0x3032, 0x3BED, 0xA912, 0x285C,
              0xBBEC, 0x303F, 0x2912, 0x3BFD,
              0x29B2, 0x30E5, 0x0000, 0x0000 }
        };
        const auto decoded = ogc::DecodeInstance(captured);

        Require(decoded.blockCoordinates[0] == 8416.0F, "coordinate X");
        Require(decoded.blockCoordinates[1] == -8020.0F, "coordinate Y");
        Require(decoded.blockCoordinates[2] == 1459.0F, "coordinate Z");
        Require(decoded.lighting == 0.91357421875F, "lighting scalar");
        Require(decoded.orientation[0] == 0.131103515625F, "orientation[0]");
        Require(decoded.orientation[8] == 0.04449462890625F, "orientation[8]");
        Require(decoded.heightVariation == 0.1529541015625F, "height variation");
        Require(decoded.reserved == std::array<std::uint16_t, 2>{ 0, 0 }, "reserved words");
        Require(ogc::EncodeInstance(decoded).words == captured.words, "record round trip");
    }

    void TestCgidCodec()
    {
        Require(
            ogc::ComputeCgidInstanceAux(0x029D029Cu, 404u) == 0x1FC81E30u,
            "captured CGID instance auxiliary product");
        Require(
            ogc::ComputeCgidInstanceAux(0xFFFFFFFFu, 2u) == 0xFFFFFFFEu,
            "CGID instance auxiliary wraps in 32 bits");
        const auto source = BuildSyntheticCgid();
        const auto& type = source.grassTypes.front();
        const auto& patch = type.patches.front();

        const auto encoded = ogc::EncodeCgid(source);
        Require(static_cast<bool>(encoded), "synthetic CGID encode");
        const auto measured = ogc::MeasureCgid(source);
        Require(
            static_cast<bool>(measured) && measured.value == encoded.value.size(),
            "CGID exact encoded-size measurement");
        const auto decoded = ogc::DecodeCgid(encoded.value);
        Require(static_cast<bool>(decoded), "synthetic CGID decode");
        Require(decoded.value.grassTypes.size() == 1, "CGID type count");
        const auto& decodedType = decoded.value.grassTypes.front();
        Require(decodedType.modelPath == type.modelPath, "CGID model path");
        Require(
            decodedType.runtimeFormId == type.runtimeFormId,
            "CGID runtime FormID");
        Require(decodedType.patches.size() == 1, "CGID patch count");
        Require(
            decodedType.patches.front().InstanceCount() == 2,
            "CGID instance count and halfword stride");
        Require(
            decodedType.patches.front().packedWords == patch.packedWords,
            "CGID packed instance words");
        const auto reencoded = ogc::EncodeCgid(decoded.value);
        Require(
            static_cast<bool>(reencoded) && reencoded.value == encoded.value,
            "CGID byte-exact semantic round trip");

        auto trailing = encoded.value;
        trailing.push_back(std::byte{ 0 });
        Require(!ogc::DecodeCgid(trailing), "CGID trailing byte rejected");
        auto truncated = encoded.value;
        truncated.pop_back();
        Require(!ogc::DecodeCgid(truncated), "truncated CGID rejected");

        ogc::CgidFile malformed = source;
        malformed.grassTypes.front().patches.front().halfwordStride = 15;
        Require(
            !ogc::EncodeCgid(malformed),
            "indivisible CGID packed-word count rejected");
    }

    void TestCgidPatchBatching()
    {
        const auto rockCapacity = ogc::ComputeCgidGroupCapacity(54, 47);
        Require(
            rockCapacity && rockCapacity.value == 404,
            "RockGrass mesh-derived CGID group capacity");
        const auto vertexLimited = ogc::ComputeCgidGroupCapacity(1, 100);
        Require(
            vertexLimited && vertexLimited.value == 655,
            "CGID group capacity selects the smaller index limit");
        Require(
            !ogc::ComputeCgidGroupCapacity(0, 47),
            "zero-triangle CGID group capacity rejected");
        Require(
            !ogc::ComputeCgidGroupCapacity(54, 0),
            "zero-vertex CGID group capacity rejected");

        constexpr std::uint32_t stride = 16;
        const std::array<std::array<float, 3>, 5> coordinates{
            std::array{ 1.0F, 2.0F, 3.0F },
            std::array{ 5.0F, -2.0F, 7.0F },
            std::array{ 10.0F, 20.0F, -5.0F },
            std::array{ 14.0F, 24.0F, 3.0F },
            std::array{ -8.0F, 6.0F, 12.0F },
        };
        std::vector<std::uint16_t> packedWords(
            coordinates.size() * stride);
        for (std::size_t index = 0; index < coordinates.size(); ++index) {
            packedWords[index * stride] =
                ogc::EncodeBinary16(coordinates[index][0]);
            packedWords[index * stride + 1u] =
                ogc::EncodeBinary16(coordinates[index][1]);
            packedWords[index * stride + 2u] =
                ogc::EncodeBinary16(coordinates[index][2]);
            packedWords[index * stride + 3u] =
                static_cast<std::uint16_t>(0x100u + index);
        }
        const auto patches = ogc::BuildCgidPatchesForFlushedBatch(
            packedWords,
            stride,
            2,
            { 1000.0F, -2000.0F },
            7);
        Require(patches && patches.value.size() == 3, "CGID batch split count");
        Require(
            patches.value[0].InstanceCount() == 2 &&
                patches.value[1].InstanceCount() == 2 &&
                patches.value[2].InstanceCount() == 1,
            "CGID batch split preserves sequential chunk sizes");
        Require(
            patches.value[0].center ==
                std::array{ 1003.0F, -2000.0F, 5.0F },
            "CGID first group center restores block origin");
        Require(
            patches.value[0].halfExtent ==
                std::array{ 32.0F, 32.0F, 32.0F },
            "CGID first group bounds include native padding");
        Require(
            patches.value[2].center ==
                std::array{ 992.0F, -1994.0F, 12.0F } &&
                patches.value[2].halfExtent ==
                    std::array{ 30.0F, 30.0F, 30.0F },
            "single-instance CGID group has thirty-unit extents");
        Require(
            patches.value[0].instanceAux == 14 &&
                patches.value[2].instanceAux == 7,
            "CGID group auxiliary uses each chunk count");
        Require(
            patches.value[0].packedWords ==
                std::vector<std::uint16_t>(
                    packedWords.begin(), packedWords.begin() + 2u * stride) &&
                patches.value[2].packedWords ==
                    std::vector<std::uint16_t>(
                        packedWords.begin() + 4u * stride, packedWords.end()),
            "CGID group chunks preserve packed instance order");

        const auto empty = ogc::BuildCgidPatchesForFlushedBatch(
            {}, stride, 404, { 0.0F, 0.0F }, 0);
        Require(empty && empty.value.empty(), "empty flush creates no CGID group");
        Require(
            !ogc::BuildCgidPatchesForFlushedBatch(
                packedWords, 2, 2, { 0.0F, 0.0F }, 0),
            "CGID bounds reject a stride shorter than XYZ");
        Require(
            !ogc::BuildCgidPatchesForFlushedBatch(
                std::span<const std::uint16_t>(packedWords).first(17),
                stride,
                2,
                { 0.0F, 0.0F },
                0),
            "CGID batch rejects an indivisible word count");
        Require(
            !ogc::BuildCgidPatchesForFlushedBatch(
                packedWords, stride, 0, { 0.0F, 0.0F }, 0),
            "CGID batch rejects zero group capacity");

        std::vector<std::uint16_t> rockQuadrant(923u * stride);
        const auto rockGroups = ogc::BuildCgidPatchesForFlushedBatch(
            rockQuadrant,
            stride,
            rockCapacity.value,
            { 0.0F, -49152.0F },
            0x029D029Cu);
        Require(
            rockGroups && rockGroups.value.size() == 3 &&
                rockGroups.value[0].InstanceCount() == 404 &&
                rockGroups.value[1].InstanceCount() == 404 &&
                rockGroups.value[2].InstanceCount() == 115,
            "captured RockGrass quadrant split 404/404/115");
    }

    void TestCgidFileDelivery()
    {
        TestDirectory directory;
        const auto destination = directory.Path() / "Tamrielx0002y-014.cgid";
        const auto source = BuildSyntheticCgid();
        const auto encoded = ogc::EncodeCgid(source);
        Require(static_cast<bool>(encoded), "encode CGID delivery source");

        const auto created = ogc::WriteCgidFileAtomically(destination, source);
        Require(
            created && created.value == encoded.value.size(),
            "atomically create a validated CGID");
        Require(
            ReadTestFile(destination) == encoded.value,
            "created CGID bytes are exact");
        Require(
            CountDeliveryTemporaryFiles(directory.Path()) == 0,
            "create leaves no CGID temporary file");
        {
            const auto repeatedPath =
                directory.Path() / "KatariahWorldx-011y0027.cgid";
            const auto repeated = ogc::WriteCgidFileAtomically(
                repeatedPath, source, ogc::CgidWriteMode::createNew, 3);
            auto expectedBytes = encoded.value;
            expectedBytes.insert(
                expectedBytes.end(), encoded.value.begin(), encoded.value.end());
            expectedBytes.insert(
                expectedBytes.end(), encoded.value.begin(), encoded.value.end());
            Require(repeated && repeated.value == expectedBytes.size() &&
                    ReadTestFile(repeatedPath) == expectedBytes,
                "CGID writer appends one document per engine generation");
            Require(!ogc::WriteCgidFileAtomically(
                        directory.Path() / "Tamrielx0000y0000.cgid",
                        source,
                        ogc::CgidWriteMode::createNew,
                        0),
                "CGID writer refuses zero documents");
            std::filesystem::remove(repeatedPath);
        }

        auto replacement = source;
        replacement.grassTypes.front().modelPath =
            "Landscape\\Grass\\Replacement.nif";
        const auto replacementBytes = ogc::EncodeCgid(replacement);
        Require(static_cast<bool>(replacementBytes), "encode replacement CGID");
        const auto refused =
            ogc::WriteCgidFileAtomically(destination, replacement);
        Require(!refused, "default CGID delivery refuses overwrite");
        Require(
            ReadTestFile(destination) == encoded.value,
            "refused overwrite preserves existing CGID");
        Require(
            CountDeliveryTemporaryFiles(directory.Path()) == 0,
            "refused overwrite creates no CGID temporary file");

        const auto replaced = ogc::WriteCgidFileAtomically(
            destination,
            replacement,
            ogc::CgidWriteMode::replaceExisting);
        Require(
            replaced && replaced.value == replacementBytes.value.size(),
            "explicit mode atomically replaces a CGID");
        Require(
            ReadTestFile(destination) == replacementBytes.value,
            "replacement CGID bytes are exact");

        auto invalidBytes = replacementBytes.value;
        invalidBytes.pop_back();
        const auto invalidReplacement =
            ogc::WriteEncodedCgidFileAtomically(
                destination,
                replacement,
                invalidBytes,
                ogc::CgidWriteMode::replaceExisting);
        Require(!invalidReplacement, "invalid staged CGID fails validation");
        Require(
            ReadTestFile(destination) == replacementBytes.value,
            "validation failure preserves existing final CGID");
        Require(
            CountDeliveryTemporaryFiles(directory.Path()) == 0,
            "validation failure removes the temporary CGID");

        const auto absentDestination = directory.Path() / "Absent.cgid";
        Require(
            !ogc::WriteEncodedCgidFileAtomically(
                absentDestination,
                replacement,
                invalidBytes),
            "invalid staged CGID is never newly published");
        Require(
            !std::filesystem::exists(absentDestination),
            "validation failure leaves no partial final CGID");
        Require(
            CountDeliveryTemporaryFiles(directory.Path()) == 0,
            "new-file validation failure leaves no temporary CGID");

        const auto directoryDestination = directory.Path() / "Directory.cgid";
        Require(
            std::filesystem::create_directory(directoryDestination),
            "create non-regular CGID destination fixture");
        Require(
            !ogc::WriteCgidFileAtomically(
                directoryDestination,
                replacement,
                ogc::CgidWriteMode::replaceExisting),
            "CGID delivery rejects a non-regular destination");
        Require(
            std::filesystem::is_directory(directoryDestination),
            "CGID delivery never removes a destination directory");
    }

    void TestAllFiniteBinary16RoundTrips()
    {
        for (std::uint32_t raw = 0; raw <= 0xFFFFu; ++raw) {
            const auto half = static_cast<std::uint16_t>(raw);
            if ((half & 0x7C00u) == 0x7C00u) {
                continue;
            }
            const auto roundTrip = ogc::EncodeBinary16(ogc::DecodeBinary16(half));
            Require(roundTrip == half, "finite binary16 exhaustive round trip");
        }
    }

    void AppendU32(std::vector<std::byte>& bytes, std::uint32_t value)
    {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFu));
        }
    }

    void AppendU64(std::vector<std::byte>& bytes, std::uint64_t value)
    {
        for (unsigned shift = 0; shift < 64; shift += 8) {
            bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFu));
        }
    }

    void StoreU32(
        std::vector<std::byte>& bytes,
        std::size_t offset,
        std::uint32_t value)
    {
        Require(
            offset <= bytes.size() && bytes.size() - offset >= 4,
            "store synthetic uint32 in bounds");
        for (unsigned shift = 0; shift < 32; shift += 8) {
            bytes[offset + shift / 8u] =
                static_cast<std::byte>((value >> shift) & 0xFFu);
        }
    }

    void AppendHeader(
        std::vector<std::byte>& bytes,
        const char (&type)[5],
        std::uint32_t size,
        std::uint32_t flags = 0,
        std::uint32_t formId = 0)
    {
        for (std::size_t index = 0; index < 4; ++index) {
            bytes.push_back(static_cast<std::byte>(type[index]));
        }
        AppendU32(bytes, size);
        AppendU32(bytes, flags);
        AppendU32(bytes, formId);
        AppendU32(bytes, 0);
        AppendU32(bytes, 0);
    }

    void AppendU16(std::vector<std::byte>& bytes, std::uint16_t value)
    {
        bytes.push_back(static_cast<std::byte>(value & 0xFFu));
        bytes.push_back(static_cast<std::byte>((value >> 8u) & 0xFFu));
    }

    template <class T>
    void AppendValue(std::vector<std::byte>& bytes, const T& value)
    {
        const auto raw = std::as_bytes(std::span(&value, 1));
        bytes.insert(bytes.end(), raw.begin(), raw.end());
    }

    void AppendSubrecord(
        std::vector<std::byte>& bytes,
        const char (&type)[5],
        std::span<const std::byte> data)
    {
        for (std::size_t index = 0; index < 4; ++index) {
            bytes.push_back(static_cast<std::byte>(type[index]));
        }
        AppendU16(bytes, static_cast<std::uint16_t>(data.size()));
        bytes.insert(bytes.end(), data.begin(), data.end());
    }

    void TestPluginScanner()
    {
        std::vector<std::byte> bytes;
        AppendHeader(bytes, "TES4", 0);
        AppendHeader(bytes, "GRUP", 72);
        AppendHeader(bytes, "GRAS", 0, 0x40000, 0x1234);
        AppendHeader(bytes, "GRUP", 24);

        const auto result = ogc::ScanPlugin(bytes);
        Require(static_cast<bool>(result), "synthetic plugin scan");
        Require(result.index.records.size() == 2, "synthetic record count");
        Require(result.index.groupCount == 2, "synthetic group count");
        Require(result.index.maximumGroupDepth == 2, "synthetic group depth");
        Require(result.index.records[1].formId == 0x1234, "record FormID");
        Require(result.index.records[1].flags == 0x40000, "record flags");
        Require(ogc::FourCC(result.index.records[1].type) == "GRAS", "record type");

        bytes[28] = std::byte{ 0xFF };
        const auto invalid = ogc::ScanPlugin(bytes);
        Require(!invalid, "invalid group rejected");

        std::vector<std::byte> owned;
        AppendHeader(owned, "TES4", 0);
        AppendHeader(owned, "GRUP", 96);
        AppendHeader(owned, "GRUP", 72);
        AppendHeader(owned, "GRUP", 48);
        AppendHeader(owned, "REFR", 0, 0, 0x123456u);
        StoreU32(owned, 32, 0x3Cu);
        StoreU32(owned, 36, 1u);
        StoreU32(owned, 56, 0x9732u);
        StoreU32(owned, 60, 6u);
        StoreU32(owned, 80, 0x9732u);
        StoreU32(owned, 84, ogc::kCellTemporaryChildrenGroup);
        const auto ownedResult = ogc::ScanPlugin(owned);
        Require(
            ownedResult && ownedResult.index.records.size() == 2u &&
                ownedResult.index.records[1].worldspaceFormId == 0x3Cu &&
                ownedResult.index.records[1].cellFormId == 0x9732u &&
                ownedResult.index.records[1].cellChildGroupType ==
                    ogc::kCellTemporaryChildrenGroup,
            "scanner preserves WRLD/CELL and cell-child bucket provenance");
    }

    void TestGrassRecords()
    {
        std::vector<std::byte> payload;
        constexpr char editorId[] = "RockGrass01";
        AppendSubrecord(
            payload,
            "EDID",
            std::as_bytes(std::span(editorId, std::size(editorId))));
        constexpr char model[] = "Landscape\\Grass\\RockGrass01.nif";
        AppendSubrecord(
            payload,
            "MODL",
            std::as_bytes(std::span(model, std::size(model))));
        const std::array<std::int16_t, 6> bounds{
            -20, -30, -4, 20, 30, 96,
        };
        AppendSubrecord(
            payload,
            "OBND",
            std::as_bytes(std::span(bounds)));
        std::array<std::byte, 32> data{};
        data[0] = std::byte{ 10 };
        data[1] = std::byte{ 0 };
        data[2] = std::byte{ 40 };
        const std::uint16_t unitsFromWater = 0;
        const std::uint32_t waterState = 0;
        const float positionRange = 32.0F;
        const float heightRange = 0.25F;
        const float colorRange = 0.1F;
        const float wavePeriod = 60.0F;
        std::memcpy(data.data() + 4, &unitsFromWater, sizeof(unitsFromWater));
        std::memcpy(data.data() + 8, &waterState, sizeof(waterState));
        std::memcpy(data.data() + 12, &positionRange, sizeof(positionRange));
        std::memcpy(data.data() + 16, &heightRange, sizeof(heightRange));
        std::memcpy(data.data() + 20, &colorRange, sizeof(colorRange));
        std::memcpy(data.data() + 24, &wavePeriod, sizeof(wavePeriod));
        data[28] = std::byte{ 6 };
        AppendSubrecord(payload, "DATA", data);

        const ogc::PluginRecord record{ 0, 0x00048749, 0, 0, 0 };
        const auto grass = ogc::DecodeGrassRecord(payload, record);
        Require(static_cast<bool>(grass), "GRAS decode");
        Require(grass.value.formId == 0x00048749, "GRAS FormID");
        Require(grass.value.editorId == "RockGrass01", "GRAS editor ID");
        Require(grass.value.data.density == 10, "GRAS density");
        Require(grass.value.data.maximumSlopeDegrees == 40, "GRAS slope");
        Require(grass.value.data.positionRange == 32.0F, "GRAS position range");
        Require(grass.value.data.heightRange == 0.25F, "GRAS height range");
        Require(grass.value.data.flags == 6, "GRAS flags");
        Require(
            grass.value.objectBounds &&
                grass.value.objectBounds->minimum ==
                    std::array<std::int16_t, 3>{ -20, -30, -4 } &&
                grass.value.objectBounds->maximum ==
                    std::array<std::int16_t, 3>{ 20, 30, 96 },
            "GRAS signed object bounds");
        auto duplicateBoundsPayload = payload;
        AppendSubrecord(
            duplicateBoundsPayload,
            "OBND",
            std::as_bytes(std::span(bounds)));
        Require(
            !ogc::DecodeGrassRecord(duplicateBoundsPayload, record),
            "duplicate GRAS object bounds are rejected");
        const auto cgidType = ogc::BuildCgidGrassType(
            grass.value,
            0x00048749u);
        Require(
            cgidType.modelPath == "Landscape\\Grass\\RockGrass01.nif" &&
                cgidType.wavePeriod == 60.0F &&
                cgidType.runtimeFormId == 0x00048749u &&
                cgidType.uniformScale == 1 &&
                cgidType.fitToSlope == 1 &&
                cgidType.vertexLighting == 0 &&
                cgidType.patches.empty(),
            "GRAS record maps to exact CGID type metadata");

        std::vector<std::byte> texturePayload;
        AppendSubrecord(
            texturePayload,
            "EDID",
            std::as_bytes(std::span(editorId, std::size(editorId))));
        const std::uint32_t firstGrass = 0x00048749;
        const std::uint32_t secondGrass = 0x000F871D;
        AppendSubrecord(
            texturePayload,
            "GNAM",
            std::as_bytes(std::span(&firstGrass, 1)));
        AppendSubrecord(
            texturePayload,
            "GNAM",
            std::as_bytes(std::span(&secondGrass, 1)));
        const auto texture = ogc::DecodeLandscapeTextureRecord(
            texturePayload,
            ogc::PluginRecord{ 0, 0x000F871F, 0, 0, 0 });
        Require(static_cast<bool>(texture), "LTEX decode");
        Require(
            texture.value.grasses ==
                std::vector<std::uint32_t>{ firstGrass, secondGrass },
            "LTEX grass links");
    }

    void TestPlacedReferenceRecords()
    {
        std::vector<std::byte> payload;
        const std::uint32_t base = 0x00012345u;
        AppendSubrecord(
            payload,
            "NAME",
            std::as_bytes(std::span(&base, 1)));
        const std::array<float, 6> placement{
            4097.5F,
            -1.0F,
            128.0F,
            0.25F,
            -0.5F,
            1.0F,
        };
        AppendSubrecord(
            payload,
            "DATA",
            std::as_bytes(std::span(placement)));
        const float scale = 1.5F;
        AppendSubrecord(
            payload,
            "XSCL",
            std::as_bytes(std::span(&scale, 1)));
        const std::array<std::byte, 8> enableParent{
            std::byte{ 0x78 }, std::byte{ 0x56 },
            std::byte{ 0x04 }, std::byte{ 0x00 },
            std::byte{ 0x01 }, std::byte{ 0xAA },
            std::byte{ 0xBB }, std::byte{ 0xCC },
        };
        AppendSubrecord(payload, "XESP", enableParent);
        const std::uint32_t owner = 0x00054321u;
        AppendSubrecord(
            payload,
            "XOWN",
            std::as_bytes(std::span(&owner, 1)));
        const std::int32_t rank = -2;
        AppendSubrecord(
            payload,
            "XRNK",
            std::as_bytes(std::span(&rank, 1)));

        const ogc::PluginRecord record{
            0x52464552u,
            0x00123456u,
            ogc::kPlacedReferencePersistent |
                ogc::kPlacedReferenceInitiallyDisabled,
            0,
            0,
            0x3Cu,
            0x9732u,
            ogc::kCellPersistentChildrenGroup,
        };
        const auto decoded = ogc::DecodePlacedReferenceRecord(payload, record);
        Require(static_cast<bool>(decoded), "REFR placement decode");
        Require(
            decoded.value.kind == ogc::PlacedReferenceKind::object &&
                decoded.value.formId == 0x00123456u &&
                decoded.value.baseFormId == base &&
                decoded.value.worldspaceFormId == 0x3Cu &&
                decoded.value.cellFormId == 0x9732u &&
                decoded.value.cellChildGroupType ==
                    ogc::kCellPersistentChildrenGroup,
            "REFR identity and physical ownership provenance");
        Require(
            decoded.value.persistent && decoded.value.initiallyDisabled &&
                !decoded.value.deleted &&
                decoded.value.transform->position ==
                    std::array<float, 3>{ 4097.5F, -1.0F, 128.0F } &&
                decoded.value.transform->rotationRadians ==
                    std::array<float, 3>{ 0.25F, -0.5F, 1.0F },
            "REFR raw flags and radian transform");
        Require(
            decoded.value.rawScale == 1.5F &&
                decoded.value.declaredScale == 1.5F &&
                decoded.value.enableParent->parentFormId == 0x00045678u &&
                decoded.value.enableParent->flags == 1u &&
                decoded.value.enableParent->trailingBytes ==
                    std::array<std::uint8_t, 3>{ 0xAAu, 0xBBu, 0xCCu } &&
                decoded.value.ownerFormId == owner &&
                decoded.value.factionRank == rank,
            "REFR optional scale, enable-parent, and gameplay ownership data");

        std::vector<std::byte> defaultScalePayload;
        AppendSubrecord(
            defaultScalePayload,
            "NAME",
            std::as_bytes(std::span(&base, 1)));
        AppendSubrecord(
            defaultScalePayload,
            "DATA",
            std::as_bytes(std::span(placement)));
        const auto npc = ogc::DecodePlacedReferenceRecord(
            defaultScalePayload,
            ogc::PluginRecord{
                0x52484341u,
                0x42u,
                0,
                0,
                0,
                0x3Cu,
                0x9732u,
                ogc::kCellTemporaryChildrenGroup,
            });
        Require(
            npc && npc.value.kind == ogc::PlacedReferenceKind::npc &&
                !npc.value.rawScale && npc.value.declaredScale == 1.0F,
            "ACHR shares placement layout and absent XSCL declared default");

        const auto tombstone = ogc::DecodePlacedReferenceRecord(
            {},
            ogc::PluginRecord{
                0x52464552u,
                0x43u,
                ogc::kPlacedReferenceDeleted,
                0,
                0,
            });
        Require(
            tombstone && tombstone.value.deleted &&
                !tombstone.value.baseFormId && !tombstone.value.transform,
            "deleted winning reference is a payload-independent tombstone");

        auto duplicateBasePayload = defaultScalePayload;
        AppendSubrecord(
            duplicateBasePayload,
            "NAME",
            std::as_bytes(std::span(&base, 1)));
        Require(
            !ogc::DecodePlacedReferenceRecord(
                duplicateBasePayload,
                ogc::PluginRecord{ 0x52464552u, 0x44u, 0, 0, 0 }),
            "duplicate mandatory placed-reference fields are rejected");

        std::vector<std::byte> missingPlacementPayload;
        AppendSubrecord(
            missingPlacementPayload,
            "NAME",
            std::as_bytes(std::span(&base, 1)));
        Require(
            !ogc::DecodePlacedReferenceRecord(
                missingPlacementPayload,
                ogc::PluginRecord{ 0x52464552u, 0x45u, 0, 0, 0 }),
            "active placed reference requires its DATA transform");

        auto nullBasePayload = defaultScalePayload;
        StoreU32(nullBasePayload, 6u, 0u);
        Require(
            !ogc::DecodePlacedReferenceRecord(
                nullBasePayload,
                ogc::PluginRecord{ 0x52464552u, 0x46u, 0, 0, 0 }),
            "active placed reference rejects a null NAME base FormID");

        auto nanPlacementPayload = defaultScalePayload;
        StoreU32(
            nanPlacementPayload,
            16u,
            std::bit_cast<std::uint32_t>(
                (std::numeric_limits<float>::quiet_NaN)()));
        Require(
            !ogc::DecodePlacedReferenceRecord(
                nanPlacementPayload,
                ogc::PluginRecord{ 0x52464552u, 0x47u, 0, 0, 0 }),
            "placed reference rejects a nonfinite DATA component");

        auto infiniteScalePayload = defaultScalePayload;
        const auto infinity = (std::numeric_limits<float>::infinity)();
        AppendSubrecord(
            infiniteScalePayload,
            "XSCL",
            std::as_bytes(std::span(&infinity, 1)));
        Require(
            !ogc::DecodePlacedReferenceRecord(
                infiniteScalePayload,
                ogc::PluginRecord{ 0x52464552u, 0x48u, 0, 0, 0 }),
            "placed reference rejects a nonfinite XSCL");

        for (const auto finiteScale : std::array{ 0.0F, -2.0F }) {
            auto finiteScalePayload = defaultScalePayload;
            AppendSubrecord(
                finiteScalePayload,
                "XSCL",
                std::as_bytes(std::span(&finiteScale, 1)));
            const auto finiteScaleRecord = ogc::DecodePlacedReferenceRecord(
                finiteScalePayload,
                ogc::PluginRecord{ 0x52464552u, 0x49u, 0, 0, 0 });
            Require(
                finiteScaleRecord &&
                    finiteScaleRecord.value.rawScale == finiteScale,
                "finite zero/negative XSCL is preserved without policy");
        }

        std::vector<std::byte> firstPlugin = payload;
        const auto missingPlacementOffset = firstPlugin.size();
        firstPlugin.insert(
            firstPlugin.end(),
            missingPlacementPayload.begin(),
            missingPlacementPayload.end());
        auto missingBaseRecordPayload = payload;
        StoreU32(missingBaseRecordPayload, 6u, 0x22222u);
        const auto missingBaseRecordOffset = firstPlugin.size();
        firstPlugin.insert(
            firstPlugin.end(),
            missingBaseRecordPayload.begin(),
            missingBaseRecordPayload.end());
        auto deletedBaseRecordPayload = payload;
        StoreU32(deletedBaseRecordPayload, 6u, 0x33333u);
        const auto deletedBaseRecordOffset = firstPlugin.size();
        firstPlugin.insert(
            firstPlugin.end(),
            deletedBaseRecordPayload.begin(),
            deletedBaseRecordPayload.end());
        auto invalidBaseTypePayload = payload;
        StoreU32(invalidBaseTypePayload, 6u, 0x44444u);
        const auto invalidBaseTypeOffset = firstPlugin.size();
        firstPlugin.insert(
            firstPlugin.end(),
            invalidBaseTypePayload.begin(),
            invalidBaseTypePayload.end());
        std::vector<std::byte> secondPlugin = payload;
        const std::array pluginViews{
            std::span<const std::byte>(firstPlugin),
            std::span<const std::byte>(secondPlugin),
        };
        const std::array headers{
            ogc::PluginHeader{ "Skyrim.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "Update.esm",
                ogc::PluginStyle::full,
                { "Skyrim.esm" },
            },
        };
        const std::array indexes{
            ogc::PluginIndex{
                {
                    ogc::PluginRecord{
                        0x52464552u,
                        0x100u,
                        0,
                        0,
                        static_cast<std::uint32_t>(payload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52484341u,
                        0x101u,
                        0,
                        missingPlacementOffset,
                        static_cast<std::uint32_t>(
                            missingPlacementPayload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x102u,
                        0,
                        0,
                        static_cast<std::uint32_t>(payload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x103u,
                        0,
                        firstPlugin.size() + 1u,
                        1u,
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x104u,
                        0,
                        missingBaseRecordOffset,
                        static_cast<std::uint32_t>(
                            missingBaseRecordPayload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x105u,
                        0,
                        deletedBaseRecordOffset,
                        static_cast<std::uint32_t>(
                            deletedBaseRecordPayload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x106u,
                        0,
                        invalidBaseTypeOffset,
                        static_cast<std::uint32_t>(
                            invalidBaseTypePayload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x54415453u,
                        base,
                        0,
                        0,
                        0,
                    },
                    ogc::PluginRecord{
                        0x54415453u,
                        0x33333u,
                        ogc::kPlacedReferenceDeleted,
                        0,
                        0,
                    },
                    ogc::PluginRecord{
                        0x5F43504Eu,
                        0x44444u,
                        0,
                        0,
                        0,
                    },
                    ogc::PluginRecord{ 0x444C5257u, 0x3Cu, 0, 0, 0 },
                    ogc::PluginRecord{ 0x4C4C4543u, 0x9732u, 0, 0, 0 },
                    ogc::PluginRecord{ 0x52594C50u, 0x45678u, 0, 0, 0 },
                    ogc::PluginRecord{ 0x54434146u, owner, 0, 0, 0 },
                },
            },
            ogc::PluginIndex{
                {
                    ogc::PluginRecord{
                        0x52464552u,
                        0x100u,
                        ogc::kPlacedReferencePersistent |
                            ogc::kPlacedReferenceInitiallyDisabled,
                        0,
                        static_cast<std::uint32_t>(payload.size()),
                        0x3Cu,
                        0x9732u,
                        ogc::kCellPersistentChildrenGroup,
                    },
                    ogc::PluginRecord{
                        0x52464552u,
                        0x102u,
                        ogc::kPlacedReferenceDeleted,
                        0,
                        0,
                        0x3Cu,
                        0x9732u,
                        ogc::kCellTemporaryChildrenGroup,
                    },
                },
            },
        };
        const auto inventory = ogc::BuildWinningPlacedReferenceInventory(
            pluginViews,
            headers,
            indexes);
        Require(
            static_cast<bool>(inventory),
            "winning placed-reference inventory builds");
        const auto& inventoryCounters = inventory.value.counters;
        Require(
            inventory.value.entries.size() == 7u &&
                inventoryCounters.winningObjects == 6u &&
                inventoryCounters.winningNpcs == 1u,
            "inventory counts winning REFR/ACHR records");
        Require(
            inventoryCounters.decoded == 1u,
            "inventory counts decoded records");
        Require(
            inventoryCounters.deleted == 1u,
            "inventory counts deleted records");
        Require(
            inventoryCounters.missingRequiredData == 1u,
            "inventory counts missing required data");
        Require(
            inventoryCounters.malformedPayloads == 1u,
            "inventory counts malformed payloads");
        Require(
            inventoryCounters.missingBaseRecords == 1u &&
                inventoryCounters.deletedBaseRecords == 1u &&
                inventoryCounters.invalidBaseTypes == 1u,
            "inventory distinguishes missing/deleted/invalid base winners");
        Require(
            inventory.value.entries[0].pluginIndex == 1u &&
                inventory.value.entries[0].status ==
                    ogc::PlacedReferenceInventoryStatus::decoded &&
                inventory.value.entries[0].DecodedRecord() != nullptr &&
                inventory.value.entries[0].base ==
                    ogc::FormKey{ "skyrim.esm", base } &&
                inventory.value.entries[0].baseType == 0x54415453u &&
                inventory.value.entries[0].worldspace ==
                    ogc::FormKey{ "skyrim.esm", 0x3Cu } &&
                inventory.value.entries[0].cell ==
                    ogc::FormKey{ "skyrim.esm", 0x9732u } &&
                inventory.value.entries[0].owner ==
                    ogc::FormKey{ "skyrim.esm", owner } &&
                inventory.value.entries[0].enableParent.has_value(),
            "inventory resolves winning placed-reference links");
        Require(
            inventory.value.entries[1].status ==
                    ogc::PlacedReferenceInventoryStatus::missingRequiredData &&
                inventory.value.entries[1].DecodedRecord() == nullptr &&
                inventory.value.entries[2].status ==
                    ogc::PlacedReferenceInventoryStatus::deleted &&
                inventory.value.entries[2].DecodedRecord() == nullptr &&
                inventory.value.entries[3].status ==
                    ogc::PlacedReferenceInventoryStatus::malformedPayload &&
                inventory.value.entries[4].status ==
                    ogc::PlacedReferenceInventoryStatus::missingBaseRecord &&
                inventory.value.entries[4].worldspace ==
                    ogc::FormKey{ "skyrim.esm", 0x3Cu } &&
                inventory.value.entries[4].cell ==
                    ogc::FormKey{ "skyrim.esm", 0x9732u } &&
                inventory.value.entries[5].status ==
                    ogc::PlacedReferenceInventoryStatus::deletedBaseRecord &&
                inventory.value.entries[5].worldspace ==
                    ogc::FormKey{ "skyrim.esm", 0x3Cu } &&
                inventory.value.entries[5].cell ==
                    ogc::FormKey{ "skyrim.esm", 0x9732u } &&
                inventory.value.entries[6].status ==
                    ogc::PlacedReferenceInventoryStatus::invalidBaseType &&
                inventory.value.entries[6].worldspace ==
                    ogc::FormKey{ "skyrim.esm", 0x3Cu } &&
                inventory.value.entries[6].cell ==
                    ogc::FormKey{ "skyrim.esm", 0x9732u },
            "inventory failures retain physical owner provenance");
        Require(
            !ogc::BuildWinningPlacedReferenceInventory(
                std::span(pluginViews).first(1), headers, indexes),
            "inventory rejects mismatched plugin/header/index counts");

        const auto reusableWinners =
            ogc::ResolveWinningRecords(headers, indexes);
        const auto reusableResolver = ogc::FormIdResolver::Create(headers);
        const auto compactWinners = ogc::WinningRecordIndex::Create(
            reusableWinners.value,
            indexes,
            reusableResolver.value);
        Require(
            reusableWinners && reusableResolver && compactWinners,
            "create reusable placed-reference snapshots");
        const auto reusedInventory =
            ogc::BuildWinningPlacedReferenceInventory(
                pluginViews,
                indexes,
                reusableResolver.value,
                compactWinners.value);
        Require(
            reusedInventory &&
                reusedInventory.value.entries.size() ==
                    inventory.value.entries.size() &&
                reusedInventory.value.counters.decoded ==
                    inventoryCounters.decoded &&
                compactWinners.value.EntryAt(
                    reusedInventory.value.entries[0].id) &&
                compactWinners.value.EntryAt(
                    reusedInventory.value.entries[0].id)->plugin ==
                    reusedInventory.value.entries[0].key.plugin &&
                compactWinners.value.EntryAt(
                    reusedInventory.value.entries[0].id)->localId ==
                    reusedInventory.value.entries[0].key.localId,
            "reuse winner and resolver snapshots for placed references");
        auto unrelatedHeaders = headers;
        unrelatedHeaders[1].name = "Unrelated.esp";
        const auto unrelatedResolver =
            ogc::FormIdResolver::Create(unrelatedHeaders);
        Require(
            unrelatedResolver &&
                !ogc::BuildWinningPlacedReferenceInventory(
                    pluginViews,
                    indexes,
                    unrelatedResolver.value,
                    compactWinners.value),
            "reject same-sized resolver and winner snapshots from different load orders");
        auto mismatchedIndexes = indexes;
        for (auto& pluginIndex : mismatchedIndexes) {
            for (auto& record : pluginIndex.records) {
                record.type = 0x434F4F42u;
            }
        }
        Require(
            !ogc::BuildWinningPlacedReferenceInventory(
                pluginViews,
                mismatchedIndexes,
                reusableResolver.value,
                compactWinners.value),
            "reject a compact placed-reference index from another snapshot");

        auto invalidOwnerIndexes = indexes;
        invalidOwnerIndexes[0].records[4].cellFormId = 0x99999u;
        const auto invalidOwnerInventory =
            ogc::BuildWinningPlacedReferenceInventory(
                pluginViews,
                headers,
                invalidOwnerIndexes);
        Require(
            invalidOwnerInventory &&
                invalidOwnerInventory.value.entries[4].status ==
                    ogc::PlacedReferenceInventoryStatus::unresolvedReference &&
                invalidOwnerInventory.value.counters.unresolvedReferences == 1u &&
                invalidOwnerInventory.value.counters.missingBaseRecords == 0u,
            "physical owner failure takes precedence over a missing base");

        auto interiorIndexes = indexes;
        interiorIndexes[0].records[4].worldspaceFormId = 0u;
        const auto interiorInventory =
            ogc::BuildWinningPlacedReferenceInventory(
                pluginViews,
                headers,
                interiorIndexes);
        Require(
            interiorInventory &&
                interiorInventory.value.entries[4].status ==
                    ogc::PlacedReferenceInventoryStatus::missingBaseRecord &&
                !interiorInventory.value.entries[4].worldspace &&
                interiorInventory.value.entries[4].cell ==
                    ogc::FormKey{ "skyrim.esm", 0x9732u },
            "interior base failure retains its normalized CELL owner");

        auto invalidWinners = reusableWinners.value;
        invalidWinners[0].recordIndex =
            indexes[invalidWinners[0].pluginIndex].records.size();
        Require(
            !ogc::BuildWinningPlacedReferenceInventory(
                pluginViews,
                indexes,
                invalidWinners,
                reusableResolver.value),
            "reject an invalid reusable placed-reference snapshot");
    }

    void TestCompressedPayload()
    {
        std::vector<std::byte> original(4096);
        for (std::size_t index = 0; index < original.size(); ++index) {
            original[index] = static_cast<std::byte>(index & 0xFFu);
        }
        uLongf compressedSize = compressBound(original.size());
        std::vector<std::byte> plugin(sizeof(std::uint32_t) + compressedSize);
        const auto originalSize = static_cast<std::uint32_t>(original.size());
        std::memcpy(plugin.data(), &originalSize, sizeof(originalSize));
        const auto status = compress2(
            reinterpret_cast<Bytef*>(plugin.data() + sizeof(originalSize)),
            &compressedSize,
            reinterpret_cast<const Bytef*>(original.data()),
            original.size(),
            Z_BEST_SPEED);
        Require(status == Z_OK, "test zlib compression");
        plugin.resize(sizeof(originalSize) + compressedSize);

        const auto decoded = ogc::ReadRecordPayload(
            plugin,
            ogc::PluginRecord{
                0,
                0,
                ogc::kCompressedRecordFlag,
                0,
                static_cast<std::uint32_t>(plugin.size()) });
        Require(static_cast<bool>(decoded), "compressed payload decode");
        Require(decoded.bytes == original, "compressed payload equality");

        std::uint32_t oversized = static_cast<std::uint32_t>(
            ogc::kMaximumRecordPayloadSize + 1);
        std::memcpy(plugin.data(), &oversized, sizeof(oversized));
        const auto rejected = ogc::ReadRecordPayload(
            plugin,
            ogc::PluginRecord{
                0,
                0,
                ogc::kCompressedRecordFlag,
                0,
                static_cast<std::uint32_t>(plugin.size()) });
        Require(!rejected, "decompression bomb rejected");
    }

    void TestLandscapeRecords()
    {
        std::vector<std::byte> payload;
        const std::uint32_t flags = 7;
        AppendSubrecord(
            payload,
            "DATA",
            std::as_bytes(std::span(&flags, 1)));

        std::array<std::byte, 1096> heights{};
        const float offset = 128.0F;
        std::memcpy(heights.data(), &offset, sizeof(offset));
        heights[4] = std::byte{ 2 };
        AppendSubrecord(payload, "VHGT", heights);

        std::array<std::byte, 8> baseLayer{};
        const std::uint32_t baseTexture = 0x1234;
        std::memcpy(baseLayer.data(), &baseTexture, sizeof(baseTexture));
        baseLayer[4] = std::byte{ 2 };
        AppendSubrecord(payload, "BTXT", baseLayer);

        std::array<std::byte, 8> alphaLayer = baseLayer;
        const std::uint32_t alphaTexture = 0x5678;
        std::memcpy(alphaLayer.data(), &alphaTexture, sizeof(alphaTexture));
        alphaLayer[4] = std::byte{ 3 };
        const std::uint16_t layerNumber = 1;
        std::memcpy(alphaLayer.data() + 6, &layerNumber, sizeof(layerNumber));
        AppendSubrecord(payload, "ATXT", alphaLayer);

        std::array<std::byte, 8> alphaData{};
        const std::uint16_t position = 17;
        const float opacity = 0.75F;
        std::memcpy(alphaData.data(), &position, sizeof(position));
        std::memcpy(alphaData.data() + 4, &opacity, sizeof(opacity));
        AppendSubrecord(payload, "VTXT", alphaData);

        const auto landscape = ogc::DecodeLandscapeRecord(
            payload,
            ogc::PluginRecord{ 0, 0xAABB, 0, 0, 0, 0x3C, 0x9732 });
        Require(static_cast<bool>(landscape), "LAND decode");
        Require(landscape.value.worldspaceFormId == 0x3C, "LAND worldspace");
        Require(landscape.value.cellFormId == 0x9732, "LAND cell");
        Require(landscape.value.flags == 7, "LAND flags");
        Require(landscape.value.heightOffset == 128.0F, "LAND height offset");
        Require((*landscape.value.heightDeltas)[0] == 2, "LAND height delta");
        Require(landscape.value.layers.size() == 2, "LAND layer count");
        Require(landscape.value.layers[1].alpha.size() == 1, "LAND alpha count");
        Require(landscape.value.layers[1].alpha[0].opacity == 0.75F, "LAND opacity");
        const auto alphaPlane = ogc::ExpandLandscapeAlphaPlane(landscape.value);
        Require(static_cast<bool>(alphaPlane), "LAND alpha expansion");
        constexpr auto alphaOffset =
            3 * ogc::kLandscapeAlphaCount * ogc::kLandscapeAlphaLayerCount +
            17 * ogc::kLandscapeAlphaLayerCount + 1;
        Require(alphaPlane.value[alphaOffset] == 191, "LAND alpha truncation");
        Require(alphaPlane.value[alphaOffset - 1] == 0, "LAND missing alpha zero");

        auto sixthLayer = landscape.value;
        sixthLayer.layers[1].layerNumber = 5;
        sixthLayer.layers[1].alpha[0].opacity = 1.0F;
        const auto sixthPlane = ogc::ExpandLandscapeAlphaPlane(sixthLayer);
        Require(static_cast<bool>(sixthPlane), "LAND sixth alpha expansion");
        Require(
            sixthPlane.value[alphaOffset + 4] == 0,
            "LAND sixth alpha byte stays zero like the native setter");

        auto invalidLayer = landscape.value;
        invalidLayer.layers[1].layerNumber = 6;
        Require(
            !ogc::ExpandLandscapeAlphaPlane(invalidLayer),
            "LAND invalid alpha layer rejected");

        struct SoulCairnFixture
        {
            std::uint32_t landscapeId;
            std::uint32_t cellId;
            std::array<std::int32_t, 2> coordinates;
            std::size_t layers;
        };
        constexpr std::array fixtures{
            SoulCairnFixture{ 0x00C0D9u, 0x0127C4u, { 7, 8 }, 3 },
            SoulCairnFixture{ 0x00C143u, 0x0127C3u, { 8, 8 }, 2 },
            SoulCairnFixture{ 0x00C0CDu, 0x01270Eu, { 9, 8 }, 6 },
            SoulCairnFixture{ 0x00C0CEu, 0x012706u, { 9, 9 }, 2 },
        };
        const auto makeContext = [](const SoulCairnFixture& fixture) {
            ogc::SoulCairnRuntimeInitializationContext context{};
            context.landscapeKey =
                ogc::FormKey{ "Dawnguard.esm", fixture.landscapeId };
            context.worldspaceKey =
                ogc::FormKey{ "Dawnguard.esm", 0x001408u };
            context.cellKey = ogc::FormKey{ "Dawnguard.esm", fixture.cellId };
            context.rawLandscapeFormId =
                0x02000000u | fixture.landscapeId;
            context.rawWorldspaceFormId = 0x02001408u;
            context.rawCellFormId = 0x02000000u | fixture.cellId;
            context.landscapeFlags = 0x1Cu;
            context.cellCoordinates = fixture.coordinates;
            context.layerCount = fixture.layers;
            context.landscapeSource =
                ogc::SoulCairnSourceProvenance{ "Dawnguard.esm", 2, 100 };
            context.worldspaceSource =
                ogc::SoulCairnSourceProvenance{ "Dawnguard.esm", 2, 200 };
            context.cellSource =
                ogc::SoulCairnSourceProvenance{ "Dawnguard.esm", 2, 300 };
            context.hasWorldspaceLandDefaults = true;
            context.worldspaceLandHeightBits = 0x00000000u;
            context.hasWorldspaceParent = true;
            context.rawWorldspaceParentFormId = 0x0000003Cu;
            context.worldspaceParentFlags = 0x0004u;
            context.resolvedWorldspaceParent =
                ogc::FormKey{ "Skyrim.esm", 0x0000003Cu };
            return context;
        };
        const auto makeLandscape = [](const SoulCairnFixture& fixture) {
            ogc::LandscapeRecord landscape{};
            landscape.formId = 0x02000000u | fixture.landscapeId;
            landscape.worldspaceFormId = 0x02001408u;
            landscape.cellFormId = 0x02000000u | fixture.cellId;
            landscape.flags = 0x1Cu;
            landscape.layers.resize(fixture.layers);
            return landscape;
        };
        for (const auto& fixture : fixtures) {
            auto soulCairn = makeLandscape(fixture);
            const auto context = makeContext(fixture);
            Require(
                ogc::IsConfirmedSoulCairnRuntimeInitializationContext(context),
                "Soul Cairn context approval");
            Require(
                ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                    soulCairn,
                    context),
                "Soul Cairn runtime initializer exact tuple");
            Require(
                soulCairn.heightOffset == 0.0F &&
                    (*soulCairn.heightDeltas)[0] == 0 &&
                    (*soulCairn.heightDeltas)[ogc::kLandscapeVertexCount - 1] == 0,
                "Soul Cairn runtime initializer supplies flat heights");
            Require(
                (*soulCairn.normals)[0] == 0 &&
                    (*soulCairn.normals)[1] == 0 &&
                    (*soulCairn.normals)[2] == 0x7F &&
                    (*soulCairn.normals).back() == 0x7F,
                "Soul Cairn runtime initializer supplies upward normals");
            Require(
                (*soulCairn.colors)[0] == 0xFF &&
                    (*soulCairn.colors).back() == 0xFF,
                "Soul Cairn runtime initializer supplies white colors");
        }
        const auto requireRejected =
            [&](ogc::SoulCairnRuntimeInitializationContext context,
                const char* message) {
                const auto fixture = fixtures[0];
                auto candidate = makeLandscape(fixture);
                const auto before = candidate;
                Require(
                    !ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                        candidate,
                        context),
                    message);
                Require(
                    candidate.formId == before.formId &&
                        candidate.worldspaceFormId == before.worldspaceFormId &&
                        candidate.cellFormId == before.cellFormId &&
                        candidate.flags == before.flags &&
                        candidate.heightOffset == before.heightOffset &&
                        candidate.heightDeltas == before.heightDeltas &&
                        candidate.normals == before.normals &&
                        candidate.colors == before.colors &&
                        candidate.layers.size() == before.layers.size() &&
                        candidate.textureFormIds == before.textureFormIds,
                    "Soul Cairn rejected context leaves record unchanged");
            };
        auto bad = makeContext(fixtures[0]);
        bad.landscapeSource.plugin = "Other.esp";
        requireRejected(bad, "rejects non-Dawnguard winning LAND source");
        // A later plugin may override the CELL or WRLD (Frostbound does):
        // the engine's initializer still runs on Dawnguard's LAND.
        for (const auto& overridden : {
                 [&] { auto context = makeContext(fixtures[0]);
                       context.cellSource.plugin = "Override.esp";
                       context.cellSource.pluginIndex = 3;
                       return context; }(),
                 [&] { auto context = makeContext(fixtures[0]);
                       context.worldspaceSource.plugin = "Override.esp";
                       context.worldspaceSource.pluginIndex = 4;
                       return context; }() }) {
            auto candidate = makeLandscape(fixtures[0]);
            Require(ogc::ApplyConfirmedSoulCairnRuntimeInitialization(
                        candidate, overridden),
                "Soul Cairn initializer accepts overridden CELL or WRLD sources");
        }
        bad = makeContext(fixtures[0]);
        bad.worldspaceLandHeightBits = 0x3F800000u;
        requireRejected(bad, "rejects changed WRLD DNAM height");
        bad = makeContext(fixtures[0]);
        bad.hasWorldspaceLandDefaults = false;
        requireRejected(bad, "rejects missing WRLD DNAM");
        bad = makeContext(fixtures[0]);
        bad.hasWorldspaceParent = false;
        requireRejected(bad, "rejects missing WRLD parent state");
        bad = makeContext(fixtures[0]);
        bad.worldspaceParentFlags = 0x0005u;
        requireRejected(bad, "rejects changed WRLD PNAM flags");
        bad = makeContext(fixtures[0]);
        bad.resolvedWorldspaceParent =
            ogc::FormKey{ "Other.esp", 0x0000003Cu };
        requireRejected(bad, "rejects wrong resolved WRLD parent");
        bad = makeContext(fixtures[0]);
        bad.cellCoordinates = { 7, 9 };
        requireRejected(bad, "rejects coordinate near-miss");
        bad = makeContext(fixtures[0]);
        bad.landscapeFlags = 0x1Du;
        requireRejected(bad, "rejects LAND state near-miss");
        bad = makeContext(fixtures[0]);
        bad.landscapeKey.plugin = "Other.esp";
        requireRejected(bad, "rejects non-Dawnguard FormKey");
        const auto reconstructed = ogc::ReconstructLandscapeHeights(landscape.value);
        Require(static_cast<bool>(reconstructed), "LAND height reconstruction");
        Require(reconstructed.value[0] == 1040.0F, "LAND first height");
        Require(reconstructed.value[1] == 1040.0F, "LAND next height");

        std::array<float, ogc::kLandscapeVertexCount> sampleGrid{};
        for (std::size_t row = 0; row < ogc::kLandscapeSide; ++row) {
            for (std::size_t column = 0; column < ogc::kLandscapeSide; ++column) {
                sampleGrid[row * ogc::kLandscapeSide + column] =
                    static_cast<float>(row * 100 + column);
            }
        }
        Require(
            ogc::SampleLandscapeHeight(
                sampleGrid,
                2,
                -14,
                8416.0F,
                -57172.0F) == 136.125F,
            "LAND world-to-grid planar sample");

        std::array<float, ogc::kLandscapeVertexCount> triangulated{};
        triangulated[2 * ogc::kLandscapeSide] = 1448.0F;
        triangulated[2 * ogc::kLandscapeSide + 1] = 1448.0F;
        triangulated[3 * ogc::kLandscapeSide] = 1408.0F;
        triangulated[3 * ogc::kLandscapeSide + 1] = 1416.0F;
        Require(
            ogc::SampleLandscapeHeight(
                triangulated,
                2,
                -14,
                8264.0F,
                -57020.0F) == 1431.0F,
            "LAND even-square diagonal");
        triangulated[7 * ogc::kLandscapeSide] = 1240.0F;
        triangulated[7 * ogc::kLandscapeSide + 1] = 1288.0F;
        triangulated[8 * ogc::kLandscapeSide] = 1240.0F;
        triangulated[8 * ogc::kLandscapeSide + 1] = 1272.0F;
        Require(
            ogc::SampleLandscapeHeight(
                triangulated,
                2,
                -14,
                8232.0F,
                -56420.0F) == 1255.0F,
            "LAND odd-square diagonal");

        std::vector<std::byte> cellPayload;
        std::array<std::int32_t, 2> coordinates{ 4, -12 };
        constexpr std::uint16_t cellFlags = ogc::kCellHasWater;
        constexpr float waterLevel = 123.75F;
        AppendSubrecord(
            cellPayload,
            "DATA",
            std::as_bytes(std::span(&cellFlags, 1)));
        AppendSubrecord(
            cellPayload,
            "XCLC",
            std::as_bytes(std::span(coordinates)));
        AppendSubrecord(
            cellPayload,
            "XCLW",
            std::as_bytes(std::span(&waterLevel, 1)));
        const auto cell = ogc::DecodeCellRecord(
            cellPayload,
            ogc::PluginRecord{ 0, 0x9732, 0, 0, 0 });
        Require(static_cast<bool>(cell), "CELL decode");
        Require(cell.value.flags == cellFlags, "CELL flags");
        Require(cell.value.coordinates == coordinates, "CELL coordinates");
        Require(cell.value.waterLevel == waterLevel, "CELL water level");

        std::vector<std::byte> coordinatesOnlyPayload;
        AppendSubrecord(
            coordinatesOnlyPayload,
            "DATA",
            std::as_bytes(std::span(&cellFlags, 1)));
        AppendSubrecord(
            coordinatesOnlyPayload,
            "XCLC",
            std::as_bytes(std::span(coordinates)));
        const auto coordinatesOnlyCell = ogc::DecodeCellRecord(
            coordinatesOnlyPayload,
            ogc::PluginRecord{ 0, 0x5678, 0, 0, 0 });
        Require(
            static_cast<bool>(coordinatesOnlyCell),
            "CELL coordinates-only decode");
        Require(
            coordinatesOnlyCell.value.coordinates == coordinates,
            "CELL coordinates-only coordinates");
        Require(
            !coordinatesOnlyCell.value.waterLevel,
            "CELL coordinates-only water remains absent");

        std::vector<std::byte> waterOnlyPayload;
        AppendSubrecord(
            waterOnlyPayload,
            "DATA",
            std::as_bytes(std::span(&cellFlags, 1)));
        AppendSubrecord(
            waterOnlyPayload,
            "XCLW",
            std::as_bytes(std::span(&waterLevel, 1)));
        const auto waterOnlyCell = ogc::DecodeCellRecord(
            waterOnlyPayload,
            ogc::PluginRecord{ 0, 0x1234, 0, 0, 0 });
        Require(static_cast<bool>(waterOnlyCell), "CELL water-only decode");
        Require(
            !waterOnlyCell.value.coordinates,
            "CELL water-only coordinates remain absent");
        Require(
            waterOnlyCell.value.waterLevel == waterLevel,
            "CELL water-only level");

        std::vector<std::byte> invalidWaterPayload;
        const std::array<std::byte, 3> shortWater{};
        AppendSubrecord(invalidWaterPayload, "XCLW", shortWater);
        const auto invalidWaterCell = ogc::DecodeCellRecord(
            invalidWaterPayload,
            ogc::PluginRecord{ 0, 0x1234, 0, 0, 0 });
        Require(!invalidWaterCell, "CELL short XCLW rejected");

        std::vector<std::byte> legacyFlagsPayload;
        const std::array<std::byte, 1> legacyFlags{
            static_cast<std::byte>(ogc::kCellHasWater),
        };
        AppendSubrecord(legacyFlagsPayload, "DATA", legacyFlags);
        const auto legacyFlagsCell = ogc::DecodeCellRecord(
            legacyFlagsPayload,
            ogc::PluginRecord{ 0, 0x1234, 0, 0, 0 });
        Require(
            static_cast<bool>(legacyFlagsCell) &&
                legacyFlagsCell.value.flags == ogc::kCellHasWater,
            "CELL legacy one-byte DATA decoded");

        std::vector<std::byte> invalidFlagsPayload;
        const std::array<std::byte, 3> longFlags{};
        AppendSubrecord(invalidFlagsPayload, "DATA", longFlags);
        Require(
            !ogc::DecodeCellRecord(
                invalidFlagsPayload,
                ogc::PluginRecord{ 0, 0x1234, 0, 0, 0 }),
            "CELL invalid DATA length rejected");

        const auto RequireDuplicateRejected = [](
                                                  const char (&type)[5],
                                                  std::span<const std::byte> data,
                                                  const char* message) {
            std::vector<std::byte> duplicatePayload;
            AppendSubrecord(duplicatePayload, type, data);
            AppendSubrecord(duplicatePayload, type, data);
            Require(
                !ogc::DecodeCellRecord(
                    duplicatePayload,
                    ogc::PluginRecord{ 0, 0x1234, 0, 0, 0 }),
                message);
        };
        RequireDuplicateRejected(
            "DATA",
            std::as_bytes(std::span(&cellFlags, 1)),
            "CELL duplicate DATA rejected");
        RequireDuplicateRejected(
            "XCLC",
            std::as_bytes(std::span(coordinates)),
            "CELL duplicate XCLC rejected");
        RequireDuplicateRejected(
            "XCLW",
            std::as_bytes(std::span(&waterLevel, 1)),
            "CELL duplicate XCLW rejected");
    }

    void TestLandscapeGrassSelection()
    {
        ogc::LandscapeRecord landscape{};
        landscape.layers = {
            ogc::LandscapeLayer{ 0x1000u, 0, 0, false, {} },
            ogc::LandscapeLayer{ 0x1001u, 0, 0, false, {} },
            ogc::LandscapeLayer{ 0x2000u, 0, 1, true, {} },
            ogc::LandscapeLayer{ 0x2001u, 0, 1, true, {} },
            ogc::LandscapeLayer{ 0x3000u, 2, 5, true, {} },
        };
        const auto effective =
            ogc::BuildEffectiveLandscapeTextureLayout(landscape);
        Require(static_cast<bool>(effective), "effective LAND texture layout");
        Require(
            effective.value.baseTextures[0] &&
                effective.value.baseTextures[0]->textureFormId == 0x1001u,
            "last BTXT wins its quadrant");
        Require(
            effective.value.alphaTextures[0][1] &&
                effective.value.alphaTextures[0][1]->textureFormId == 0x2001u,
            "last ATXT wins its quadrant and slot");
        Require(
            effective.value.alphaTextures[2][5] &&
                effective.value.alphaTextures[2][5]->textureFormId == 0x3000u,
            "sixth ATXT slot retained");
        Require(
            effective.value.overwrittenBaseLayers == 1 &&
                effective.value.overwrittenAlphaLayers == 1,
            "effective LAND overwrite counts");

        auto invalid = landscape;
        invalid.layers.push_back(
            ogc::LandscapeLayer{ 0x4000u, 0, 6, true, {} });
        Require(
            !ogc::BuildEffectiveLandscapeTextureLayout(invalid),
            "effective LAND rejects ATXT slot above five");

        const auto key = [](std::uint32_t localId) {
            return ogc::FormKey{ "example.esm", localId };
        };
        ogc::EffectiveLandscapeGrassLinks links{};
        links.baseTextures[0] = ogc::ResolvedGrassLinks{
            key(1), key(1), key(2), key(3), key(4) };
        links.alphaTextures[0][0] = ogc::ResolvedGrassLinks{
            key(5), key(6), key(7), key(8) };
        links.alphaTextures[0][1] = ogc::ResolvedGrassLinks{ key(9) };

        std::array<std::uint8_t, ogc::kLandscapeAlphaPlaneSize> alphaPlane{};
        constexpr std::uint16_t center = 18;
        const auto centerOffset =
            static_cast<std::size_t>(center) *
            ogc::kLandscapeAlphaLayerCount;
        alphaPlane[centerOffset] = 26;
        alphaPlane[centerOffset + 1] = 25;
        const auto selected = ogc::SelectLandscapeGrassLinksForAnchor(
            links,
            alphaPlane,
            0,
            center);
        Require(static_cast<bool>(selected), "LAND anchor link selection");
        Require(
            selected.value.parameters ==
                std::vector<ogc::LandscapeGrassParamLink>{
                    { key(1), std::nullopt, 0 },
                    { key(1), std::nullopt, 1 },
                    { key(2), std::nullopt, 2 },
                    { key(5), std::uint8_t{ 0 }, 0 },
                    { key(6), std::uint8_t{ 0 }, 1 },
                    { key(7), std::uint8_t{ 0 }, 2 },
                },
            "base then alpha GNAM order and duplicates retained");
        Require(
            selected.value.activeTextureSlots == 2 &&
                selected.value.inactiveAlphaTextureSlots == 1 &&
                selected.value.inactiveAlphaLinks == 1,
            "alpha byte 25 is inactive and byte 26 is active");
        Require(
            selected.value.perTextureCappedLinks == 3 &&
                selected.value.totalCappedLinks == 0,
            "setting two admits three links per texture");

        ogc::EffectiveLandscapeGrassLinks totalCap{};
        totalCap.baseTextures[0] = ogc::ResolvedGrassLinks{
            key(0), key(1), key(2) };
        for (std::size_t slot = 0;
             slot < ogc::kLandscapeAlphaLayerCount;
             ++slot) {
            totalCap.alphaTextures[0][slot] = ogc::ResolvedGrassLinks{
                key(static_cast<std::uint32_t>(slot * 3 + 3)),
                key(static_cast<std::uint32_t>(slot * 3 + 4)),
                key(static_cast<std::uint32_t>(slot * 3 + 5)),
            };
            alphaPlane[centerOffset + slot] = 26;
        }
        const auto capped = ogc::SelectLandscapeGrassLinksForAnchor(
            totalCap,
            alphaPlane,
            0,
            center);
        Require(static_cast<bool>(capped), "LAND total cap selection");
        Require(
            capped.value.parameters.size() ==
                    ogc::kMaximumGrassParamsPerAnchor &&
                capped.value.parameters.front().grass == key(0) &&
                !capped.value.parameters.front().alphaSlot &&
                capped.value.parameters.back().grass == key(15) &&
                capped.value.parameters.back().alphaSlot == 4,
            "LAND link traversal stops at sixteen in fixed slot order");
        Require(
            capped.value.perTextureCappedLinks == 0 &&
                capped.value.totalCappedLinks == 5,
            "LAND total cap reports all later runtime-dropped links");

        const auto negativeSetting = ogc::SelectLandscapeGrassLinksForAnchor(
            links,
            alphaPlane,
            0,
            center,
            -1);
        Require(
            negativeSetting && negativeSetting.value.parameters.empty() &&
                negativeSetting.value.perTextureCappedLinks == 10,
            "negative local cap admits no links");
        Require(
            !ogc::SelectLandscapeGrassLinksForAnchor(
                links,
                std::span<const std::uint8_t>{},
                0,
                center),
            "LAND link selection rejects a missing alpha plane");
        Require(
            !ogc::SelectLandscapeGrassLinksForAnchor(
                links,
                alphaPlane,
                0,
                0),
            "LAND link selection rejects a border anchor");
    }

    void TestWorldspaceRecords()
    {
        std::vector<std::byte> payload;
        constexpr char editorId[] = "Tamriel";
        AppendSubrecord(
            payload,
            "EDID",
            std::as_bytes(std::span(editorId, std::size(editorId))));

        constexpr std::uint32_t parentWorldspace = 0x00001234u;
        constexpr std::uint8_t worldspaceFlags = ogc::kWorldspaceNoGrass;
        constexpr std::uint16_t parentFlags =
            ogc::kWorldspaceParentUseWaterData;
        constexpr std::uint32_t water = 0x00000018u;
        constexpr std::uint32_t lodWater = 0x00000019u;
        constexpr float lodWaterHeight = -140.25F;
        const std::array<float, 2> landDefaults{ -2048.0F, 0.0F };
        AppendSubrecord(
            payload,
            "DATA",
            std::as_bytes(std::span(&worldspaceFlags, 1)));
        AppendSubrecord(
            payload,
            "WNAM",
            std::as_bytes(std::span(&parentWorldspace, 1)));
        AppendSubrecord(
            payload,
            "PNAM",
            std::as_bytes(std::span(&parentFlags, 1)));
        AppendSubrecord(
            payload,
            "NAM2",
            std::as_bytes(std::span(&water, 1)));
        AppendSubrecord(
            payload,
            "NAM3",
            std::as_bytes(std::span(&lodWater, 1)));
        AppendSubrecord(
            payload,
            "NAM4",
            std::as_bytes(std::span(&lodWaterHeight, 1)));
        AppendSubrecord(
            payload,
            "DNAM",
            std::as_bytes(std::span(landDefaults)));

        const auto worldspace = ogc::DecodeWorldspaceRecord(
            payload,
            ogc::PluginRecord{ 0, 0x3C, 0, 0, 0 });
        Require(static_cast<bool>(worldspace), "WRLD decode");
        Require(worldspace.value.formId == 0x3C, "WRLD FormID");
        Require(worldspace.value.editorId == "Tamriel", "WRLD editor ID");
        Require(
            worldspace.value.flags == worldspaceFlags,
            "WRLD DATA flags");
        Require(
            worldspace.value.parent &&
                worldspace.value.parent->worldspaceFormId == parentWorldspace &&
                worldspace.value.parent->flags == parentFlags,
            "WRLD parent raw fields");
        Require(worldspace.value.waterFormId == water, "WRLD water FormID");
        Require(
            worldspace.value.lodWaterFormId == lodWater,
            "WRLD LOD water FormID");
        Require(
            worldspace.value.lodWaterHeight == lodWaterHeight,
            "WRLD LOD water height");
        Require(
            worldspace.value.landDefaults &&
                worldspace.value.landDefaults->landHeight == landDefaults[0] &&
                worldspace.value.landDefaults->waterHeight == landDefaults[1],
            "WRLD land defaults");

        const auto emptyWorldspace = ogc::DecodeWorldspaceRecord(
            {},
            ogc::PluginRecord{ 0, 0x99, 0, 0, 0 });
        Require(static_cast<bool>(emptyWorldspace), "WRLD optional fields");
        Require(emptyWorldspace.value.editorId.empty(), "WRLD optional EDID");
        Require(!emptyWorldspace.value.flags, "WRLD optional DATA");
        Require(!emptyWorldspace.value.parent, "WRLD optional parent");
        Require(!emptyWorldspace.value.waterFormId, "WRLD optional water");
        Require(!emptyWorldspace.value.landDefaults, "WRLD optional defaults");

        std::vector<std::byte> invalidFlagsPayload;
        const std::array<std::byte, 2> longFlags{};
        AppendSubrecord(invalidFlagsPayload, "DATA", longFlags);
        Require(
            !ogc::DecodeWorldspaceRecord(
                invalidFlagsPayload,
                ogc::PluginRecord{ 0, 0x99, 0, 0, 0 }),
            "WRLD long DATA rejected");
        invalidFlagsPayload.clear();
        AppendSubrecord(
            invalidFlagsPayload,
            "DATA",
            std::as_bytes(std::span(&worldspaceFlags, 1)));
        AppendSubrecord(
            invalidFlagsPayload,
            "DATA",
            std::as_bytes(std::span(&worldspaceFlags, 1)));
        Require(
            !ogc::DecodeWorldspaceRecord(
                invalidFlagsPayload,
                ogc::PluginRecord{ 0, 0x99, 0, 0, 0 }),
            "WRLD duplicate DATA rejected");

        std::vector<std::byte> incompleteParentPayload;
        AppendSubrecord(
            incompleteParentPayload,
            "WNAM",
            std::as_bytes(std::span(&parentWorldspace, 1)));
        Require(
            !ogc::DecodeWorldspaceRecord(
                incompleteParentPayload,
                ogc::PluginRecord{ 0, 0x99, 0, 0, 0 }),
            "WRLD incomplete parent rejected");

        std::vector<std::byte> invalidDefaultsPayload;
        const std::array<std::byte, 7> shortDefaults{};
        AppendSubrecord(invalidDefaultsPayload, "DNAM", shortDefaults);
        Require(
            !ogc::DecodeWorldspaceRecord(
                invalidDefaultsPayload,
                ogc::PluginRecord{ 0, 0x99, 0, 0, 0 }),
            "WRLD short DNAM rejected");

        const auto appendSigned16 = [](
                                        std::vector<std::byte>& bytes,
                                        std::int16_t value) {
            AppendU16(bytes, static_cast<std::uint16_t>(value));
        };
        const auto appendLargeReferenceEntry = [&appendSigned16](
                                                   std::vector<std::byte>& bytes,
                                                   std::uint32_t formId,
                                                   std::int16_t y,
                                                   std::int16_t x) {
            AppendU32(bytes, formId);
            appendSigned16(bytes, y);
            appendSigned16(bytes, x);
        };

        std::vector<std::byte> largeReferencePayload;
        constexpr char rawEditorId[] = "RawWorld";
        AppendSubrecord(
            largeReferencePayload,
            "EDID",
            std::as_bytes(std::span(rawEditorId, std::size(rawEditorId))));

        std::vector<std::byte> firstRnam;
        appendSigned16(firstRnam, -14);
        appendSigned16(firstRnam, 2);
        AppendU32(firstRnam, 3u);
        appendLargeReferenceEntry(firstRnam, 0x12345678u, -15, 3);
        appendLargeReferenceEntry(firstRnam, 0x87654321u, 7, -8);
        appendLargeReferenceEntry(firstRnam, 0x12345678u, 4, 5);
        AppendSubrecord(largeReferencePayload, "RNAM", firstRnam);

        std::vector<std::byte> duplicateGridRnam;
        appendSigned16(duplicateGridRnam, -14);
        appendSigned16(duplicateGridRnam, 2);
        AppendU32(duplicateGridRnam, 1u);
        appendLargeReferenceEntry(
            duplicateGridRnam,
            0x12345678u,
            -15,
            3);
        AppendSubrecord(
            largeReferencePayload,
            "RNAM",
            duplicateGridRnam);

        std::vector<std::byte> emptyRnam;
        appendSigned16(emptyRnam, 9);
        appendSigned16(emptyRnam, 10);
        AppendU32(emptyRnam, 0u);
        AppendSubrecord(largeReferencePayload, "RNAM", emptyRnam);

        const auto largeReferences =
            ogc::DecodeWorldspaceLargeReferenceDefinition(
                largeReferencePayload,
                ogc::PluginRecord{
                    0x444C5257u,
                    0x0000003Cu,
                    0x00040000u,
                    0,
                    0,
                },
                4u,
                19u);
        Require(static_cast<bool>(largeReferences), "WRLD RNAM raw decode");
        Require(
            largeReferences.value.rawWorldspaceFormId == 0x3Cu &&
                largeReferences.value.recordFlags == 0x00040000u &&
                largeReferences.value.sourcePluginIndex == 4u &&
                largeReferences.value.sourceRecordIndex == 19u,
            "WRLD RNAM definition provenance");
        Require(
            largeReferences.value.blocks.size() == 3u &&
                largeReferences.value.counters.blocks == 3u &&
                largeReferences.value.counters.references == 4u,
            "WRLD RNAM block and reference counts");
        const auto& firstBlock = largeReferences.value.blocks[0];
        Require(
            firstBlock.gridCell.x == 2 && firstBlock.gridCell.y == -14 &&
                firstBlock.sourceSubrecordIndex == 1u &&
                firstBlock.sourceRnamIndex == 0u &&
                !firstBlock.duplicateGridCell,
            "WRLD RNAM signed grid coordinates and source ordinal");
        Require(
            firstBlock.entries.size() == 3u &&
                firstBlock.entries[0].referenceFormId == 0x12345678u &&
                firstBlock.entries[0].containingCell.x == 3 &&
                firstBlock.entries[0].containingCell.y == -15 &&
                firstBlock.entries[0].sourceEntryIndex == 0u &&
                !firstBlock.entries[0].duplicateReferenceFormId &&
                !firstBlock.entries[0].duplicateExactEntry,
            "WRLD RNAM first raw reference");
        Require(
            firstBlock.entries[1].containingCell.x == -8 &&
                firstBlock.entries[1].containingCell.y == 7,
            "WRLD RNAM second signed containing-cell coordinates");
        Require(
            firstBlock.entries[2].duplicateReferenceFormId &&
                !firstBlock.entries[2].duplicateExactEntry,
            "WRLD RNAM repeated FormID with distinct coordinates retained");
        const auto& duplicateBlock = largeReferences.value.blocks[1];
        Require(
            duplicateBlock.duplicateGridCell &&
                duplicateBlock.sourceSubrecordIndex == 2u &&
                duplicateBlock.entries.size() == 1u &&
                duplicateBlock.entries[0].duplicateReferenceFormId &&
                duplicateBlock.entries[0].duplicateExactEntry,
            "WRLD RNAM duplicate block and exact entry retained");
        Require(
            largeReferences.value.blocks[2].entries.empty() &&
                largeReferences.value.counters.duplicateGridBlocks == 1u &&
                largeReferences.value.counters.duplicateReferenceFormIds ==
                    2u &&
                largeReferences.value.counters.duplicateExactEntries == 1u,
            "WRLD RNAM zero count and duplicate counters");

        Require(
            !ogc::DecodeWorldspaceLargeReferenceDefinition(
                {},
                ogc::PluginRecord{ 0x4C4C4543u, 0x3Cu, 0, 0, 0 },
                0u,
                0u),
            "WRLD RNAM decoder rejects non-WRLD records");

        std::vector<std::byte> shortRnamPayload;
        const std::array<std::byte, 7> shortRnam{};
        AppendSubrecord(shortRnamPayload, "RNAM", shortRnam);
        Require(
            !ogc::DecodeWorldspaceLargeReferenceDefinition(
                shortRnamPayload,
                ogc::PluginRecord{ 0x444C5257u, 0x3Cu, 0, 0, 0 },
                0u,
                0u),
            "WRLD short RNAM rejected");

        std::vector<std::byte> wrongCountRnam;
        appendSigned16(wrongCountRnam, 0);
        appendSigned16(wrongCountRnam, 0);
        AppendU32(wrongCountRnam, 2u);
        appendLargeReferenceEntry(wrongCountRnam, 0x12345678u, 0, 0);
        std::vector<std::byte> wrongCountPayload;
        AppendSubrecord(wrongCountPayload, "RNAM", wrongCountRnam);
        Require(
            !ogc::DecodeWorldspaceLargeReferenceDefinition(
                wrongCountPayload,
                ogc::PluginRecord{ 0x444C5257u, 0x3Cu, 0, 0, 0 },
                0u,
                0u),
            "WRLD RNAM declared count mismatch rejected");

        std::vector<std::byte> trailingRnam;
        appendSigned16(trailingRnam, 0);
        appendSigned16(trailingRnam, 0);
        AppendU32(trailingRnam, 0u);
        trailingRnam.push_back(std::byte{ 0xAA });
        std::vector<std::byte> trailingPayload;
        AppendSubrecord(trailingPayload, "RNAM", trailingRnam);
        Require(
            !ogc::DecodeWorldspaceLargeReferenceDefinition(
                trailingPayload,
                ogc::PluginRecord{ 0x444C5257u, 0x3Cu, 0, 0, 0 },
                0u,
                0u),
            "WRLD RNAM trailing bytes rejected");
    }

    void TestWaterResolution()
    {
        const std::vector<ogc::WorldspaceWaterNode> worldspaces{
            { 100.0F, {}, 0, false },
            { 200.0F, 0, ogc::kWorldspaceParentUseLandData, true },
            { 300.0F, 1, ogc::kWorldspaceParentUseLandData, true },
            { 400.0F, 0, ogc::kWorldspaceParentUseWaterData, true },
            { 500.0F, {}, ogc::kWorldspaceParentUseLandData, true },
            { 600.0F, 6, ogc::kWorldspaceParentUseLandData, true },
            { 700.0F, 5, ogc::kWorldspaceParentUseLandData, true },
            { {}, {}, 0, false },
        };

        const auto inherited =
            ogc::ResolveWorldspaceDefaultWater(worldspaces, 2);
        Require(
            inherited.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                inherited.waterHeight == 100.0F &&
                inherited.sourceWorldspaceIndex == 0,
            "WRLD UseLandData parent loop");

        const auto waterFlagOnly =
            ogc::ResolveWorldspaceDefaultWater(worldspaces, 3);
        Require(
            waterFlagOnly.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                waterFlagOnly.waterHeight == 400.0F &&
                waterFlagOnly.sourceWorldspaceIndex == 3,
            "WRLD UseWaterData does not drive default-water parent loop");

        Require(
            ogc::ResolveWorldspaceDefaultWater(worldspaces, 4).status ==
                ogc::WaterResolutionStatus::missingParent,
            "WRLD missing used parent reported");
        Require(
            ogc::ResolveWorldspaceDefaultWater(worldspaces, 5).status ==
                ogc::WaterResolutionStatus::parentCycle,
            "WRLD parent cycle reported");
        Require(
            ogc::ResolveWorldspaceDefaultWater(worldspaces, 7).status ==
                ogc::WaterResolutionStatus::missingWorldspaceDefault,
            "WRLD missing default reported");
        Require(
            ogc::ResolveWorldspaceDefaultWater(worldspaces, worldspaces.size())
                    .status == ogc::WaterResolutionStatus::missingWorldspace,
            "WRLD missing start reported");

        constexpr auto noWaterHeight =
            -(std::numeric_limits<float>::max)();
        const auto noWater = ogc::ResolveExteriorCellWater(
            0,
            {},
            worldspaces,
            0);
        Require(
            noWater.status == ogc::WaterResolutionStatus::noWater &&
                noWater.waterHeight == noWaterHeight,
            "CELL without water returns negative NI_INFINITY");
        const auto interior = ogc::ResolveExteriorCellWater(
            ogc::kCellIsInterior | ogc::kCellHasWater,
            25.0F,
            worldspaces,
            0);
        Require(
            interior.status == ogc::WaterResolutionStatus::interior &&
                interior.waterHeight == noWaterHeight,
            "interior CELL returns negative NI_INFINITY");

        const auto direct = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            25.0F,
            worldspaces,
            2);
        Require(
            direct.status == ogc::WaterResolutionStatus::resolvedCell &&
                direct.waterHeight == 25.0F &&
                !direct.sourceWorldspaceIndex,
            "CELL finite XCLW wins");
        Require(
            std::bit_cast<std::uint32_t>(ogc::kCellWaterDefaultThreshold) ==
                0x4F000000u,
            "CELL fallback threshold float bits");
        const auto thresholdFallback = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            ogc::kCellWaterDefaultThreshold,
            worldspaces,
            2);
        Require(
            thresholdFallback.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                thresholdFallback.waterHeight == 100.0F &&
                thresholdFallback.sourceWorldspaceIndex == 0,
            "CELL threshold falls back through WRLD parent");
        const auto absentFallback = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            {},
            worldspaces,
            3);
        Require(
            absentFallback.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                absentFallback.waterHeight == 400.0F,
            "CELL missing XCLW falls back to WRLD");
        const auto maximumFallback = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            (std::numeric_limits<float>::max)(),
            worldspaces,
            0);
        Require(
            maximumFallback.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                maximumFallback.waterHeight == 100.0F,
            "CELL maximum-float Default XCLW falls back to WRLD");
        const auto nanFallback = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            std::numeric_limits<float>::quiet_NaN(),
            worldspaces,
            0);
        Require(
            nanFallback.status ==
                ogc::WaterResolutionStatus::resolvedWorldspace &&
                nanFallback.waterHeight == 100.0F,
            "CELL NaN XCLW fails less-than and falls back");
        Require(
            ogc::ResolveExteriorCellWater(
                {}, {}, worldspaces, 0).status ==
                ogc::WaterResolutionStatus::missingCellFlags,
            "CELL missing flags reported");
        const auto missingCellWorldspace = ogc::ResolveExteriorCellWater(
            ogc::kCellHasWater,
            {},
            worldspaces,
            {});
        Require(
            missingCellWorldspace.status ==
                ogc::WaterResolutionStatus::missingWorldspace &&
                missingCellWorldspace.waterHeight == noWaterHeight,
            "CELL missing fallback WRLD reported");
    }

    void TestGrassCacheFilename()
    {
        const auto observed =
            ogc::BuildGrassCacheFilename("Tamriel", 2, -14);
        Require(static_cast<bool>(observed), "CGID filename observed build");
        Require(
            observed.filename == "Tamrielx0002y-014.cgid",
            "CGID filename observed formatting");

        const auto signedMinimumWidth =
            ogc::BuildGrassCacheFilename("World", -2, 0);
        Require(
            static_cast<bool>(signedMinimumWidth) &&
                signedMinimumWidth.filename == "Worldx-002y0000.cgid",
            "CGID filename signed minimum width");
        const auto wider =
            ogc::BuildGrassCacheFilename("World", 12345, -12345);
        Require(
            static_cast<bool>(wider) &&
                wider.filename == "Worldx12345y-12345.cgid",
            "CGID filename wider coordinates preserved");
        const auto extremes = ogc::BuildGrassCacheFilename(
            "World",
            (std::numeric_limits<std::int32_t>::min)(),
            (std::numeric_limits<std::int32_t>::max)());
        Require(
            static_cast<bool>(extremes) &&
                extremes.filename ==
                    "Worldx-2147483648y2147483647.cgid",
            "CGID filename int32 extremes preserved");

        const auto embeddedDot =
            ogc::BuildGrassCacheFilename("DLC2.Solstheim", 0, 1);
        Require(
            static_cast<bool>(embeddedDot) &&
                embeddedDot.filename ==
                    "DLC2.Solstheimx0000y0001.cgid",
            "CGID filename safe embedded dot");

        for (const std::string_view invalid : {
                 std::string_view{},
                 std::string_view{ "." },
                 std::string_view{ ".." },
                 std::string_view{ "..." },
                 std::string_view{ "../Tamriel" },
                 std::string_view{ "Tamriel\\Child" },
                 std::string_view{ "/Tamriel" },
                 std::string_view{ "C:Tamriel" },
                 std::string_view{ "Tamriel?Cache" },
                 std::string_view{ "Tamriel\nCache" },
             }) {
            const auto rejected =
                ogc::BuildGrassCacheFilename(invalid, 0, 0);
            Require(
                !rejected && rejected.filename.empty() &&
                    !rejected.error.empty(),
                "unsafe CGID filename rejected");
        }

        constexpr char embeddedNullBytes[]{
            'T', 'a', 'm', '\0', 'r', 'i', 'e', 'l'
        };
        const auto embeddedNull = ogc::BuildGrassCacheFilename(
            std::string_view(
                embeddedNullBytes,
                std::size(embeddedNullBytes)),
            0,
            0);
        Require(!embeddedNull, "CGID filename embedded NUL rejected");

        constexpr char deleteByte[]{ 'T', static_cast<char>(0x7F), 'm' };
        Require(
            !ogc::BuildGrassCacheFilename(
                std::string_view(deleteByte, std::size(deleteByte)),
                0,
                0),
            "CGID filename DEL control rejected");
    }

    void TestAssetProviders()
    {
        const auto normalized = ogc::NormalizeGrassModelVirtualPath(
            "Landscape\\Grass/RockGrass01.NIF");
        Require(
            static_cast<bool>(normalized),
            "normalize mixed GRAS model separators");
        Require(
            normalized.path == "meshes/landscape/grass/rockgrass01.nif",
            "normalize GRAS model to folded meshes virtual path");
        const auto alreadyPrefixed = ogc::NormalizeGrassModelVirtualPath(
            "MeShEs\\Landscape\\Grass\\Fern.Nif");
        Require(
            static_cast<bool>(alreadyPrefixed),
            "normalize prefixed GRAS model path");
        Require(
            alreadyPrefixed.path == "meshes/landscape/grass/fern.nif",
            "avoid duplicate meshes prefix");

        Require(
            !ogc::NormalizeGrassModelVirtualPath(""),
            "reject empty GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("/meshes/a.nif"),
            "reject POSIX absolute GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("C:\\meshes\\a.nif"),
            "reject drive-absolute GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("\\\\server\\a.nif"),
            "reject UNC GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("grass//a.nif"),
            "reject empty GRAS model component");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("grass/a.nif/"),
            "reject trailing empty GRAS model component");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("grass/../a.nif"),
            "reject parent traversal in GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("grass/./a.nif"),
            "reject current-directory traversal in GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath(
                std::string("grass/a") + static_cast<char>(0x1F) + ".nif"),
            "reject control byte in GRAS model path");
        Require(
            !ogc::NormalizeGrassModelVirtualPath("meshes"),
            "reject meshes root without asset component");

        const std::vector<std::byte> lowerBytes{
            std::byte{ 0x10 },
            std::byte{ 0x20 },
        };
        const std::vector<std::byte> higherBytes{
            std::byte{ 0xA0 },
            std::byte{ 0xB0 },
            std::byte{ 0xC0 },
        };
        const auto lower = ogc::CreateInMemoryAssetSource(
            "lower memory layer",
            {
                { "meshes/landscape/grass/rock.nif", lowerBytes },
            });
        Require(
            static_cast<bool>(lower),
            "create lower in-memory asset source");
        const auto higher = ogc::CreateInMemoryAssetSource(
            "higher memory layer",
            {
                { "Landscape\\Grass\\ROCK.NIF", higherBytes },
            });
        Require(
            static_cast<bool>(higher),
            "create higher in-memory asset source");
        const std::array<ogc::AssetSourcePtr, 2> ordered{
            higher.source,
            lower.source,
        };
        const auto winning = ogc::ResolveGrassModelAsset(
            "landscape/grass/Rock.nif",
            ordered);
        Require(
            static_cast<bool>(winning),
            "resolve ordered in-memory grass asset");
        Require(winning.bytes == higherBytes, "first asset source wins");
        Require(
            winning.virtualPath == "meshes/landscape/grass/rock.nif",
            "resolved asset retains canonical virtual path");
        Require(
            winning.provenance.kind == ogc::AssetSourceKind::inMemory &&
                winning.provenance.sourceName == "higher memory layer" &&
                winning.provenance.location ==
                    "Landscape\\Grass\\ROCK.NIF",
            "resolved memory asset exposes exact provenance");

        const auto memoryCollision = ogc::CreateInMemoryAssetSource(
            "collision",
            {
                { "meshes/Grass/A.nif", {} },
                { "Meshes\\grass\\a.NIF", {} },
            });
        Require(!memoryCollision, "reject folded in-memory asset collision");
        Require(
            memoryCollision.error.find("collision") != std::string::npos,
            "report in-memory asset collision");

        const auto missing = ogc::ResolveGrassModelAsset(
            "landscape/grass/missing.nif",
            ordered);
        Require(
            missing.status == ogc::AssetReadStatus::notFound &&
                missing.virtualPath ==
                    "meshes/landscape/grass/missing.nif" &&
                missing.error.empty(),
            "ordered resolver distinguishes a clean miss");
        const auto unsafe = ogc::ResolveGrassModelAsset(
            "../outside.nif",
            ordered);
        Require(
            unsafe.status == ogc::AssetReadStatus::error &&
                !unsafe.error.empty(),
            "ordered resolver rejects unsafe model before sources");
        const std::array<ogc::AssetSourcePtr, 2> invalidOrder{
            ogc::AssetSourcePtr{},
            lower.source,
        };
        const auto terminalSourceError = ogc::ResolveGrassModelAsset(
            "landscape/grass/rock.nif",
            invalidOrder);
        Require(
            terminalSourceError.status == ogc::AssetReadStatus::error &&
                !terminalSourceError.error.empty(),
            "ordered resolver does not treat source errors as misses");

        TestDirectory directory;
        const auto loosePath = directory.Path() /
            "MeShEs" / "Landscape" / "Grass" / "Loose.NIF";
        WriteTestBytes(loosePath, higherBytes);
        WriteTestBytes(
            directory.Path() / "Textures" / "ignored.dds",
            lowerBytes);
        const auto loose = ogc::CreateLooseDirectoryAssetSource(
            "loose test root",
            directory.Path());
        Require(
            static_cast<bool>(loose),
            "index case-insensitive loose asset root");
        const std::array<ogc::AssetSourcePtr, 1> looseSources{ loose.source };
        const auto looseResult = ogc::ResolveGrassModelAsset(
            "landscape\\grass\\loose.nif",
            looseSources);
        Require(
            static_cast<bool>(looseResult),
            "resolve mixed-case loose grass asset");
        Require(looseResult.bytes == higherBytes, "read loose asset bytes");
        Require(
            looseResult.provenance.kind == ogc::AssetSourceKind::looseFile &&
                looseResult.provenance.sourceName == "loose test root" &&
                looseResult.provenance.location ==
                    "MeShEs/Landscape/Grass/Loose.NIF",
            "resolved loose asset exposes relative provenance");
        const auto ignored = ogc::ResolveGrassModelAsset(
            "textures/ignored.dds",
            looseSources);
        Require(
            ignored.status == ogc::AssetReadStatus::notFound,
            "loose grass source indexes only direct meshes tree");

#if defined(__linux__)
        WriteTestBytes(
            directory.Path() / "meshes" / "LANDSCAPE" / "grass" /
                "LOOSE.nif",
            lowerBytes);
        const auto looseCollision = ogc::CreateLooseDirectoryAssetSource(
            "loose collision root",
            directory.Path());
        Require(
            !looseCollision,
            "reject case-insensitive loose asset collision on Linux");
        Require(
            looseCollision.error.find("collision") != std::string::npos,
            "report loose asset collision paths");
#endif

        const auto invalidRoot = ogc::CreateLooseDirectoryAssetSource(
            "missing root",
            directory.Path() / "does-not-exist");
        Require(!invalidRoot, "reject missing loose asset root");
    }

    struct SyntheticBsaEntry
    {
        std::string name;
        std::vector<std::byte> decodedBytes;
        bool compressed{};
    };

    std::vector<std::byte> BuildSyntheticSseBsa(
        std::span<const SyntheticBsaEntry> entries,
        bool defaultCompressed,
        bool embeddedNames)
    {
        constexpr std::string_view folder = "Meshes\\Landscape\\Grass";
        constexpr std::array<unsigned char, 42> compressedFrame{
            0x04, 0x22, 0x4D, 0x18, 0x60, 0x40, 0x82, 0x1B, 0x00, 0x00,
            0x80, 0x63, 0x6F, 0x6D, 0x70, 0x72, 0x65, 0x73, 0x73, 0x65,
            0x64, 0x20, 0x67, 0x72, 0x61, 0x73, 0x73, 0x20, 0x6D, 0x65,
            0x73, 0x68, 0x20, 0x62, 0x79, 0x74, 0x65, 0x73, 0x00, 0x00,
            0x00, 0x00,
        };
        const std::vector<std::byte> compressedDecoded{
            std::byte{ 'c' }, std::byte{ 'o' }, std::byte{ 'm' },
            std::byte{ 'p' }, std::byte{ 'r' }, std::byte{ 'e' },
            std::byte{ 's' }, std::byte{ 's' }, std::byte{ 'e' },
            std::byte{ 'd' }, std::byte{ ' ' }, std::byte{ 'g' },
            std::byte{ 'r' }, std::byte{ 'a' }, std::byte{ 's' },
            std::byte{ 's' }, std::byte{ ' ' }, std::byte{ 'm' },
            std::byte{ 'e' }, std::byte{ 's' }, std::byte{ 'h' },
            std::byte{ ' ' }, std::byte{ 'b' }, std::byte{ 'y' },
            std::byte{ 't' }, std::byte{ 'e' }, std::byte{ 's' },
        };

        Require(!entries.empty(), "synthetic BSA has at least one entry");
        Require(entries.size() <= 0xFFFFFFFFu, "synthetic BSA entry count fits");
        Require(folder.size() + 1u <= 0xFFu, "synthetic BSA folder fits");

        std::vector<std::vector<std::byte>> storedEntries;
        std::uint32_t fileNameBytes = 0;
        for (const auto& entry : entries) {
            Require(!entry.name.empty(), "synthetic BSA name is nonempty");
            Require(
                entry.name.size() + 1u <= 0xFFFFFFFFu - fileNameBytes,
                "synthetic BSA filename table fits");
            fileNameBytes += static_cast<std::uint32_t>(entry.name.size() + 1u);

            std::vector<std::byte> stored;
            if (embeddedNames) {
                const std::string embedded =
                    std::string(folder) + "\\" + entry.name + '\0';
                Require(
                    embedded.size() <= 0xFFu,
                    "synthetic embedded BSA name fits byte length");
                stored.push_back(static_cast<std::byte>(embedded.size()));
                stored.insert(
                    stored.end(),
                    reinterpret_cast<const std::byte*>(embedded.data()),
                    reinterpret_cast<const std::byte*>(
                        embedded.data() + embedded.size()));
            }
            if (entry.compressed) {
                Require(
                    entry.decodedBytes == compressedDecoded,
                    "synthetic compressed entry uses pinned LZ4 frame payload");
                AppendU32(
                    stored,
                    static_cast<std::uint32_t>(entry.decodedBytes.size()));
                for (const auto byte : compressedFrame) {
                    stored.push_back(static_cast<std::byte>(byte));
                }
            } else {
                stored.insert(
                    stored.end(),
                    entry.decodedBytes.begin(),
                    entry.decodedBytes.end());
            }
            storedEntries.push_back(std::move(stored));
        }

        constexpr std::uint32_t headerSize = 36;
        constexpr std::uint32_t folderRecordSize = 24;
        const auto folderNameBytes = static_cast<std::uint32_t>(folder.size() + 1u);
        const auto metadataSize = headerSize + folderRecordSize + 1u +
            folderNameBytes +
            static_cast<std::uint32_t>(entries.size() * 16u) + fileNameBytes;

        std::vector<std::byte> bytes;
        bytes.push_back(std::byte{ 'B' });
        bytes.push_back(std::byte{ 'S' });
        bytes.push_back(std::byte{ 'A' });
        bytes.push_back(std::byte{ 0 });
        AppendU32(bytes, 105);
        AppendU32(bytes, headerSize);
        std::uint32_t flags = 0x1u | 0x2u;
        if (defaultCompressed) {
            flags |= 0x4u;
        }
        if (embeddedNames) {
            flags |= 0x100u;
        }
        AppendU32(bytes, flags);
        AppendU32(bytes, 1);
        AppendU32(bytes, static_cast<std::uint32_t>(entries.size()));
        AppendU32(bytes, folderNameBytes);
        AppendU32(bytes, fileNameBytes);
        AppendU32(bytes, 0x1u);

        AppendU64(bytes, 0);
        AppendU32(bytes, static_cast<std::uint32_t>(entries.size()));
        AppendU32(bytes, 0);
        AppendU64(bytes, headerSize + folderRecordSize + fileNameBytes);

        bytes.push_back(static_cast<std::byte>(folderNameBytes));
        bytes.insert(
            bytes.end(),
            reinterpret_cast<const std::byte*>(folder.data()),
            reinterpret_cast<const std::byte*>(folder.data() + folder.size()));
        bytes.push_back(std::byte{ 0 });

        std::uint32_t dataOffset = metadataSize;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            AppendU64(bytes, 0);
            const bool flip = entries[index].compressed != defaultCompressed;
            const auto storedSize = static_cast<std::uint32_t>(
                storedEntries[index].size());
            AppendU32(bytes, storedSize | (flip ? 0x40000000u : 0u));
            AppendU32(bytes, dataOffset);
            dataOffset += storedSize;
        }
        for (const auto& entry : entries) {
            bytes.insert(
                bytes.end(),
                reinterpret_cast<const std::byte*>(entry.name.data()),
                reinterpret_cast<const std::byte*>(
                    entry.name.data() + entry.name.size()));
            bytes.push_back(std::byte{ 0 });
        }
        Require(bytes.size() == metadataSize, "synthetic BSA metadata size");
        for (const auto& stored : storedEntries) {
            bytes.insert(bytes.end(), stored.begin(), stored.end());
        }
        return bytes;
    }

    void TestSseBsaAssetProvider()
    {
        const std::vector<std::byte> looseBytes{
            std::byte{ 0x10 },
            std::byte{ 0x20 },
            std::byte{ 0x30 },
        };
        const std::vector<std::byte> compressedBytes{
            std::byte{ 'c' }, std::byte{ 'o' }, std::byte{ 'm' },
            std::byte{ 'p' }, std::byte{ 'r' }, std::byte{ 'e' },
            std::byte{ 's' }, std::byte{ 's' }, std::byte{ 'e' },
            std::byte{ 'd' }, std::byte{ ' ' }, std::byte{ 'g' },
            std::byte{ 'r' }, std::byte{ 'a' }, std::byte{ 's' },
            std::byte{ 's' }, std::byte{ ' ' }, std::byte{ 'm' },
            std::byte{ 'e' }, std::byte{ 's' }, std::byte{ 'h' },
            std::byte{ ' ' }, std::byte{ 'b' }, std::byte{ 'y' },
            std::byte{ 't' }, std::byte{ 'e' }, std::byte{ 's' },
        };
        const std::array entries{
            SyntheticBsaEntry{ "CaseTest.NIF", looseBytes, false },
            SyntheticBsaEntry{ "Compressed.NIF", compressedBytes, true },
        };
        const auto archiveBytes = BuildSyntheticSseBsa(
            entries,
            true,
            true);

        TestDirectory directory;
        const auto archivePath = directory.Path() / "Synthetic Meshes.bsa";
        WriteTestBytes(archivePath, archiveBytes);
        const auto source = ogc::CreateSseBsaAssetSource(
            "synthetic BSA",
            archivePath);
        Require(static_cast<bool>(source), "index synthetic SSE BSA v105");
        const std::array<ogc::AssetSourcePtr, 1> sources{ source.source };

        const auto uncompressed = ogc::ResolveGrassModelAsset(
            "LANDSCAPE\\GRASS\\casetest.nif",
            sources);
        Require(
            static_cast<bool>(uncompressed),
            "resolve BSA asset case-insensitively");
        Require(
            uncompressed.bytes == looseBytes,
            "read flipped-uncompressed BSA entry with embedded name");
        Require(
            uncompressed.provenance.kind ==
                    ogc::AssetSourceKind::bsaArchive &&
                uncompressed.provenance.sourceName == "synthetic BSA" &&
                uncompressed.provenance.location.find("Synthetic Meshes.bsa::") !=
                    std::string::npos,
            "BSA result exposes archive and entry provenance");

        const auto compressed = ogc::ResolveGrassModelAsset(
            "meshes/landscape/grass/compressed.nif",
            sources);
        if (ogc::IsSseBsaLz4FrameSupported()) {
            Require(
                static_cast<bool>(compressed) &&
                    compressed.bytes == compressedBytes,
                "decode bounded synthetic LZ4-frame BSA entry");
        } else {
            Require(
                compressed.status == ogc::AssetReadStatus::error &&
                    compressed.error.find("liblz4") != std::string::npos,
                "report compressed BSA unsupported without pinned liblz4");
        }

        auto badOffsetBytes = archiveBytes;
        constexpr std::size_t firstFileRecord =
            36u + 24u + 1u + sizeof("Meshes\\Landscape\\Grass");
        StoreU32(
            badOffsetBytes,
            firstFileRecord + 12u,
            0xFFFFFFF0u);
        const auto badOffsetPath = directory.Path() / "BadOffset.bsa";
        WriteTestBytes(badOffsetPath, badOffsetBytes);
        const auto badOffset = ogc::CreateSseBsaAssetSource(
            "bad offset",
            badOffsetPath);
        Require(!badOffset, "reject BSA file-data offset beyond archive");
        Require(
            badOffset.error.find("out of bounds") != std::string::npos,
            "report malformed BSA file-data bounds");

        auto wrongVersionBytes = archiveBytes;
        StoreU32(wrongVersionBytes, 4, 104);
        const auto wrongVersionPath = directory.Path() / "WrongVersion.bsa";
        WriteTestBytes(wrongVersionPath, wrongVersionBytes);
        Require(
            !ogc::CreateSseBsaAssetSource(
                "wrong version",
                wrongVersionPath),
            "reject non-SSE BSA version");

        const std::array collisionEntries{
            SyntheticBsaEntry{ "Collision.NIF", looseBytes, false },
            SyntheticBsaEntry{ "collision.nif", compressedBytes, false },
        };
        const auto collisionBytes = BuildSyntheticSseBsa(
            collisionEntries,
            false,
            false);
        const auto collisionPath = directory.Path() / "Collision.bsa";
        WriteTestBytes(collisionPath, collisionBytes);
        const auto collision = ogc::CreateSseBsaAssetSource(
            "collision BSA",
            collisionPath);
        Require(!collision, "reject case-insensitive named BSA collision");
        Require(
            collision.error.find("collision") != std::string::npos,
            "report both colliding BSA entry paths");
    }

    void TestGrassDensityGrid()
    {
        const auto range32 = ogc::BuildGrassCandidateGrid(128, 32.0F, 20);
        Require(range32.dimension == 8, "position range 32 grid dimension");
        Require(range32.halfCellWidth == 16.0F, "range 32 half-cell width");
        Require(range32.cellWidth == 32.0F, "range 32 cell width");

        const auto range30 = ogc::BuildGrassCandidateGrid(128, 30.0F, 20);
        Require(range30.dimension == 8, "position range 30 grid dimension");

        const auto range40 = ogc::BuildGrassCandidateGrid(128, 40.0F, 20);
        Require(range40.dimension == 6, "position range 40 grid dimension");
        Require(
            std::bit_cast<std::uint32_t>(range40.halfCellWidth) == 0x41AAAAABu,
            "range 40 half-cell float rounding");
        Require(
            std::bit_cast<std::uint32_t>(range40.cellWidth) == 0x422AAAABu,
            "range 40 cell float rounding");

        for (const float positionRange : { 30.0F, 32.0F, 40.0F }) {
            Require(
                ogc::BuildGrassCandidateGrid(128, positionRange, 50)
                        .dimension == 5,
                "iMinGrassSize 50 caps candidate grid");
        }
        Require(
            ogc::BuildGrassCandidateGrid(128, 0.0F, 20).dimension == 0,
            "zero position range disables candidate grid");
        Require(
            ogc::BuildGrassCandidateGrid(
                128,
                std::ldexp(1.0F, -24),
                20).dimension == 0,
            "finite position range with unrepresentable dimension is rejected");
        Require(
            ogc::BuildGrassCandidateGrid(
                128,
                (std::numeric_limits<float>::denorm_min)(),
                20).dimension == 0,
            "position range producing infinite dimension is rejected");

        Require(
            ogc::ComputeGrassBlockCell(2) == 0,
            "positive cell truncates to twelve-cell block");
        Require(
            ogc::ComputeGrassBlockCell(-14) == -12,
            "negative cell truncates toward zero to twelve-cell block");
        Require(
            ogc::ComputeGrassBlockCell(-11) == 0,
            "negative partial block uses signed truncation toward zero");
        const auto blockOrigin = ogc::ComputeGrassBlockOrigin({ 2, -14 });
        Require(
            blockOrigin == std::array<float, 2>{ 0.0F, -49152.0F },
            "captured grass block origin");
        Require(
            ogc::RebaseGrassCandidate(
                { 8416.0F, -57172.0F },
                blockOrigin) ==
                std::array<float, 2>{ 8416.0F, -8020.0F },
            "captured candidate-to-packed coordinate rebase");

        const auto firstVertex =
            ogc::ComputeLandscapeAlphaVertexWorldPosition(
                { 2, -14 },
                0,
                18);
        Require(
            firstVertex ==
                std::optional<std::array<float, 2>>{
                    std::array<float, 2>{ 8320.0F, -57216.0F } },
            "captured first LAND alpha vertex world position");
        Require(
            !ogc::ComputeLandscapeAlphaVertexWorldPosition(
                { 2, -14 },
                4,
                18),
            "LAND alpha vertex rejects invalid quadrant");
        Require(
            !ogc::ComputeLandscapeAlphaVertexWorldPosition(
                { 2, -14 },
                0,
                289),
            "LAND alpha vertex rejects invalid position");
        Require(
            ogc::ComputeExteriorCellCoordinates({ 8416.0F, -57172.0F }) ==
                std::optional<std::array<std::int32_t, 2>>{
                    std::array<std::int32_t, 2>{ 2, -14 } },
            "captured world position resolves to exterior cell");
        Require(
            ogc::ComputeExteriorCellCoordinate(-1.0F) == -1,
            "negative partial world cell floors away from zero");
        Require(
            ogc::ComputeExteriorCellCoordinate(-4096.0F) == -1,
            "negative exact world cell boundary");
        Require(
            ogc::ComputeExteriorCellCoordinate(-4096.5F) == -2,
            "negative world position below cell boundary");
        Require(
            ogc::ComputeExteriorCellCoordinate(4095.99F) == 0 &&
                ogc::ComputeExteriorCellCoordinate(4096.0F) == 1,
            "positive exterior cell boundary");
        Require(
            !ogc::ComputeExteriorCellCoordinate(
                std::numeric_limits<float>::quiet_NaN()),
            "nonfinite exterior cell coordinate is rejected");

        const auto surfaceDescriptor =
            ogc::BuildLandscapeGrassDescriptor(
                { 2, -14 },
                { 8416.0F, -57172.0F });
        Require(surfaceDescriptor.has_value(), "captured LAND descriptor");
        Require(
            surfaceDescriptor->quadrant == 0 &&
                surfaceDescriptor->vertexColumn == 1 &&
                surfaceDescriptor->vertexRow == 1,
            "captured descriptor quadrant and grid square");
        Require(
            surfaceDescriptor->quadrantLocalPosition ==
                    std::array<float, 2>{ 224.0F, 172.0F } &&
                surfaceDescriptor->triangleLocalPosition ==
                    std::array<float, 2>{ 96.0F, 44.0F },
            "captured descriptor local coordinates");
        Require(
            surfaceDescriptor->trianglePositions ==
                    std::array<std::uint16_t, 3>{ 19, 18, 36 } &&
                surfaceDescriptor->selectedPosition == 19,
            "captured descriptor triangle and closest vertex");
        Require(
            ogc::ResolveLandscapeVertexIndex(0, 19) == 35,
            "quadrant-local VNML index maps to global 33x33 vertex");

        const auto diagonalTie = ogc::BuildLandscapeGrassDescriptor(
            { 0, 0 },
            { 64.0F, 64.0F });
        Require(
            diagonalTie &&
                diagonalTie->trianglePositions ==
                    std::array<std::uint16_t, 3>{ 17, 0, 18 } &&
                diagonalTie->selectedPosition == 17,
            "equal-distance vertex tie preserves descriptor order");
        const auto maximumCorner = ogc::BuildLandscapeGrassDescriptor(
            { 0, 0 },
            { 4096.0F, 4096.0F });
        Require(
            maximumCorner && maximumCorner->quadrant == 3 &&
                maximumCorner->vertexColumn == 15 &&
                maximumCorner->vertexRow == 15 &&
                maximumCorner->selectedPosition == 288,
            "inclusive cell maximum belongs to the lower grid square");
        Require(
            ogc::ResolveLandscapeVertexIndex(3, 288) == 1088,
            "quadrant maximum maps to final global VNML vertex");
        Require(
            !ogc::BuildLandscapeGrassDescriptor(
                { 0, 0 },
                { 4096.25F, 0.0F }) &&
                !ogc::ResolveLandscapeVertexIndex(4, 0) &&
                !ogc::ResolveLandscapeVertexIndex(0, 289),
            "LAND descriptor and vertex mapping reject invalid domains");

        std::array<std::uint8_t, ogc::kLandscapeVertexCount * 3> normals{};
        constexpr std::size_t kCapturedNormalOffset = 35 * 3;
        normals[kCapturedNormalOffset] = static_cast<std::uint8_t>(-5);
        normals[kCapturedNormalOffset + 1] = 5;
        normals[kCapturedNormalOffset + 2] = 126;
        const auto capturedNormal = ogc::SampleLandscapeGrassNormal(
            normals,
            { 2, -14 },
            { 8416.0F, -57172.0F });
        Require(capturedNormal.has_value(), "captured VNML normal sample");
        Require(
            *capturedNormal == std::array<float, 3>{
                -0.0396201983F,
                0.0396201983F,
                0.998429F },
            "captured VNML normal is bit-exact");
        Require(
            std::abs((*capturedNormal)[0] - -0.0396201983F) < 1.0e-7F &&
                std::abs((*capturedNormal)[1] - 0.0396201983F) < 1.0e-7F &&
                std::abs((*capturedNormal)[2] - 0.998429F) < 1.0e-7F,
            "selected signed VNML vector reproduces captured normal");
        Require(
            ogc::SampleLandscapeGrassNormal(
                {},
                { 0, 0 },
                { 64.0F, 64.0F }) ==
                std::optional<std::array<float, 3>>{
                    std::array<float, 3>{} },
            "zero VNML vector remains a zero engine normal");

        std::array<std::uint8_t, ogc::kLandscapeVertexCount * 3> colors{};
        constexpr std::size_t kCapturedColorOffset = 100 * 3;
        colors[kCapturedColorOffset] = 254;
        colors[kCapturedColorOffset + 1] = 254;
        colors[kCapturedColorOffset + 2] = 254;
        const auto capturedColor = ogc::SampleLandscapeGrassColor(
            colors,
            { 2, -14 },
            { 8264.0F, -57020.0F });
        const float capturedColorChannel =
            254.0F * ogc::kLandscapeColorScale;
        Require(
            capturedColor ==
                std::optional<std::array<float, 4>>{
                    std::array<float, 4>{
                        capturedColorChannel,
                        capturedColorChannel,
                        capturedColorChannel,
                        1.0F } },
            "selected unsigned VCLR bytes reproduce captured color");
        Require(
            std::bit_cast<std::uint32_t>((*capturedColor)[0]) == 0x3F7EFF00u,
            "VCLR multiplication preserves captured float operation order");
        ogc::LandscapeRecord colorlessLandscape{};
        Require(
            ogc::SampleLandscapeGrassColor(
                colorlessLandscape,
                { 2, 16 },
                { 10240.0F, 67584.0F }) ==
                std::optional<std::array<float, 4>>{
                    std::array<float, 4>{ 1.0F, 1.0F, 1.0F, 1.0F } },
            "missing VCLR reproduces the loaded opaque-white plane");
        Require(
            !ogc::SampleLandscapeGrassColor(
                colorlessLandscape,
                { 2, 16 },
                { 14337.0F, 67584.0F }),
            "missing VCLR still rejects positions outside the LAND extent");

        ogc::LandscapeRecord firstSurfaceLandscape{};
        firstSurfaceLandscape.heightOffset = 182.0F;
        firstSurfaceLandscape.heightDeltas.emplace();
        firstSurfaceLandscape.heightDeltas->fill(0);
        (*firstSurfaceLandscape.heightDeltas)[35] = 1;
        (*firstSurfaceLandscape.heightDeltas)[66] = -1;
        (*firstSurfaceLandscape.heightDeltas)[68] = 1;
        firstSurfaceLandscape.normals.emplace();
        (*firstSurfaceLandscape.normals)[kCapturedNormalOffset] =
            static_cast<std::uint8_t>(-5);
        (*firstSurfaceLandscape.normals)[kCapturedNormalOffset + 1] = 5;
        (*firstSurfaceLandscape.normals)[kCapturedNormalOffset + 2] = 126;

        const auto firstSurface = ogc::ComposePrimaryLandscapeSurface(
            firstSurfaceLandscape,
            { 2, -14 },
            { 8416.0F, -57172.0F });
        Require(
            static_cast<bool>(firstSurface),
            "captured primary LAND surface composition");
        Require(
            firstSurface.value.descriptor.trianglePositions ==
                    std::array<std::uint16_t, 3>{ 19, 18, 36 } &&
                firstSurface.value.descriptor.selectedPosition == 19,
            "primary surface retains its single decoded descriptor");
        Require(
            firstSurface.value.height == 1459.25F,
            "captured primary LAND triangle height");
        const std::array<float, 3> expectedFirstSurfaceNormal{
            -0.0396201983F,
            0.0396201983F,
            0.998429F,
        };
        Require(
            firstSurface.value.smoothNormal == expectedFirstSurfaceNormal &&
                firstSurface.value.faceNormal == expectedFirstSurfaceNormal,
            "selected VNML supplies both primary normal outputs");
        Require(
            firstSurface.value.color ==
                    std::array<float, 4>{ 1.0F, 1.0F, 1.0F, 1.0F } &&
                firstSurface.value.usedDefaultColor,
            "missing primary VCLR uses confirmed opaque white");

        // ID 18772 takes the face-normal branch only at world X = 0 in a
        // cell with Y >= 1 (the stale cell-Y shadow slot, 0x2AB7B1).
        ogc::LandscapeRecord slopedLandscape{};
        slopedLandscape.heightOffset = 0.0F;
        slopedLandscape.heightDeltas.emplace();
        slopedLandscape.heightDeltas->fill(0);
        for (std::size_t row = 0; row < ogc::kLandscapeSide; ++row) {
            (*slopedLandscape.heightDeltas)[row * ogc::kLandscapeSide + 1] = 1;
        }
        slopedLandscape.normals.emplace();
        for (std::size_t vertex = 0; vertex < ogc::kLandscapeVertexCount; ++vertex) {
            (*slopedLandscape.normals)[vertex * 3 + 2] = 127;
        }
        const auto faceBranch = ogc::ComposePrimaryLandscapeSurface(
            slopedLandscape, { 0, 1 }, { 10.0F, 4101.0F });
        Require(
            static_cast<bool>(faceBranch) &&
                faceBranch.value.usedFaceNormalBranch &&
                std::fabs(faceBranch.value.faceNormal[0] + 0.0623782873F) < 1e-6F &&
                faceBranch.value.faceNormal[1] == 0.0F &&
                std::fabs(faceBranch.value.faceNormal[2] - 0.998052597F) < 1e-6F &&
                faceBranch.value.smoothNormal == faceBranch.value.faceNormal,
            "world X = 0 with cell Y >= 1 uses the triangle face normal");
        const auto negativeY = ogc::ComposePrimaryLandscapeSurface(
            slopedLandscape, { 0, -1 }, { 10.0F, -4091.0F });
        const auto otherX = ogc::ComposePrimaryLandscapeSurface(
            slopedLandscape, { 1, 1 }, { 4106.0F, 4101.0F });
        Require(
            static_cast<bool>(negativeY) && !negativeY.value.usedFaceNormalBranch &&
                negativeY.value.smoothNormal ==
                    std::array<float, 3>{ 0.0F, 0.0F, 1.0F } &&
                static_cast<bool>(otherX) && !otherX.value.usedFaceNormalBranch,
            "negative cell Y and nonzero world X keep the selected VNML");

        ogc::LandscapeRecord maximumSurfaceLandscape{};
        maximumSurfaceLandscape.heightOffset = 10.0F;
        maximumSurfaceLandscape.heightDeltas.emplace();
        maximumSurfaceLandscape.heightDeltas->fill(0);
        maximumSurfaceLandscape.normals.emplace();
        constexpr std::size_t kMaximumVertex =
            ogc::kLandscapeVertexCount - 1;
        (*maximumSurfaceLandscape.normals)[kMaximumVertex * 3 + 2] = 127;
        (*maximumSurfaceLandscape.normals)[2] = 127;
        maximumSurfaceLandscape.colors.emplace();
        (*maximumSurfaceLandscape.colors)[kMaximumVertex * 3] = 254;
        (*maximumSurfaceLandscape.colors)[kMaximumVertex * 3 + 1] = 1;
        (*maximumSurfaceLandscape.colors)[kMaximumVertex * 3 + 2] = 2;

        const auto maximumSurface = ogc::ComposePrimaryLandscapeSurface(
            maximumSurfaceLandscape,
            { 0, 0 },
            { 4096.0F, 4096.0F });
        Require(
            static_cast<bool>(maximumSurface) &&
                maximumSurface.value.descriptor.quadrant == 3 &&
                maximumSurface.value.descriptor.selectedPosition == 288,
            "inclusive maximum remains on the owning LAND surface");
        Require(
            maximumSurface.value.height == 80.0F &&
                maximumSurface.value.smoothNormal ==
                    std::array<float, 3>{ 0.0F, 0.0F, 1.0F } &&
                maximumSurface.value.faceNormal ==
                    maximumSurface.value.smoothNormal,
            "maximum border composes owning height and selected VNML");
        Require(
            maximumSurface.value.color == std::array<float, 4>{
                254.0F * ogc::kLandscapeColorScale,
                ogc::kLandscapeColorScale,
                2.0F * ogc::kLandscapeColorScale,
                1.0F } &&
                !maximumSurface.value.usedDefaultColor,
            "maximum border selects the final VCLR vertex");

        const auto outsideSurface = ogc::ComposePrimaryLandscapeSurface(
            maximumSurfaceLandscape,
            { 0, 0 },
            { 4096.25F, 0.0F });
        Require(
            !static_cast<bool>(outsideSurface) &&
                outsideSurface.status ==
                    ogc::PrimaryLandscapeSurfaceStatus::
                        kOutsideOwningLand &&
                outsideSurface.error == "position lies outside owning LAND",
            "primary-only surface reports an out-of-owning position");

        const ogc::LandscapeSurfaceCellView owningSurfaceCell{
            { 0, 0 },
            &maximumSurfaceLandscape,
        };
        const std::array<ogc::LandscapeSurfaceCellView, 1> neighborSurfaceCells{
            ogc::LandscapeSurfaceCellView{
                { 1, 0 },
                &maximumSurfaceLandscape,
            },
        };
        const auto neighborSurface = ogc::ResolveFlags5LandscapeNormals(
            owningSurfaceCell,
            neighborSurfaceCells,
            { 4096.25F, 0.0F });
        Require(
            static_cast<bool>(neighborSurface) &&
                neighborSurface.value.usedNeighbor &&
                neighborSurface.value.sourceCellCoordinates ==
                    std::array<std::int32_t, 2>{ 1, 0 } &&
                neighborSurface.value.smoothNormal ==
                    std::array<float, 3>{ 0.0F, 0.0F, 1.0F } &&
                neighborSurface.value.faceNormal ==
                    neighborSurface.value.smoothNormal,
            "neighbor flags-5 normals select the floor-divided LAND");
        const auto owningMaximumNormals =
            ogc::ResolveFlags5LandscapeNormals(
                owningSurfaceCell,
                neighborSurfaceCells,
                { 4096.0F, 4096.0F });
        Require(
            static_cast<bool>(owningMaximumNormals) &&
                !owningMaximumNormals.value.usedNeighbor &&
                owningMaximumNormals.value.sourceCellCoordinates ==
                    std::array<std::int32_t, 2>{ 0, 0 },
            "flags-5 normal resolver preserves inclusive owning maximum");
        const auto missingNeighborSurface =
            ogc::ResolveFlags5LandscapeNormals(
            owningSurfaceCell,
            {},
            { 4096.25F, 0.0F });
        Require(
            !static_cast<bool>(missingNeighborSurface) &&
                missingNeighborSurface.status ==
                    ogc::PrimaryLandscapeSurfaceStatus::
                        kNeighborLandscapeMissing,
            "missing neighboring LAND is reported explicitly");

        {
            // TES colour (0x1402AAE30): three triangle vertices blended with
            // fmodf(world, 128) / 128, which is negative west/south of 0.
            ogc::LandscapeRecord gradient{};
            gradient.colors.emplace();
            for (std::size_t row = 0; row < 33; ++row) {
                for (std::size_t column = 0; column < 33; ++column) {
                    const auto index = (row * 33 + column) * 3;
                    (*gradient.colors)[index] =
                        static_cast<std::uint8_t>(column * 4);
                    (*gradient.colors)[index + 1] =
                        static_cast<std::uint8_t>(row * 4);
                    (*gradient.colors)[index + 2] = 50;
                }
            }
            constexpr float kScale = 0.003921568859368563F;
            const auto channel = [&](std::size_t column, std::size_t row,
                                     std::size_t c) {
                return static_cast<float>(
                    (*gradient.colors)[(row * 33 + column) * 3 + c]) * kScale;
            };
            // Cell (-1,-1), local (70, 20): even square, lower triangle,
            // vertices (1,0), (0,0), (1,1).
            const auto negative = ogc::ComposeTesLandscapeColor(
                gradient, { -1, -1 }, { -4026.0F, -4076.0F });
            const float fx = -58.0F * 0.0078125F;
            const float fy = -108.0F * 0.0078125F;
            bool negativeMatches = negative.has_value();
            for (std::size_t c = 0; negativeMatches && c < 3; ++c) {
                const float expected =
                    (channel(1, 0, c) * fx + (1.0F - fx) * channel(0, 0, c)) *
                        (1.0F - fy) +
                    channel(1, 1, c) * fy;
                negativeMatches = std::bit_cast<std::uint32_t>(
                    (*negative)[c]) == std::bit_cast<std::uint32_t>(expected);
            }
            Require(
                negativeMatches && (*negative)[0] < 0.0F,
                "TES colour keeps fmodf's sign for negative coordinates");
            // Cell (0,0), local (300, 200): vertex square (2,1) is odd;
            // 44 + 72 <= 128 keeps the lower triangle: (2,1), (3,1), (2,2).
            const auto positive = ogc::ComposeTesLandscapeColor(
                gradient, { 0, 0 }, { 300.0F, 200.0F });
            const float px = 44.0F * 0.0078125F;
            const float py = 72.0F * 0.0078125F;
            bool positiveMatches = positive.has_value();
            for (std::size_t c = 0; positiveMatches && c < 3; ++c) {
                const float expected =
                    (channel(2, 1, c) * (1.0F - px) + channel(3, 1, c) * px) *
                        (1.0F - py) +
                    channel(2, 2, c) * py;
                positiveMatches = std::bit_cast<std::uint32_t>(
                    (*positive)[c]) == std::bit_cast<std::uint32_t>(expected);
            }
            Require(
                positiveMatches,
                "TES colour blends the odd square's lower triangle");
            Require(
                ogc::ComposeTesLandscapeColor(
                    ogc::LandscapeRecord{}, { 0, 0 }, { 300.0F, 200.0F }) ==
                    std::optional<std::array<float, 4>>{
                        std::array<float, 4>{ 1.0F, 1.0F, 1.0F, 1.0F } },
                "TES colour without VCLR is white");
        }

        ogc::LandscapeRecord missingHeightSurface{};
        missingHeightSurface.normals.emplace();
        const auto missingHeight = ogc::ComposePrimaryLandscapeSurface(
            missingHeightSurface,
            { 0, 0 },
            { 0.0F, 0.0F });
        Require(
            !static_cast<bool>(missingHeight) &&
                missingHeight.status ==
                    ogc::PrimaryLandscapeSurfaceStatus::kMissingHeightData &&
                missingHeight.error == "LAND record has no VHGT data",
            "primary surface reports missing VHGT explicitly");

        auto missingNormalSurface = maximumSurfaceLandscape;
        missingNormalSurface.normals.reset();
        const auto missingNormal = ogc::ComposePrimaryLandscapeSurface(
            missingNormalSurface,
            { 0, 0 },
            { 0.0F, 0.0F });
        Require(
            !static_cast<bool>(missingNormal) &&
                missingNormal.status ==
                    ogc::PrimaryLandscapeSurfaceStatus::kMissingNormalData &&
                missingNormal.error == "LAND record has no VNML data",
            "primary surface reports missing VNML explicitly");

        const auto patches = ogc::BuildGrassPatchAnchors(
            { 2, -14 },
            1,
            128);
        Require(patches.has_value(), "captured grass patch traversal");
        Require(patches->size() == 256, "one cell has 256 grass patches");
        Require(
            (*patches)[0].quadrant == 0 &&
                (*patches)[0].landscapePosition == 18 &&
                (*patches)[0].worldBase ==
                    std::array<float, 2>{ 8192.0F, -57344.0F },
            "captured first grass patch anchor");
        Require(
            (*patches)[1].landscapePosition == 52 &&
                (*patches)[1].worldBase ==
                    std::array<float, 2>{ 8192.0F, -57088.0F },
            "grass patch traversal advances Y in the inner loop");
        Require(
            (*patches)[8].landscapePosition == 20 &&
                (*patches)[8].worldBase ==
                    std::array<float, 2>{ 8448.0F, -57344.0F },
            "grass patch traversal advances X in the outer loop");
        Require(
            patches->back().quadrant == 3 &&
                patches->back().worldBase ==
                    std::array<float, 2>{ 12032.0F, -53504.0F },
            "grass patch traversal reaches the final quadrant corner");
        Require(
            !ogc::BuildGrassPatchAnchors({ 2, -14 }, 0, 128),
            "zero grass vertex inset is rejected");
        Require(
            !ogc::BuildGrassPatchAnchors({ 2, -14 }, 16, 128),
            "out-of-range grass vertex inset is rejected");

        constexpr ogc::AlphaLayerBytes alphaLayers{ 10, 20, 30, 40, 50 };
        Require(
            ogc::ComputeDefaultTextureCoverage(alphaLayers) ==
                1.0F - 150.0F * ogc::kTextureByteScale,
            "default texture is one minus five alpha layer bytes");

        std::array<std::uint8_t, ogc::kLandscapeAlphaPlaneSize>
            sampledAlphaPlane{};
        constexpr std::uint8_t kSampleQuadrant = 2;
        constexpr std::uint16_t kSampleCenter = 18;
        constexpr std::uint16_t kSampleLayer = 3;
        for (std::uint16_t row = 0; row < 3; ++row) {
            for (std::uint16_t column = 0; column < 3; ++column) {
                const auto position = static_cast<std::size_t>(
                    row * ogc::kLandscapeAlphaSide + column);
                const auto offset =
                    static_cast<std::size_t>(kSampleQuadrant) *
                        ogc::kLandscapeAlphaCount *
                        ogc::kLandscapeAlphaLayerCount +
                    position * ogc::kLandscapeAlphaLayerCount;
                sampledAlphaPlane[offset] = 10;
                sampledAlphaPlane[offset + 1] = 20;
                sampledAlphaPlane[offset + 2] = 30;
                sampledAlphaPlane[offset + kSampleLayer] =
                    static_cast<std::uint8_t>(position + 1);
                sampledAlphaPlane[offset + 4] = 50;
            }
        }
        Require(
            ogc::SampleLandscapeAlphaGrid(
                sampledAlphaPlane,
                kSampleQuadrant,
                kSampleCenter,
                kSampleLayer) ==
                std::optional<ogc::ByteTextureGrid>{
                    ogc::ByteTextureGrid{ 1, 2, 3, 18, 19, 20, 35, 36, 37 } },
            "LAND alpha 3x3 grid is row-major around the patch center");
        const auto sampledBase = ogc::SampleLandscapeBaseGrid(
            sampledAlphaPlane,
            kSampleQuadrant,
            kSampleCenter);
        Require(sampledBase.has_value(), "LAND base 3x3 grid");
        Require(
            (*sampledBase)[0] ==
                ogc::ComputeDefaultTextureCoverage({ 10, 20, 30, 1, 50 }) &&
            (*sampledBase)[8] ==
                ogc::ComputeDefaultTextureCoverage({ 10, 20, 30, 37, 50 }),
            "LAND base grid uses the first five runtime alpha channels");
        Require(
            !ogc::SampleLandscapeAlphaGrid(
                sampledAlphaPlane,
                kSampleQuadrant,
                0,
                kSampleLayer) &&
            !ogc::SampleLandscapeBaseGrid(
                std::span<const std::uint8_t>(sampledAlphaPlane).first(8),
                kSampleQuadrant,
                kSampleCenter),
            "LAND 3x3 grid rejects edges and incomplete planes");

        constexpr ogc::GrassDensityGrid capturedMask{
            0.0F, 0.0F, 0.4F,
            0.0F, 0.4F, 0.4F,
            0.0F, 0.0F, 0.4F,
        };
        Require(
            ogc::SampleGrassDensity(capturedMask, 2.0F, 2.0F) == 0.4F,
            "grass density grid corner");
        Require(
            ogc::SampleGrassDensity(capturedMask, 1.5F, 0.5F) == 0.3F,
            "grass density grid bilinear sample");
        Require(
            ogc::SampleGrassDensity(capturedMask, -1.0F, 3.0F) == 0.0F,
            "grass density grid clamps bounds");

        // Tamriel (-9,28) RockGrassWater01 column 4 row 3 of an 8x8 grid:
        // the engine's explicit corner weights give 0.0468749963 (threshold
        // 1535); std::lerp gave exactly 0.046875 (threshold 1536) and accepted
        // a density draw of 1535 that the engine rejects.
        // Grass density 20 scales to 20 * 0.01F = 0.199999988F.
        constexpr float active = 20.0F * ogc::kGrassDensityScale;
        constexpr ogc::GrassDensityGrid tamrielMask{
            0.0F, active, active,
            0.0F, 0.0F, active,
            0.0F, active, active,
        };
        Require(
            static_cast<std::int32_t>(
                ogc::SampleGrassDensity(tamrielMask, 1.125F, 0.875F) *
                ogc::kGrassDensityDrawScale) == 1535,
            "grass density sample uses the engine's corner-weight order");

        constexpr ogc::NormalizedTextureGrid normalizedCoverage{
            0.0F, 0.0F, 1.0F,
            0.0F, 1.0F, 1.0F,
            0.0F, 0.0F, 1.0F,
        };
        constexpr float rockDensity = 40.0F * ogc::kGrassDensityScale;
        constexpr ogc::GrassDensityGrid capturedBuilderMask{
            0.0F, 0.0F, rockDensity,
            0.0F, rockDensity, rockDensity,
            0.0F, 0.0F, rockDensity,
        };
        Require(
            ogc::BuildGrassDensityGrid(normalizedCoverage, 40, 0.0F) ==
                capturedBuilderMask,
            "normalized coverage reproduces captured Update.esm density");

        ogc::GrassRandom candidateRandom(0xFFFFFFE4u);
        std::optional<ogc::GrassCandidate2D> capturedCandidate2D;
        const auto rockCandidateGrid = ogc::BuildGrassCandidateGrid(
            128,
            32.0F,
            20);
        for (std::uint32_t column = 0;
             column < rockCandidateGrid.dimension && !capturedCandidate2D;
             ++column) {
            for (std::uint32_t row = 0;
                 row < rockCandidateGrid.dimension && !capturedCandidate2D;
                 ++row) {
                capturedCandidate2D = ogc::EvaluateGrassCandidate2D(
                    ogc::GrassDensityGrid{
                        0.0F, 0.0F, 0.0F,
                        0.0F, 0.0F, 0.0F,
                        0.0F, 0.0F, 0.4F },
                    rockCandidateGrid,
                    { 8192.0F, -57344.0F },
                    { 0.0F, -49152.0F },
                    column,
                    row,
                    candidateRandom);
            }
        }
        Require(capturedCandidate2D.has_value(), "captured 2D candidate passes");
        Require(
            capturedCandidate2D->column == 7 &&
            capturedCandidate2D->row == 5 &&
            capturedCandidate2D->density == 0.13125F &&
            capturedCandidate2D->densityThreshold == 4300 &&
            capturedCandidate2D->densityDraw == 1378 &&
            capturedCandidate2D->positionDraws ==
                std::array<std::uint32_t, 2>{ 355425332u, 1799048638u },
            "candidate density gate and XY draws match the captured prefix");
        Require(
            capturedCandidate2D->packedPosition ==
                std::array<float, 2>{ 8416.0F, -8020.0F } &&
            capturedCandidate2D->worldPosition ==
                std::array<float, 2>{ 8416.0F, -57172.0F },
            "candidate XY jitter and binary16 round trip match the engine");

        {
            // Without an NGIO reject the register-level loop model draws and
            // places exactly like EvaluateGrassCandidate2D.
            constexpr ogc::GrassDensityGrid denseMask{
                0.6F, 0.2F, 0.9F,
                0.4F, 0.8F, 0.1F,
                0.7F, 0.3F, 0.5F,
            };
            const auto grid = ogc::BuildGrassCandidateGrid(128, 32.0F, 6);
            const std::array<float, 2> patchBase{ 69632.0F, 50432.0F };
            const std::array<float, 2> blockOrigin{ 49152.0F, 49152.0F };
            ogc::GrassRandom referenceRandom(204u);
            ogc::GrassRandom modelRandom(204u);
            ogc::GrassEngineLoopState loop;
            ogc::BeginGrassEngineParameter(loop, grid, blockOrigin);
            std::size_t passes = 0;
            bool same = true;
            for (std::uint32_t column = 0; column < grid.dimension; ++column) {
                ogc::BeginGrassEngineColumn(loop, column);
                same = same && loop.columnRows == grid.dimension;
                for (std::uint32_t row = 0; row < loop.columnRows; ++row) {
                    const auto reference = ogc::EvaluateGrassCandidate2D(
                        denseMask, grid, patchBase, blockOrigin, column, row,
                        referenceRandom);
                    auto model = ogc::EvaluateGrassEngineCandidate(
                        loop, denseMask, patchBase, row, modelRandom);
                    same = same && reference.has_value() == model.has_value();
                    if (reference && model) {
                        ++passes;
                        same = same &&
                            reference->densityThreshold ==
                                model->densityThreshold &&
                            reference->positionDraws == model->positionDraws &&
                            reference->packedPosition == model->packedPosition &&
                            reference->worldPosition == model->worldPosition;
                        ogc::RestoreGrassEngineRegisters(loop);
                    }
                }
            }
            Require(
                same && passes > 0 &&
                    referenceRandom.Draw(0xFFFFFFFFu) ==
                        modelRandom.Draw(0xFFFFFFFFu),
                "engine loop model equals the 2D candidate without rejects");

            // An NGIO reject leaves the rejected height in xmm7, its world x
            // in xmm8 and its local y in xmm11. On a column's last row it
            // also leaves edx non-zero, so the next column runs one row, and
            // that column's x centre is built from the stale y.
            // Full density: every candidate passes (threshold 32768).
            constexpr ogc::GrassDensityGrid fullMask{
                1.0F, 1.0F, 1.0F,
                1.0F, 1.0F, 1.0F,
                1.0F, 1.0F, 1.0F,
            };
            ogc::GrassRandom rejectRandom(204u);
            ogc::BeginGrassEngineParameter(loop, grid, blockOrigin);
            std::optional<ogc::GrassCandidate2D> lastRow;
            ogc::BeginGrassEngineColumn(loop, 0);
            for (std::uint32_t row = 0; row < loop.columnRows; ++row) {
                auto candidate = ogc::EvaluateGrassEngineCandidate(
                    loop, fullMask, patchBase, row, rejectRandom);
                if (!candidate) {
                    continue;
                }
                if (row + 1 == loop.columnRows) {
                    lastRow = candidate;
                    ogc::LeaveGrassEngineRegistersAfterNgioReject(
                        loop, *candidate, -16970.0F);
                } else {
                    ogc::RestoreGrassEngineRegisters(loop);
                }
            }
            Require(lastRow.has_value(), "test column's last row passes density");
            Require(
                loop.stale && loop.xmm7 == -16970.0F &&
                    loop.xmm8 == lastRow->worldPosition[0] &&
                    loop.xmm11 == lastRow->packedPosition[1],
                "NGIO reject keeps the rejected candidate's registers");
            ogc::BeginGrassEngineColumn(loop, 1);
            Require(
                loop.columnRows == 1 && loop.columnCorrupted &&
                    loop.columnCentreTerm ==
                        (lastRow->packedPosition[1] +
                         lastRow->packedPosition[1]) * 1.5F,
                "column after a last-row reject runs one row from a stale x centre");
            ogc::RestoreGrassEngineRegisters(loop);
            (void)ogc::EvaluateGrassEngineCandidate(
                loop, fullMask, patchBase, 0, rejectRandom);
            ogc::BeginGrassEngineColumn(loop, 2);
            Require(
                loop.columnRows == grid.dimension && !loop.columnCorrupted,
                "any engine path back to the loop clears the reject effects");
        }

        const auto acceptedTail = ogc::BuildGrassAcceptedInstanceTail(
            { 1.0F, 1.0F, 1.0F },
            { -0.0396201983F, 0.0396201983F, 0.998429006F },
            0.1F,
            0.25F,
            true,
            candidateRandom);
        Require(
            acceptedTail.lightingDraw == 3329281601u &&
            acceptedTail.rotationDraw == 1865719170u &&
            acceptedTail.heightDraw == 3461362447u,
            "accepted tail consumes captured lighting rotation height draws");
        Require(
            ogc::EncodeBinary16(acceptedTail.lighting) == 0x3B4Fu &&
            ogc::EncodeBinary16(acceptedTail.heightVariation) == 0x30E5u,
            "captured lighting and height variation pack exactly");
        constexpr std::array<std::uint16_t, 9> capturedOrientationWords{
            0x3032u, 0x3BEDu, 0xA912u,
            0x285Cu, 0xBBECu, 0x303Fu,
            0x2912u, 0x3BFDu, 0x29B2u,
        };
        for (std::size_t index = 0;
             index < acceptedTail.orientation.size();
             ++index) {
            Require(
                ogc::EncodeBinary16(acceptedTail.orientation[index]) ==
                    capturedOrientationWords[index],
                "captured fit-to-slope orientation packs exactly");
        }

        ogc::GrassRandom packedRandom(0xFFFFFFE4u);
        for (std::size_t draw = 0; draw < 14; ++draw) {
            static_cast<void>(packedRandom.Draw(0x7FFFu));
        }
        static_cast<void>(packedRandom.Draw(0xFFFFFFFFu));
        static_cast<void>(packedRandom.Draw(0xFFFFFFFFu));
        ogc::GrassCandidate2D capturedCandidate{};
        capturedCandidate.packedPosition = { 8416.0F, -8020.0F };
        const auto packedInstance = ogc::BuildGrassPackedInstance(
            capturedCandidate,
            1459.25F,
            { 1.0F, 1.0F, 1.0F },
            { -0.0396201983F, 0.0396201983F, 0.998429006F },
            0.1F,
            0.25F,
            true,
            packedRandom);
        constexpr std::array<std::uint16_t, 16> expectedPackedInstance{
            0x701Cu, 0xEFD5u, 0x65B3u, 0x3B4Fu,
            0x3032u, 0x3BEDu, 0xA912u, 0x285Cu,
            0xBBECu, 0x303Fu, 0x2912u, 0x3BFDu,
            0x29B2u, 0x30E5u, 0x0000u, 0x0000u,
        };
        Require(
            packedInstance.words == expectedPackedInstance,
            "accepted candidate composes the complete captured packed instance");
        Require(
            ogc::ComputeGrassInstanceOrientation(
                { 0.0F, 0.0F, 1.0F }, false, 0u) ==
                std::array<float, 9>{
                    -1.0F, -0.0F, 0.0F,
                    0.0F, 0.0F, -1.0F,
                    0.0F, 1.0F, 0.0F },
            "default orientation uses linear sine and positive-root cosine");
        Require(
            ogc::ComputeGrassInstanceLighting(
                { 2.0F, 2.0F, 2.0F }, 0.0F, 0u) == 0.99F &&
            ogc::ComputeGrassInstanceLighting(
                { -1.0F, -1.0F, -1.0F }, 0.0F, 0u) == 0.0F,
            "instance lighting applies the asymmetric runtime clamp");

        const auto slopeTable = ogc::BuildGrassSlopeTable();
        Require(
            std::bit_cast<std::uint32_t>(slopeTable[0]) == 0x3F800000u &&
            std::bit_cast<std::uint32_t>(slopeTable[1]) == 0x3F7FFB10u &&
            std::bit_cast<std::uint32_t>(slopeTable[56]) == 0x3F45E407u &&
            std::bit_cast<std::uint32_t>(slopeTable[127]) == 0x3C490B57u &&
            std::bit_cast<std::uint32_t>(slopeTable[384]) == 0x3722EEF5u &&
            std::bit_cast<std::uint32_t>(slopeTable[511]) == 0x3F7FFB14u,
            "generated slope table matches the captured runtime bit patterns");
        Require(
            ogc::LookupGrassSlopeCosine(slopeTable, 0) == slopeTable[0] &&
            ogc::LookupGrassSlopeCosine(slopeTable, 40) == slopeTable[56] &&
            ogc::LookupGrassSlopeCosine(slopeTable, 90) == slopeTable[127],
            "slope degrees use the runtime truncated 512-entry lookup");
        Require(
            ogc::EvaluateGrassSlopeConstraint(
                0.998F,
                ogc::LookupGrassSlopeCosine(slopeTable, 40),
                ogc::LookupGrassSlopeCosine(slopeTable, 0)) &&
            !ogc::EvaluateGrassSlopeConstraint(
                0.7F,
                ogc::LookupGrassSlopeCosine(slopeTable, 40),
                ogc::LookupGrassSlopeCosine(slopeTable, 0)),
            "captured normal passes the inclusive 0-to-40-degree slope bounds");

        using HeightMode = ogc::GrassRuntimeHeightMode;
        Require(
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtLeast, 90.0F, 100.0F, 10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtLeast, 89.0F, 100.0F, 10.0F),
            "runtime height mode zero uses the inclusive lower boundary");
        Require(
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtMost, 100.0F, 100.0F, 10.0F) &&
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtMost, 110.0F, 100.0F, 10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtMost, 99.0F, 100.0F, 10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::aboveOnlyAtMost, 111.0F, 100.0F, 10.0F),
            "runtime height mode one accepts the inclusive upper interval");
        Require(
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::belowOnlyAtLeast, 90.0F, 100.0F, 10.0F) &&
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::belowOnlyAtMost, 95.0F, 100.0F, 10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::belowOnlyAtMost, 105.0F, 100.0F, 10.0F),
            "runtime height modes two and three match their lower boundaries");
        Require(
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtLeast,
                110.0F,
                100.0F,
                10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtLeast,
                105.0F,
                100.0F,
                10.0F) &&
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtMost,
                105.0F,
                100.0F,
                10.0F) &&
            !ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtMost,
                111.0F,
                100.0F,
                10.0F),
            "runtime height modes four and five are complementary intervals");
        Require(
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtMostAbove,
                -1000.0F,
                100.0F,
                10.0F) &&
            ogc::EvaluateGrassRuntimeHeightConstraint(
                HeightMode::bothAtMostBelow,
                1000.0F,
                100.0F,
                10.0F),
            "runtime height states six and seven bypass this candidate filter");

        Require(
            ogc::kGrassTextureThresholdKey == "fTexturePctThreshold" &&
            ogc::kGrassTextureThresholdSection == "Grass",
            "grass threshold exposes the exact public INI key and section");
        Require(
            ogc::NormalizeGrassTextureThreshold(
                ogc::kGrassTextureThresholdCompiledDefault) ==
                ogc::kGrassTextureThresholdCompiledDefault,
            "grass threshold preserves the compiled zero default");
        Require(
            ogc::NormalizeGrassTextureThreshold(-0.25F) == 0.0F,
            "grass threshold clamps negative values");
        Require(
            ogc::NormalizeGrassTextureThreshold(1.25F) == 0.9F,
            "grass threshold uses engine over-range fallback");
        Require(
            ogc::NormalizeGrassTextureThreshold(
                std::numeric_limits<float>::quiet_NaN()) == 0.0F,
            "grass threshold maps NaN to zero like maxss");

        constexpr ogc::ByteTextureGrid sparseAlpha{
            25, 25, 25,
            25, 25, 25,
            25, 25, 25,
        };
        Require(
            ogc::BuildGrassDensityGrid(sparseAlpha, 74, 0.0F) ==
                ogc::GrassDensityGrid{},
            "alpha layer requires one sample above hard coverage gate");

        constexpr ogc::ByteTextureGrid fiveActiveSamples{
            127, 128, 128,
            127, 128, 128,
            127, 128, 127,
        };
        constexpr ogc::GrassDensityGrid fiveActiveDensity{
            0.0F, 1.0F, 1.0F,
            0.0F, 1.0F, 1.0F,
            0.0F, 1.0F, 0.0F,
        };
        Require(
            ogc::BuildGrassDensityGrid(fiveActiveSamples, 100, 0.5F) ==
                fiveActiveDensity,
            "byte coverage uses strict truncated threshold and mean gate");

        auto fourActiveSamples = fiveActiveSamples;
        fourActiveSamples[7] = 127;
        Require(
            ogc::BuildGrassDensityGrid(fourActiveSamples, 100, 0.5F) ==
                ogc::GrassDensityGrid{},
            "density grid below mean threshold is cleared");
    }

    class AcceptingSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate& candidate) const override
        {
            ++queries;
            sawExpectedInput = sawExpectedInput ||
                (candidate.runtimeGrassFormId == 0x01000100u &&
                    candidate.grass != nullptr &&
                    *candidate.grass ==
                        ogc::FormKey{ "fixture.esm", 0x100u } &&
                    candidate.minimumSlopeDegrees == 0u &&
                    candidate.maximumSlopeDegrees == 90u &&
                    candidate.waterState == 6u &&
                    candidate.objectBounds &&
                    candidate.objectBounds->minimum ==
                        std::array<std::int16_t, 3>{ -20, -30, -4 } &&
                    candidate.objectBounds->maximum ==
                        std::array<std::int16_t, 3>{ 20, 30, 96 });
            return {
                ogc::GrassSceneQueryStatus::accepted,
                0.0F,
                {},
                false,
                {},
            };
        }

        mutable std::size_t queries{};
        mutable bool sawExpectedInput{};
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class RejectingSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate&) const override
        {
            ++queries;
            return {
                ogc::GrassSceneQueryStatus::rejected,
                0.0F,
                {},
                false,
                {},
            };
        }

        mutable std::size_t queries{};
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class RelocatingSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate& candidate) const override
        {
            if (queries != 0u) {
                observedPersistentFit = observedPersistentFit ||
                    candidate.parameterFitsToSlope;
            }
            ++queries;
            return {
                ogc::GrassSceneQueryStatus::relocated,
                64.0F,
                { 0.0F, 0.0F, 1.0F },
                false,
                {},
            };
        }

        mutable std::size_t queries{};
        mutable bool observedPersistentFit{};
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class FailingSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        explicit FailingSceneQuery(ogc::GrassSceneQueryStatus value) :
            status(value)
        {}

        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate&) const override
        {
            return {
                status,
                0.0F,
                {},
                false,
                "synthetic scene failure",
            };
        }

        ogc::GrassSceneQueryStatus status;
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class NonfiniteSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate&) const override
        {
            return {
                ogc::GrassSceneQueryStatus::relocated,
                std::numeric_limits<float>::quiet_NaN(),
                { 0.0F, 0.0F, 1.0F },
                true,
                {},
            };
        }

        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class InvalidRelocationSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        enum class Mode
        {
            unchangedHeight,
            zeroNormal,
            extremeNormal,
        };

        explicit InvalidRelocationSceneQuery(Mode value) : mode(value) {}

        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate& candidate) const override
        {
            std::array<float, 3> normal{ 0.0F, 0.0F, 0.0F };
            if (mode == Mode::extremeNormal) {
                normal = {
                    (std::numeric_limits<float>::max)(),
                    (std::numeric_limits<float>::max)(),
                    (std::numeric_limits<float>::max)(),
                };
            }
            return {
                ogc::GrassSceneQueryStatus::relocated,
                mode == Mode::unchangedHeight ?
                    candidate.terrainPosition[2] : 64.0F,
                mode == Mode::unchangedHeight ?
                    std::array<float, 3>{ 0.0F, 0.0F, 1.0F } : normal,
                false,
                {},
            };
        }

        Mode mode;
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    class StatefulFitSceneQuery final : public ogc::GrassSceneQuery
    {
    public:
        [[nodiscard]] const ogc::GrassSceneCellIdentity& CellIdentity()
            const noexcept override
        {
            return identity;
        }

        [[nodiscard]] ogc::GrassSceneQueryResult Evaluate(
            const ogc::GrassSceneCandidate& candidate) const override
        {
            const auto current = queries++;
            if (current == 1u) {
                observedPersistentFit = candidate.parameterFitsToSlope;
            }
            return {
                current == 0u ? ogc::GrassSceneQueryStatus::rejected :
                                ogc::GrassSceneQueryStatus::accepted,
                0.0F,
                {},
                current == 0u,
                {},
            };
        }

        mutable std::size_t queries{};
        mutable bool observedPersistentFit{};
        ogc::GrassSceneCellIdentity identity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
    };

    void TestBaseLandCompiler()
    {
        ogc::LandscapeRecord landscape;
        landscape.heightOffset = 0.0F;
        landscape.heightDeltas =
            std::array<std::int8_t, ogc::kLandscapeVertexCount>{};
        std::array<
            std::uint8_t,
            ogc::kLandscapeVertexCount * 3> normals{};
        for (std::size_t position = 0;
             position < ogc::kLandscapeVertexCount;
             ++position) {
            normals[position * 3u + 2u] = 127u;
        }
        landscape.normals = normals;

        const ogc::FormKey denseKey{ "fixture.esm", 0x100u };
        const ogc::FormKey emptyKey{ "fixture.esm", 0x101u };
        ogc::EffectiveLandscapeGrassLinks links;
        for (auto& base : links.baseTextures) {
            base = ogc::ResolvedGrassLinks{ denseKey, emptyKey };
        }

        ogc::GrassRecord denseGrass;
        denseGrass.formId = 0x100u;
        denseGrass.model = "Landscape\\Grass\\Dense.nif";
        denseGrass.data.density = 255u;
        denseGrass.data.minimumSlopeDegrees = 0u;
        denseGrass.data.maximumSlopeDegrees = 90u;
        denseGrass.data.waterState = 6u;
        denseGrass.data.positionRange = 256.0F;
        denseGrass.data.wavePeriod = 60.0F;
        denseGrass.objectBounds = ogc::GrassObjectBounds{
            { -20, -30, -4 },
            { 20, 30, 96 },
        };
        ogc::GrassRecord emptyGrass = denseGrass;
        emptyGrass.formId = 0x101u;
        emptyGrass.model = "Landscape\\Grass\\Empty.nif";
        emptyGrass.data.density = 0u;
        const std::array definitions{
            ogc::BaseLandGrassDefinition{
                denseKey,
                &denseGrass,
                0x01000100u,
            },
            ogc::BaseLandGrassDefinition{
                emptyKey,
                &emptyGrass,
                0x01000101u,
            },
        };
        const ogc::LandscapeSurfaceCellView cell{ { 0, 0 }, &landscape };
        const ogc::WaterResolution noWater{
            ogc::WaterResolutionStatus::noWater,
            -(std::numeric_limits<float>::max)(),
            {},
        };

        const auto compiled = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater);
        Require(static_cast<bool>(compiled), "flat base-LAND cell compiles");
        Require(
            compiled.encounteredGrasses.size() == 2 &&
                compiled.encounteredGrasses[0].key == denseKey &&
                compiled.encounteredGrasses[1].key == emptyKey,
            "base-LAND type insertion precedes candidate acceptance");
        Require(
            compiled.encounteredGrasses[0].runtimeFormId == 0x01000100u &&
                compiled.encounteredGrasses[0].definition.model ==
                    denseGrass.model,
            "base-LAND encounter retains GRAS metadata and runtime FormID");
        Require(
            compiled.parameterBatches.size() == 512u,
            "base-LAND compiler preserves every logical parameter run");
        for (std::size_t anchor = 0; anchor < 256u; ++anchor) {
            Require(
                compiled.parameterBatches[anchor * 2u].packedWords.size() ==
                    ogc::kGrassInstanceHalfwordStride &&
                compiled.parameterBatches[anchor * 2u + 1u].packedWords.empty(),
                "base-LAND logical batches preserve accepted and empty runs");
        }
        Require(
            compiled.counters.anchors == 256u &&
                compiled.counters.parameterRuns == 512u &&
                compiled.counters.candidatesTested == 512u &&
                compiled.counters.candidatesPassingDensity == 256u &&
                compiled.counters.acceptedInstances == 256u,
            "base-LAND compiler reports exact flat-cell work counts");
        Require(
            compiled.counters.waterRejected == 0u &&
                compiled.counters.slopeRejected == 0u &&
                compiled.counters.activeTextureSlots == 256u,
            "flat base-LAND cell has exact selection and constraint counts");

        const auto repeated = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater);
        Require(
            repeated &&
                repeated.parameterBatches[0].packedWords ==
                    compiled.parameterBatches[0].packedWords &&
                repeated.parameterBatches[510].packedWords ==
                    compiled.parameterBatches[510].packedWords,
            "base-LAND cell compilation is deterministic");

        ogc::BaseLandCompileSettings sceneSettings;
        sceneSettings.sceneQueryPolicy =
            ogc::GrassSceneQueryPolicy::requireQuery;
        const ogc::GrassSceneCellIdentity sceneIdentity{
            { "fixture.esm", 0x3Cu },
            { "fixture.esm", 0x9732u },
            { 0, 0 },
        };
        const auto missingRequiredScene = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings);
        Require(
            !missingRequiredScene &&
                missingRequiredScene.status ==
                    ogc::BaseLandCompileStatus::unsupportedScene,
            "required scene mode fails closed without a query");

        AcceptingSceneQuery acceptingScene;
        acceptingScene.identity.coordinates = { 1, 0 };
        const auto mismatchedScene = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &acceptingScene,
            &sceneIdentity);
        Require(
            !mismatchedScene &&
                mismatchedScene.status ==
                    ogc::BaseLandCompileStatus::invalidInput &&
                acceptingScene.queries == 0u,
            "scene query must be bound to the explicit WRLD/CELL coordinates");
        acceptingScene.identity.coordinates = { 0, 0 };
        const auto acceptedByScene = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &acceptingScene,
            &sceneIdentity);
        Require(
            acceptedByScene && acceptingScene.queries == 256u &&
                acceptingScene.sawExpectedInput &&
                acceptedByScene.counters.sceneQueries == 256u &&
                acceptedByScene.counters.sceneAcceptedUnchanged == 256u &&
                acceptedByScene.counters.sceneRejected == 0u &&
                acceptedByScene.counters.sceneRelocated == 0u &&
                acceptedByScene.counters.acceptedInstances == 256u &&
                acceptedByScene.parameterBatches[0].packedWords ==
                    compiled.parameterBatches[0].packedWords,
            "unchanged scene acceptance preserves terrain-only bytes");

        RejectingSceneQuery rejectingScene;
        const auto rejectedByScene = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &rejectingScene,
            &sceneIdentity);
        Require(
            rejectedByScene && rejectingScene.queries == 256u &&
                rejectedByScene.counters.sceneQueries == 256u &&
                rejectedByScene.counters.sceneRejected == 256u &&
                rejectedByScene.counters.acceptedInstances == 0u,
            "collision rejection occurs before accepted-tail packing");

        RelocatingSceneQuery relocatingScene;
        const auto relocatedByScene = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &relocatingScene,
            &sceneIdentity);
        Require(
            relocatedByScene && relocatingScene.queries == 256u &&
                relocatedByScene.counters.sceneQueries == 256u &&
                relocatedByScene.counters.sceneRelocated == 256u &&
                relocatedByScene.counters.acceptedInstances == 256u &&
                relocatedByScene.parameterBatches[0].packedWords[2] ==
                    ogc::EncodeBinary16(64.0F),
            "cliff relocation replaces height before accepted-tail packing");

        FailingSceneQuery unsupportedScene(
            ogc::GrassSceneQueryStatus::unsupported);
        const auto unsupportedSceneResult = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &unsupportedScene,
            &sceneIdentity);
        Require(
            !unsupportedSceneResult &&
                unsupportedSceneResult.status ==
                    ogc::BaseLandCompileStatus::unsupportedScene &&
                unsupportedSceneResult.counters.sceneUnsupported == 1u &&
                unsupportedSceneResult.error == "synthetic scene failure",
            "unsupported scene coverage fails the cell explicitly");

        FailingSceneQuery failedScene(
            ogc::GrassSceneQueryStatus::queryError);
        const auto failedSceneResult = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &failedScene,
            &sceneIdentity);
        Require(
            !failedSceneResult &&
                failedSceneResult.status ==
                    ogc::BaseLandCompileStatus::sceneQueryFailed &&
                failedSceneResult.counters.sceneErrors == 1u,
            "scene query errors remain distinct from unsupported coverage");

        NonfiniteSceneQuery nonfiniteScene;
        const auto nonfiniteSceneResult = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            noWater,
            sceneSettings,
            &nonfiniteScene,
            &sceneIdentity);
        Require(
            !nonfiniteSceneResult &&
                nonfiniteSceneResult.status ==
                    ogc::BaseLandCompileStatus::sceneQueryFailed &&
                nonfiniteSceneResult.counters.sceneErrors == 1u,
            "nonfinite cliff relocation fails closed");

        for (const auto mode : {
                 InvalidRelocationSceneQuery::Mode::unchangedHeight,
                 InvalidRelocationSceneQuery::Mode::zeroNormal,
                 InvalidRelocationSceneQuery::Mode::extremeNormal,
             }) {
            InvalidRelocationSceneQuery invalidRelocation(mode);
            const auto invalidRelocationResult =
                ogc::CompileBaseLandCell(
                    cell,
                    links,
                    definitions,
                    noWater,
                    sceneSettings,
                    &invalidRelocation,
                    &sceneIdentity);
            Require(
                !invalidRelocationResult &&
                    invalidRelocationResult.status ==
                        ogc::BaseLandCompileStatus::sceneQueryFailed &&
                    invalidRelocationResult.counters.sceneErrors == 1u,
                "invalid cliff relocation contract fails closed");
        }

        auto multiCandidateGrass = denseGrass;
        multiCandidateGrass.data.positionRange = 128.0F;
        ogc::EffectiveLandscapeGrassLinks multiCandidateLinks;
        for (auto& base : multiCandidateLinks.baseTextures) {
            base = ogc::ResolvedGrassLinks{ denseKey };
        }
        const std::array multiCandidateDefinitions{
            ogc::BaseLandGrassDefinition{
                denseKey,
                &multiCandidateGrass,
                0x01000100u,
            },
        };
        RelocatingSceneQuery persistentRelocationFit;
        const auto relocationFitState = ogc::CompileBaseLandCell(
            cell,
            multiCandidateLinks,
            multiCandidateDefinitions,
            noWater,
            sceneSettings,
            &persistentRelocationFit,
            &sceneIdentity);
        Require(
            relocationFitState &&
                persistentRelocationFit.observedPersistentFit,
            "successful relocation intrinsically persists fit-to-slope");
        StatefulFitSceneQuery statefulFitScene;
        const auto statefulFit = ogc::CompileBaseLandCell(
            cell,
            multiCandidateLinks,
            multiCandidateDefinitions,
            noWater,
            sceneSettings,
            &statefulFitScene,
            &sceneIdentity);
        Require(
            statefulFit && statefulFitScene.queries == 1024u &&
                statefulFitScene.observedPersistentFit &&
                statefulFit.counters.sceneRejected == 1u &&
                statefulFit.counters.sceneAcceptedUnchanged == 1023u,
            "failed cliff support can persist fit-to-slope within a parameter run");

        Require(
            ogc::CanAppendGrassQuadrantInstances(0u, 8191u),
            "native staging buffer accepts 8191 stride-16 instances");
        Require(
            !ogc::CanAppendGrassQuadrantInstances(8191u, 1u) &&
                !ogc::CanAppendGrassQuadrantInstances(8000u, 192u),
            "native staging buffer atomically rejects 8192 instances");
        Require(
            !ogc::CanAppendGrassQuadrantInstances(0u, 1u, 0u),
            "base-LAND staging rejects a zero stride");

        const std::array missingDefinition{
            definitions.front(),
        };
        const auto missing = ogc::CompileBaseLandCell(
            cell,
            links,
            missingDefinition,
            noWater);
        Require(
            !missing &&
                missing.status ==
                    ogc::BaseLandCompileStatus::missingGrassDefinition &&
                missing.location.grass == emptyKey,
            "base-LAND compiler reports a missing linked GRAS explicitly");

        const ogc::WaterResolution interior{
            ogc::WaterResolutionStatus::interior,
            -(std::numeric_limits<float>::max)(),
            {},
        };
        const auto unsupportedWater = ogc::CompileBaseLandCell(
            cell,
            links,
            definitions,
            interior);
        Require(
            !unsupportedWater &&
                unsupportedWater.status ==
                    ogc::BaseLandCompileStatus::unsupportedWater,
            "base-LAND compiler rejects an interior water context");

        auto missingHeightLandscape = landscape;
        missingHeightLandscape.heightDeltas.reset();
        const auto missingHeight = ogc::CompileBaseLandCell(
            ogc::LandscapeSurfaceCellView{
                { 0, 0 },
                &missingHeightLandscape,
            },
            links,
            definitions,
            noWater);
        Require(
            !missingHeight &&
                missingHeight.status ==
                    ogc::BaseLandCompileStatus::missingHeightData,
            "base-LAND compiler distinguishes missing VHGT");

        auto missingNormalLandscape = landscape;
        missingNormalLandscape.normals.reset();
        const auto missingNormal = ogc::CompileBaseLandCell(
            ogc::LandscapeSurfaceCellView{
                { 0, 0 },
                &missingNormalLandscape,
            },
            links,
            definitions,
            noWater);
        Require(
            !missingNormal &&
                missingNormal.status ==
                    ogc::BaseLandCompileStatus::missingNormalData,
            "base-LAND compiler distinguishes missing VNML");

        auto waterGrass = denseGrass;
        waterGrass.data.waterState = 0u;
        auto zeroGrass = emptyGrass;
        const std::array waterDefinitions{
            ogc::BaseLandGrassDefinition{
                denseKey,
                &waterGrass,
                0x01000100u,
            },
            ogc::BaseLandGrassDefinition{
                emptyKey,
                &zeroGrass,
                0x01000101u,
            },
        };
        const ogc::WaterResolution highWater{
            ogc::WaterResolutionStatus::resolvedCell,
            100.0F,
            {},
        };
        const auto waterRejected = ogc::CompileBaseLandCell(
            cell,
            links,
            waterDefinitions,
            highWater);
        Require(
            waterRejected &&
                waterRejected.counters.waterRejected == 256u &&
                waterRejected.counters.acceptedInstances == 0u,
            "base-LAND water gate rejects before accepted-tail draws");
        AcceptingSceneQuery waterScene;
        const auto waterRejectedBeforeScene = ogc::CompileBaseLandCell(
            cell,
            links,
            waterDefinitions,
            highWater,
            sceneSettings,
            &waterScene,
            &sceneIdentity);
        Require(
            waterRejectedBeforeScene && waterScene.queries == 0u &&
                waterRejectedBeforeScene.counters.sceneQueries == 0u,
            "water-rejected candidates never enter the scene query");

        auto slopeGrass = denseGrass;
        slopeGrass.data.minimumSlopeDegrees = 90u;
        slopeGrass.data.maximumSlopeDegrees = 90u;
        const std::array slopeDefinitions{
            ogc::BaseLandGrassDefinition{
                denseKey,
                &slopeGrass,
                0x01000100u,
            },
            ogc::BaseLandGrassDefinition{
                emptyKey,
                &zeroGrass,
                0x01000101u,
            },
        };
        const auto slopeRejected = ogc::CompileBaseLandCell(
            cell,
            links,
            slopeDefinitions,
            noWater);
        Require(
            slopeRejected &&
                slopeRejected.counters.slopeRejected == 256u &&
                slopeRejected.counters.acceptedInstances == 0u,
            "base-LAND slope gate follows water and precedes accepted tail");
        AcceptingSceneQuery slopeScene;
        const auto slopeRejectedBeforeScene = ogc::CompileBaseLandCell(
            cell,
            links,
            slopeDefinitions,
            noWater,
            sceneSettings,
            &slopeScene,
            &sceneIdentity);
        Require(
            slopeRejectedBeforeScene && slopeScene.queries == 0u &&
                slopeRejectedBeforeScene.counters.sceneQueries == 0u,
            "slope-rejected candidates never enter the scene query");
    }

    void TestLogicalCgidAssembler()
    {
        const ogc::FormKey grassKey{ "fixture.esm", 0x100u };
        ogc::GrassRecord grass;
        grass.model = "Landscape\\Grass\\Rock.nif";
        grass.data.wavePeriod = 60.0F;
        grass.data.flags = ogc::kGrassUniformScale | ogc::kGrassFitToSlope;
        ogc::BaseLandCompileResult placement;
        placement.status = ogc::BaseLandCompileStatus::ready;
        placement.encounteredGrasses.push_back(
            ogc::BaseLandEncounteredGrass{
                grassKey,
                grass,
                0x01000100u,
            });
        placement.parameterBatches.push_back(
            ogc::BaseLandParameterBatch{
                0u,
                0u,
                18u,
                grassKey,
                std::nullopt,
                0u,
                std::vector<std::uint16_t>(
                    923u * ogc::kGrassInstanceHalfwordStride),
            });
        const std::array geometry{
            ogc::GrassGeometryMetadata{ grassKey, 54u, 47u },
        };
        const auto assembled = ogc::AssembleNgioLogicalCgid(
            placement,
            geometry,
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero);
        Require(
            static_cast<bool>(assembled),
            "logical CGID assembly succeeds");
        Require(
            assembled.file.grassTypes.size() == 1u &&
                assembled.file.grassTypes[0].runtimeFormId == 0x01000100u &&
                assembled.file.grassTypes[0].patches.size() == 3u,
            "logical CGID assembly retains type metadata and Rock groups");
        Require(
            assembled.file.grassTypes[0].patches[0].InstanceCount() == 404u &&
                assembled.file.grassTypes[0].patches[1].InstanceCount() == 404u &&
                assembled.file.grassTypes[0].patches[2].InstanceCount() == 115u,
            "logical CGID assembly preserves captured capacity chunks");
        Require(
            assembled.counters.instances == 923u &&
                assembled.counters.patches == 3u &&
                assembled.counters.measuredBytes != 0u,
            "logical CGID assembly reports exact semantic totals");

        ogc::BaseLandCompileResult densePlacement;
        densePlacement.status = ogc::BaseLandCompileStatus::ready;
        densePlacement.encounteredGrasses = placement.encounteredGrasses;
        for (std::size_t batchIndex = 0; batchIndex < 2u; ++batchIndex) {
            densePlacement.parameterBatches.push_back(
                ogc::BaseLandParameterBatch{
                    batchIndex,
                    0u,
                    static_cast<std::uint16_t>(18u + batchIndex),
                    grassKey,
                    std::nullopt,
                    0u,
                    std::vector<std::uint16_t>(
                        4096u * ogc::kGrassInstanceHalfwordStride),
                });
        }
        const auto duplicated = ogc::AssembleNgioLogicalCgid(
            densePlacement,
            geometry,
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero,
            ogc::CgidTypeDuplicationPolicy::ngioExtendGrassCount);
        Require(
            duplicated && duplicated.file.grassTypes.size() == 2u &&
                duplicated.counters.duplicateGrassTypes == 1u &&
                duplicated.counters.instances == 8192u,
            "NGIO 128-KiB rule creates a lossless duplicate type");

        auto belowBound = densePlacement;
        belowBound.parameterBatches[1].packedWords.resize(
            4095u * ogc::kGrassInstanceHalfwordStride);
        const auto stockDense = ogc::AssembleNgioLogicalCgid(
            belowBound,
            geometry,
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero);
        Require(
            stockDense && stockDense.file.grassTypes.size() == 1u &&
                stockDense.counters.duplicateGrassTypes == 0u &&
                stockDense.counters.skippedAppendBatches == 0u &&
                stockDense.counters.instances == 8191u,
            "stock engine keeps one type per shape below the staging bound");

        const auto stockOverflow = ogc::AssembleNgioLogicalCgid(
            densePlacement,
            geometry,
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero);
        Require(
            stockOverflow && stockOverflow.file.grassTypes.size() == 1u &&
                stockOverflow.counters.skippedAppendBatches == 1u &&
                stockOverflow.counters.skippedAppendInstances == 4096u &&
                stockOverflow.counters.instances == 4096u,
            "stock engine skips a whole append reaching 0x40000 bytes and counts it");

        auto oversizedPlacement = placement;
        oversizedPlacement.parameterBatches[0].packedWords.resize(
            8192u * ogc::kGrassInstanceHalfwordStride);
        const auto oversized = ogc::AssembleNgioLogicalCgid(
            oversizedPlacement,
            geometry,
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero,
            ogc::CgidTypeDuplicationPolicy::ngioExtendGrassCount);
        Require(
            !oversized &&
                oversized.status ==
                    ogc::LogicalCgidAssemblyStatus::parameterBatchTooLarge,
            "NGIO assembly never silently drops an oversized batch");

        const auto missing = ogc::AssembleNgioLogicalCgid(
            placement,
            {},
            { 0, 0 },
            ogc::CgidTriangleTotalPolicy::canonicalZero);
        Require(
            !missing &&
                missing.status ==
                    ogc::LogicalCgidAssemblyStatus::missingGeometry,
            "logical CGID assembly requires resolved mesh metadata");
    }

    void TestNgioTaskSchedule()
    {
        const auto none = ogc::SimulateNgioWorldTaskSchedule({}, 5);
        Require(none.centers.empty() && none.loadedCells.empty(),
            "NGIO schedule visits nothing without cells");

        const auto single = ogc::SimulateNgioWorldTaskSchedule({ { 0, 0 } }, 5);
        Require(single.centers.size() == 1 &&
                single.centers[0] == std::array<std::int32_t, 2>{ 0, 0 },
            "NGIO schedule centers the only existing cell");
        Require(single.loadedCells.size() == 25 &&
                single.loadedCells.contains({ -2, -2 }) &&
                single.loadedCells.contains({ 2, 2 }),
            "NGIO schedule loads the uGridsToLoad square");

        // (0,3) lies outside the radius-2 square around (0,0), so it gets its
        // own visit; the two squares share rows y=1 and y=2.
        const auto pair = ogc::SimulateNgioWorldTaskSchedule(
            { { 0, 0 }, { 0, 3 } }, 5);
        Require(pair.centers.size() == 2, "NGIO schedule visits both cells");
        Require(pair.loadedCells.size() == 40, "NGIO squares overlap by 2 rows");

        // A full grid is covered by non-overlapping squares from (-62,-62).
        std::set<std::array<std::int32_t, 2>> all;
        for (std::int32_t x = -64; x <= 64; ++x) {
            for (std::int32_t y = -64; y <= 64; ++y) {
                all.insert({ x, y });
            }
        }
        const auto full = ogc::SimulateNgioWorldTaskSchedule(all, 5);
        Require(!full.centers.empty() &&
                full.centers[0] == std::array<std::int32_t, 2>{ -62, -62 },
            "NGIO schedule picks the first full square in x-major order");
        Require(pair.generations.at({ 0, 1 }) == 2 &&
                pair.generations.at({ 0, 0 }) == 1,
            "NGIO schedule counts one generation per covering square");

        // EastEmpireWarehouse (DATA 0x43, WCTR (0,1), its 17 non-persistent
        // Skyrim.esm CELL coordinates). NGIO's log has the
        // centres (1,1), (-1,-2), (-2,3), (2,-2). (-2,3) has no CELL record;
        // it is valid only because it lies in the loaded grid around WCTR.
        // Every visit regenerates that grid, so each leaf has four documents.
        const std::set<std::array<std::int32_t, 2>> warehouse{
            { -1, -2 }, { -1, -1 }, { -1, 0 }, { -1, 1 }, { -1, 2 },
            { 0, -1 }, { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 },
            { 1, -1 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 },
            { 2, -2 }, { 2, -1 },
        };
        const auto fixed = ogc::SimulateNgioWorldTaskSchedule(
            warehouse, 5, std::array<std::int32_t, 2>{ 0, 1 });
        Require(fixed.centers ==
                std::vector<std::array<std::int32_t, 2>>{
                    { 1, 1 }, { -1, -2 }, { -2, 3 }, { 2, -2 } },
            "Fixed Dimensions schedule reproduces NGIO's logged centres");
        Require(fixed.loadedCells.size() == 25 &&
                fixed.loadedCells.contains({ -2, -1 }) &&
                fixed.loadedCells.contains({ 2, 3 }) &&
                !fixed.loadedCells.contains({ 2, -2 }),
            "Fixed Dimensions schedule loads only the square around WCTR");
        Require(fixed.generations.at({ 0, 0 }) == 4,
            "Fixed Dimensions schedule regenerates the square on every visit");
    }

    void TestGrassRandom()
    {
        ogc::GrassRandom random(0xFFFFFFE4u);
        Require(random.Draw(0) == 0, "zero random bound does not consume a draw");
        const auto firstDensityDraw = random.Draw(0x7FFFu);
        Require(
            firstDensityDraw == 2116u,
            "captured first density draw");
        constexpr std::array<std::uint32_t, 13> remainingDensityPrefix{
            25060u, 10421u, 7859u, 28446u, 4039u, 24915u, 25711u,
            31511u, 13810u, 23724u, 23050u, 23722u, 1378u,
        };
        for (const auto expected : remainingDensityPrefix) {
            Require(
                random.Draw(0x7FFFu) == expected,
                "captured density draw prefix");
        }
        Require(
            random.Draw(0xFFFFFFFFu) == 355425332u,
            "captured first X draw");
        Require(
            random.Draw(0xFFFFFFFFu) == 1799048638u,
            "captured first Y draw");
        Require(
            random.Draw(0xFFFFFFFFu) == 3329281601u,
            "captured first lighting draw");
        Require(
            random.Draw(0xFFFFFFFFu) == 1865719170u,
            "captured first rotation draw");
        Require(
            random.Draw(0xFFFFFFFFu) == 3461362447u,
            "captured first height draw");
        random.Seed(0xFFFFFFE4u);
        Require(
            random.Draw(1000u) < 1000u,
            "ordinary random bound uses exclusive modulo range");
    }

    void TestLoadOrderResolution()
    {
        std::vector<std::byte> headerPayload;
        constexpr char masterName[] = "Skyrim.esm";
        AppendSubrecord(
            headerPayload,
            "MAST",
            std::as_bytes(std::span(masterName, std::size(masterName))));
        std::vector<std::byte> plugin;
        AppendHeader(
            plugin,
            "TES4",
            static_cast<std::uint32_t>(headerPayload.size()),
            0x00000200u);
        plugin.insert(plugin.end(), headerPayload.begin(), headerPayload.end());
        const auto scan = ogc::ScanPlugin(plugin);
        Require(static_cast<bool>(scan), "small plugin header scan");
        const auto decodedHeader = ogc::DecodePluginHeader(
            plugin,
            scan.index,
            "Example.esl");
        Require(static_cast<bool>(decodedHeader), "plugin header decode");
        Require(
            decodedHeader.value.style == ogc::PluginStyle::small,
            "TES4 small-master flag");
        Require(
            decodedHeader.value.masters == std::vector<std::string>{ "Skyrim.esm" },
            "TES4 MAST decode");

        const std::array headers{
            ogc::PluginHeader{ "Skyrim.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "Example.esl",
                ogc::PluginStyle::small,
                { "Skyrim.esm" } },
            ogc::PluginHeader{
                "Patch.esp",
                ogc::PluginStyle::full,
                { "SKYRIM.ESM", "example.ESL" } },
        };
        const auto baseKey = ogc::ResolveRecordFormKey(
            headers[2], headers, 0x00048749u);
        Require(
            static_cast<bool>(baseKey) &&
                baseKey.value == ogc::FormKey{ "skyrim.esm", 0x48749u },
            "full-master FormID resolves case-insensitive master name");
        // On disk, every FormID indexes one combined list: MAST order, then
        // the plugin itself. A light master keeps its MAST position; the 0xFE
        // light layout is runtime-only.
        const auto smallKey = ogc::ResolveRecordFormKey(
            headers[2], headers, 0x01000ABCu);
        Require(
            static_cast<bool>(smallKey) &&
                smallKey.value == ogc::FormKey{ "example.esl", 0xABCu },
            "light master FormID uses its MAST position");
        const auto selfKey = ogc::ResolveRecordFormKey(
            headers[2], headers, 0x02012345u);
        Require(
            static_cast<bool>(selfKey) &&
                selfKey.value == ogc::FormKey{ "patch.esp", 0x012345u },
            "originating plugin follows all masters");
        const auto smallSelfKey = ogc::ResolveRecordFormKey(
            headers[1], headers, 0x01000800u);
        Require(
            static_cast<bool>(smallSelfKey) &&
                smallSelfKey.value == ogc::FormKey{ "example.esl", 0x800u },
            "originating light plugin follows its masters");
        const auto injectedKey = ogc::ResolveRecordFormKey(
            headers[0], headers, 0xFF123456u);
        Require(
            static_cast<bool>(injectedKey) &&
                injectedKey.value == ogc::FormKey{ "skyrim.esm", 0x123456u },
            "out-of-range record index resolves to originating plugin");

        const auto resolver = ogc::FormIdResolver::Create(headers);
        Require(static_cast<bool>(resolver), "payload FormID resolver creation");
        Require(resolver.value.PluginCount() == headers.size(), "resolver plugin count");
        const auto nullReference = resolver.value.ResolveReference(2, 0);
        Require(
            static_cast<bool>(nullReference) && !nullReference.value,
            "zero payload FormID resolves to null");
        const auto fullReference = resolver.value.ResolveReference(2, 0x00048749u);
        Require(
            static_cast<bool>(fullReference) &&
                fullReference.value == ogc::FormKey{ "skyrim.esm", 0x48749u },
            "full payload FormID resolves through source master context");
        const auto lightReference = resolver.value.ResolveReference(2, 0x01000ABCu);
        Require(
            static_cast<bool>(lightReference) &&
                lightReference.value == ogc::FormKey{ "example.esl", 0xABCu },
            "light master payload FormID uses its MAST position");
        Require(!resolver.value.ResolveReference(2, 0xFE000ABCu),
            "runtime light FormID layout is not a file reference");
        // Merethic Grasslands.esp: a light plugin with four full masters
        // links its own GRAS records as 0x04xxxxxx.
        const std::array lightSelfHeaders{
            ogc::PluginHeader{ "Skyrim.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{ "Update.esm", ogc::PluginStyle::full, { "Skyrim.esm" } },
            ogc::PluginHeader{ "Dawnguard.esm", ogc::PluginStyle::full, { "Skyrim.esm" } },
            ogc::PluginHeader{ "Dragonborn.esm", ogc::PluginStyle::full, { "Skyrim.esm" } },
            ogc::PluginHeader{
                "Merethic Grasslands.esp",
                ogc::PluginStyle::small,
                { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "Dragonborn.esm" } },
        };
        const auto lightSelfResolver = ogc::FormIdResolver::Create(lightSelfHeaders);
        const auto lightSelf = lightSelfResolver.value.ResolveReference(4, 0x0400085Cu);
        Require(
            static_cast<bool>(lightSelf) &&
                lightSelf.value == ogc::FormKey{ "merethic grasslands.esp", 0x85Cu },
            "light plugin references itself after its full masters");
        const auto baseRuntime = resolver.value.EncodeRuntimeFormId(
            ogc::FormKey{ "Skyrim.esm", 0x48749u });
        Require(
            baseRuntime && baseRuntime.value == 0x00048749u,
            "runtime FormID preserves the first full plugin index");
        const auto lightRuntime = resolver.value.EncodeRuntimeFormId(
            ogc::FormKey{ "EXAMPLE.ESL", 0xABCu });
        Require(
            lightRuntime && lightRuntime.value == 0xFE000ABCu,
            "runtime FormID uses the separate light-plugin index");
        const auto laterFullRuntime = resolver.value.EncodeRuntimeFormId(
            ogc::FormKey{ "patch.esp", 0x123456u });
        Require(
            laterFullRuntime && laterFullRuntime.value == 0x01123456u,
            "small plugins do not consume full runtime indices");
        Require(
            !resolver.value.EncodeRuntimeFormId(
                ogc::FormKey{ "Example.esl", 0x1000u }),
            "runtime FormID rejects a light local ID wider than 12 bits");
        Require(
            !resolver.value.EncodeRuntimeFormId(
                ogc::FormKey{ "Absent.esp", 1u }),
            "runtime FormID rejects an unknown origin plugin");
        const auto selfReference = resolver.value.ResolveReference(2, 0x02012345u);
        Require(
            static_cast<bool>(selfReference) &&
                selfReference.value == ogc::FormKey{ "patch.esp", 0x12345u },
            "payload FormID resolves to source plugin after all masters");
        {
            // Gray Fox Cowl.esm links its own records through a removed
            // master index; such references resolve to the source plugin
            // and are counted.
            Require(
                !resolver.value.ResolveReference(2, 0x03012345u),
                "payload FormID rejects an out-of-range full-plugin index by default");
            const auto before = resolver.value.OutOfRangeReferences(2);
            const auto outOfRange = resolver.value.ResolveReference(
                2, 0x03012345u, ogc::OutOfRangeMasterPolicy::resolveToSource);
            Require(
                static_cast<bool>(outOfRange) &&
                    outOfRange.value == ogc::FormKey{ "patch.esp", 0x12345u } &&
                    resolver.value.OutOfRangeReferences(2) == before + 1u,
                "out-of-range master index resolves to the source plugin and is counted");
        }
        Require(
            !resolver.value.ResolveReference(2, 0xFE001ABCu),
            "payload FormID rejects the runtime light layout");
        Require(
            !resolver.value.ResolveReference(headers.size(), 0x00048749u),
            "out-of-range source plugin index rejected");

        const std::array winnerHeaders{
            headers[0],
            ogc::PluginHeader{
                "Update.esm",
                ogc::PluginStyle::full,
                { "Skyrim.esm" } },
        };
        const std::array winnerIndexes{
            ogc::PluginIndex{
                {
                    ogc::PluginRecord{ 0x34534554u, 0, 0, 0, 0 },
                    ogc::PluginRecord{ 0x53415247u, 0x00048749u, 0, 0, 0 },
                    ogc::PluginRecord{ 0x53415247u, 0x00001234u, 0, 0, 0 },
                } },
            ogc::PluginIndex{
                {
                    ogc::PluginRecord{ 0x34534554u, 0, 0, 0, 0 },
                    ogc::PluginRecord{ 0x53415247u, 0x00048749u, 0, 0, 0 },
                    ogc::PluginRecord{ 0x53415247u, 0x00001234u, 0x20u, 0, 0 },
                } },
        };
        const auto winners = ogc::ResolveWinningRecords(
            winnerHeaders,
            winnerIndexes);
        Require(static_cast<bool>(winners), "winning record resolution");
        Require(winners.value.size() == 2, "overrides collapse to FormKeys");
        Require(
            winners.value[0].pluginIndex == 1 &&
                winners.value[0].recordIndex == 1 &&
                !winners.value[0].deleted &&
                winners.value[0].key == ogc::FormKey{ "skyrim.esm", 0x48749u },
            "later Update.esm override wins Skyrim.esm FormKey");
        Require(
            winners.value[1].pluginIndex == 1 &&
                winners.value[1].recordIndex == 2 &&
                winners.value[1].deleted &&
                winners.value[1].key == ogc::FormKey{ "skyrim.esm", 0x1234u },
            "later deleted override suppresses earlier FormKey");
    }

    void TestIgnoredRecordResolution()
    {
        constexpr std::uint32_t tes4 = 0x34534554u;
        constexpr std::uint32_t land = 0x444E414Cu;
        constexpr std::uint32_t ignored = 0x1000u;
        constexpr std::uint32_t deleted = 0x20u;
        const std::array headers{
            ogc::PluginHeader{ "Base.esm", ogc::PluginStyle::full, {} },
            ogc::PluginHeader{
                "Ignored.esp", ogc::PluginStyle::full, { "Base.esm" } },
            ogc::PluginHeader{
                "Later.esp", ogc::PluginStyle::full, { "Base.esm" } },
        };
        const std::array indexes{
            ogc::PluginIndex{ {
                ogc::PluginRecord{ tes4, 0u, 0u },
                ogc::PluginRecord{ land, 0x100u, 0u },
                ogc::PluginRecord{ land, 0x200u, 0u },
                ogc::PluginRecord{ land, 0x300u, 0u },
                ogc::PluginRecord{ land, 0x300u, ignored },
                ogc::PluginRecord{ land, 0x400u, 0u },
                ogc::PluginRecord{ land, 0x500u, deleted },
                ogc::PluginRecord{ land, 0x600u, ignored },
                ogc::PluginRecord{ land, 0xFF000000u, ignored },
                ogc::PluginRecord{ land, 0x700u, ignored | deleted },
                ogc::PluginRecord{ land, 0x800u, 0u },
                ogc::PluginRecord{ land, 0x800u, deleted },
            } },
            ogc::PluginIndex{ {
                ogc::PluginRecord{ tes4, 0u, 0u },
                ogc::PluginRecord{ land, 0x100u, ignored },
                ogc::PluginRecord{ land, 0x200u, ignored | deleted },
                ogc::PluginRecord{ land, 0x400u, ignored },
                ogc::PluginRecord{ land, 0x500u, ignored },
            } },
            ogc::PluginIndex{ {
                ogc::PluginRecord{ tes4, 0u, 0u },
                ogc::PluginRecord{ land, 0x400u, 0u },
            } },
        };
        const auto winners = ogc::ResolveWinningRecords(headers, indexes);
        Require(
            winners && winners.value.size() == 6u,
            "ignored-only records are omitted before FormID resolution");
        const auto requireWinner = [&](std::uint32_t localId,
                                       std::size_t pluginIndex,
                                       std::size_t recordIndex,
                                       bool isDeleted,
                                       const char* message) {
            const auto found = std::ranges::find_if(
                winners.value, [&](const ogc::ResolvedRecord& winner) {
                    return winner.key == ogc::FormKey{ "base.esm", localId };
                });
            Require(
                found != winners.value.end() &&
                    found->pluginIndex == pluginIndex &&
                    found->recordIndex == recordIndex &&
                    found->deleted == isDeleted,
                message);
        };
        requireWinner(0x100u, 0u, 1u, false,
            "ignored override preserves earlier live winner");
        requireWinner(0x200u, 0u, 2u, false,
            "ignored deleted override does not delete earlier winner");
        requireWinner(0x300u, 0u, 3u, false,
            "same-file ignored repeat preserves earlier admitted record");
        requireWinner(0x400u, 2u, 1u, false,
            "later admitted override still wins after ignored record");
        requireWinner(0x500u, 0u, 6u, true,
            "ignored live record does not revive a deleted winner");
        requireWinner(0x800u, 0u, 11u, true,
            "last admitted same-file record retains deletion behavior");

        std::vector<std::byte> bytes;
        AppendHeader(bytes, "TES4", 0);
        AppendHeader(bytes, "LAND", 0, 0u, 0x300u);
        AppendHeader(bytes, "LAND", 0, ignored, 0x300u);
        const auto scan = ogc::ScanPlugin(bytes);
        Require(
            scan && scan.index.records.size() == 3u &&
                scan.index.records[2].flags == ignored &&
                scan.index.records[2].dataOffset == 72u,
            "scanner preserves ignored repeat and physical source position");
        const std::array scannedIndexes{ scan.index };
        const auto scannedWinners = ogc::ResolveWinningRecords(
            std::span(headers).first(1), scannedIndexes);
        Require(
            scannedWinners && scannedWinners.value.size() == 1u &&
                scannedWinners.value[0].recordIndex == 1u,
            "admission filtering does not renumber retained scanner records");

        for (const auto flags : { 0u, ignored }) {
            const std::array controlIndexes{
                ogc::PluginIndex{ {
                    ogc::PluginRecord{ tes4, 0u, 0u },
                    ogc::PluginRecord{ 0x54464F54u, 0xFF000000u, flags },
                } },
            };
            const auto control = ogc::ResolveWinningRecords(
                std::span(headers).first(1), controlIndexes);
            Require(
                !control && control.error.find(
                    "unsupported TOFT stream-control record") != std::string::npos,
                "TOFT refuses before ignored filtering or FormID resolution");
        }
    }
}

void TestMissingHeightLandInitialization()
{
    for (const float height : { 1024.0F, -2048.0F, 0.0F, -4940.19727F, 100.0F }) {
        ogc::LandscapeRecord land{};
        land.flags = 0x1Cu;
        Require(ogc::ApplyMissingHeightLandInitialization(land, height),
            "missing-height LAND initializes");
        const auto heights = ogc::ReconstructLandscapeHeights(land);
        Require(static_cast<bool>(heights), "initialized LAND reconstructs");
        for (const auto value : heights.value) {
            Require(value == height, "every height equals the WRLD default");
        }
        Require(land.normals && (*land.normals)[2] == 0x7Fu &&
                (*land.normals)[0] == 0u && (*land.normals)[1] == 0u,
            "normals point straight up");
        Require(land.colors && (*land.colors)[0] == 0xFFu,
            "colours are white");
    }
    ogc::LandscapeRecord heightFlag{};
    heightFlag.flags = 0x1Du;
    Require(!ogc::ApplyMissingHeightLandInitialization(heightFlag, 0.0F),
        "DATA bit 0x1 set is not initialized");
    ogc::LandscapeRecord withColors{};
    withColors.flags = 0x1Cu;
    withColors.colors.emplace();
    Require(!ogc::ApplyMissingHeightLandInitialization(withColors, 0.0F),
        "a LAND with VCLR is not initialized");
}

int main()
{
    TestMissingHeightLandInitialization();
    TestSpecialValues();
    TestCapturedRecord();
    TestCgidCodec();
    TestCgidPatchBatching();
    TestCgidFileDelivery();
    TestAllFiniteBinary16RoundTrips();
    TestPluginScanner();
    TestGrassRecords();
    TestPlacedReferenceRecords();
    TestCompressedPayload();
    TestLandscapeRecords();
    TestLandscapeGrassSelection();
    TestWorldspaceRecords();
    TestWaterResolution();
    TestGrassCacheFilename();
    TestAssetProviders();
    TestSseBsaAssetProvider();
    TestGrassDensityGrid();
    TestBaseLandCompiler();
    TestLogicalCgidAssembler();
    TestNgioTaskSchedule();
    TestGrassRandom();
    TestLoadOrderResolution();
    TestIgnoredRecordResolution();
    std::cout << "offline grass codec tests passed\n";
    return EXIT_SUCCESS;
}
