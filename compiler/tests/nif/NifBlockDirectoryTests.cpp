#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr std::string_view kHeader =
        "Gamebryo File Format, Version 20.2.0.7\n";

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    template <class T>
    std::size_t AppendLittle(std::vector<std::byte>& bytes, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        const auto offset = bytes.size();
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu)));
        }
        return offset;
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view value)
    {
        for (const auto character : value) {
            bytes.push_back(static_cast<std::byte>(
                static_cast<unsigned char>(character)));
        }
    }

    void AppendSizedText(std::vector<std::byte>& bytes, std::string_view value)
    {
        AppendLittle(bytes, static_cast<std::uint32_t>(value.size()));
        AppendText(bytes, value);
    }

    void AppendByteString(std::vector<std::byte>& bytes, std::string_view value)
    {
        Require(
            value.size() <= std::numeric_limits<std::uint8_t>::max(),
            "synthetic Bethesda header string size");
        AppendLittle(bytes, static_cast<std::uint8_t>(value.size()));
        AppendText(bytes, value);
    }

    template <class T>
    void WriteLittle(std::vector<std::byte>& bytes, std::size_t offset, T value)
    {
        static_assert(std::is_unsigned_v<T>);
        Require(offset <= bytes.size() && sizeof(T) <= bytes.size() - offset,
            "synthetic patch lies within fixture");
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            bytes[offset + index] = static_cast<std::byte>(
                (value >> (index * 8u)) & static_cast<T>(0xFFu));
        }
    }

    struct Fixture
    {
        std::vector<std::byte> bytes;
        std::size_t versionOffset{};
        std::size_t endianOffset{};
        std::size_t blockCountOffset{};
        std::size_t firstBethesdaSizeOffset{};
        std::size_t typeCountOffset{};
        std::vector<std::size_t> typeTextOffsets;
        std::size_t typeIndicesOffset{};
        std::size_t blockSizesOffset{};
        std::size_t stringCountOffset{};
        std::size_t maximumStringLengthOffset{};
        std::size_t groupCountOffset{};
        std::size_t blockDataOffset{};
        std::size_t rootCountOffset{};
        std::size_t rootIndicesOffset{};
    };

    Fixture BuildFixture(
        std::vector<std::string> types = { "NiNode", "bhkBoxShape" },
        std::vector<std::uint16_t> typeIndices = { 0u, 1u, 0u },
        std::vector<std::vector<std::byte>> blocks = {
            { std::byte{ 0x11 }, std::byte{ 0x12 }, std::byte{ 0x13 } },
            {},
            { std::byte{ 0x31 }, std::byte{ 0x32 },
              std::byte{ 0x33 }, std::byte{ 0x34 } },
        },
        std::vector<std::string> strings = { "root", "mesh" },
        std::vector<std::uint32_t> groups = { 2u, 1u },
        std::vector<std::uint32_t> roots = { 2u, 0u })
    {
        Require(typeIndices.size() == blocks.size(), "synthetic block tables");
        Fixture fixture;
        auto& bytes = fixture.bytes;
        AppendText(bytes, kHeader);
        fixture.versionOffset = AppendLittle(bytes, std::uint32_t{ 0x14020007u });
        fixture.endianOffset = AppendLittle(bytes, std::uint8_t{ 1u });
        AppendLittle(bytes, std::uint32_t{ 12u });
        fixture.blockCountOffset = AppendLittle(
            bytes, static_cast<std::uint32_t>(blocks.size()));
        AppendLittle(bytes, std::uint32_t{ 100u });
        fixture.firstBethesdaSizeOffset = bytes.size();
        AppendByteString(bytes, "A");
        AppendByteString(bytes, "B");
        AppendByteString(bytes, "C");

        fixture.typeCountOffset = AppendLittle(
            bytes, static_cast<std::uint16_t>(types.size()));
        for (const auto& type : types) {
            AppendLittle(bytes, static_cast<std::uint32_t>(type.size()));
            fixture.typeTextOffsets.push_back(bytes.size());
            AppendText(bytes, type);
        }
        fixture.typeIndicesOffset = bytes.size();
        for (const auto typeIndex : typeIndices) {
            AppendLittle(bytes, typeIndex);
        }
        fixture.blockSizesOffset = bytes.size();
        for (const auto& block : blocks) {
            AppendLittle(bytes, static_cast<std::uint32_t>(block.size()));
        }

        fixture.stringCountOffset = AppendLittle(
            bytes, static_cast<std::uint32_t>(strings.size()));
        std::size_t maximumStringLength{};
        for (const auto& string : strings) {
            maximumStringLength = std::max(maximumStringLength, string.size());
        }
        fixture.maximumStringLengthOffset = AppendLittle(
            bytes, static_cast<std::uint32_t>(maximumStringLength));
        for (const auto& string : strings) {
            AppendSizedText(bytes, string);
        }

        fixture.groupCountOffset = AppendLittle(
            bytes, static_cast<std::uint32_t>(groups.size()));
        for (const auto group : groups) {
            AppendLittle(bytes, group);
        }
        fixture.blockDataOffset = bytes.size();
        for (const auto& block : blocks) {
            bytes.insert(bytes.end(), block.begin(), block.end());
        }
        fixture.rootCountOffset = AppendLittle(
            bytes, static_cast<std::uint32_t>(roots.size()));
        fixture.rootIndicesOffset = bytes.size();
        for (const auto root : roots) {
            AppendLittle(bytes, root);
        }
        return fixture;
    }

    void RequireStatus(
        const std::vector<std::byte>& bytes,
        ogc::NifBlockDirectoryStatus expected,
        const char* message)
    {
        const auto result = ogc::DecodeSseNifBlockDirectory(bytes);
        Require(!result && result.status == expected && !result.error.empty(), message);
    }

    void TestExactDirectoryAndSpans()
    {
        const auto fixture = BuildFixture();
        const auto decoded = ogc::DecodeSseNifBlockDirectory(fixture.bytes);
        Require(static_cast<bool>(decoded), "decode canonical SSE directory");
        const auto& directory = decoded.directory;
        Require(
            directory.InputSize() == fixture.bytes.size() &&
                directory.BlockTypes().size() == 2u &&
                directory.BlockTypes()[0] == "NiNode" &&
                directory.BlockTypes()[1] == "bhkBoxShape",
            "retain exact block-type names and input size");
        Require(
            directory.StringCount() == 2u &&
                directory.Strings().size() == 2u &&
                directory.Strings()[0] == "root" &&
                directory.Strings()[1] == "mesh" &&
                directory.MaximumStringLength() == 4u &&
                directory.GroupSizes().size() == 2u &&
                directory.GroupSizes()[0] == 2u &&
                directory.GroupSizes()[1] == 1u,
            "retain validated string and group metadata");
        Require(
            directory.RootIndices().size() == 2u &&
                directory.RootIndices()[0] == 2u &&
                directory.RootIndices()[1] == 0u,
            "preserve multiple footer roots in exact order");

        const auto first = directory.Block(0u);
        const auto second = directory.Block(1u);
        const auto third = directory.Block(2u);
        Require(
            first && first->index == 0u && first->typeIndex == 0u &&
                first->type == "NiNode" && first->dataOffset ==
                    fixture.blockDataOffset && first->bytes.size() == 3u &&
                first->bytes[0] == std::byte{ 0x11 },
            "first exact block view");
        Require(
            second && second->type == "bhkBoxShape" &&
                second->bytes.empty() && second->dataOffset ==
                    fixture.blockDataOffset + 3u,
            "zero-size block retains exact extent");
        Require(
            third && third->dataOffset == fixture.blockDataOffset + 3u &&
                third->bytes.size() == 4u &&
                third->bytes[3] == std::byte{ 0x34 } &&
                !directory.Block(3u),
            "last exact block view and bounded lookup");
        Require(
            directory.Blocks()[0].dataSize == 3u &&
                directory.Blocks()[1].dataSize == 0u &&
                directory.Blocks()[2].dataSize == 4u,
            "retain exact block extents");
    }

    void TestRootListIsParserNeutral()
    {
        const auto repeated = BuildFixture(
            { "NiNode", "bhkBoxShape" },
            { 0u, 1u, 0u },
            {
                { std::byte{ 1 } },
                { std::byte{ 2 } },
                { std::byte{ 3 } },
            },
            {},
            {},
            { 2u, 2u, 0u });
        const auto repeatedResult = ogc::DecodeSseNifBlockDirectory(
            repeated.bytes);
        Require(
            repeatedResult && repeatedResult.directory.RootIndices().size() == 3u &&
                repeatedResult.directory.RootIndices()[0] == 2u &&
                repeatedResult.directory.RootIndices()[1] == 2u,
            "preserve repeated roots rather than silently deduplicating");

        const auto noRoots = BuildFixture(
            { "NiNode" },
            { 0u },
            { { std::byte{ 1 } } },
            {},
            {},
            {});
        const auto noRootsResult = ogc::DecodeSseNifBlockDirectory(noRoots.bytes);
        Require(
            noRootsResult && noRootsResult.directory.RootIndices().empty(),
            "directory parser does not assume one root");

        const auto manyRepeatedRoots = BuildFixture(
            { "NiNode" },
            { 0u },
            { { std::byte{ 1 } } },
            {},
            {},
            { 0u, 0u, 0u });
        const auto manyRepeatedResult = ogc::DecodeSseNifBlockDirectory(
            manyRepeatedRoots.bytes);
        Require(
            manyRepeatedResult &&
                manyRepeatedResult.directory.RootIndices().size() == 3u,
            "root-list framing does not infer a block-count uniqueness cap");

        const auto empty = BuildFixture({}, {}, {}, {}, {}, {});
        const auto emptyResult = ogc::DecodeSseNifBlockDirectory(empty.bytes);
        Require(
            emptyResult && emptyResult.directory.BlockTypes().empty() &&
                emptyResult.directory.Blocks().empty() &&
                emptyResult.directory.RootIndices().empty(),
            "accept structurally complete empty canonical directory");
    }

    void TestEveryTruncationFails()
    {
        const auto fixture = BuildFixture();
        for (std::size_t size = 0; size < fixture.bytes.size(); ++size) {
            const auto decoded = ogc::DecodeSseNifBlockDirectory(
                std::span<const std::byte>(fixture.bytes).first(size));
            Require(
                !decoded && decoded.status != ogc::NifBlockDirectoryStatus::ready &&
                    !decoded.error.empty(),
                "every strict prefix truncation fails explicitly");
        }
    }

    void TestHeaderAndTableFailures()
    {
        const auto fixture = BuildFixture();

        auto invalidHeader = fixture.bytes;
        invalidHeader[0] = std::byte{ 'X' };
        RequireStatus(
            invalidHeader,
            ogc::NifBlockDirectoryStatus::invalidHeader,
            "reject invalid canonical header");

        auto invalidVersion = fixture.bytes;
        WriteLittle(invalidVersion, fixture.versionOffset, std::uint32_t{ 0u });
        RequireStatus(
            invalidVersion,
            ogc::NifBlockDirectoryStatus::unsupportedVersion,
            "reject unsupported version tuple");

        auto invalidEndian = fixture.bytes;
        WriteLittle(invalidEndian, fixture.endianOffset, std::uint8_t{ 0u });
        RequireStatus(
            invalidEndian,
            ogc::NifBlockDirectoryStatus::unsupportedEndian,
            "reject non-little-endian input");

        auto tooManyBlocks = fixture.bytes;
        WriteLittle(
            tooManyBlocks,
            fixture.blockCountOffset,
            std::uint32_t{ 1024u * 1024u + 1u });
        RequireStatus(
            tooManyBlocks,
            ogc::NifBlockDirectoryStatus::invalidBlockCount,
            "reject block count above safety limit");

        auto badBethesdaHeader = fixture.bytes;
        WriteLittle(
            badBethesdaHeader,
            fixture.firstBethesdaSizeOffset,
            std::uint8_t{ 0xFFu });
        RequireStatus(
            badBethesdaHeader,
            ogc::NifBlockDirectoryStatus::invalidBethesdaHeader,
            "reject truncated Bethesda header string");

        auto noTypes = fixture.bytes;
        WriteLittle(noTypes, fixture.typeCountOffset, std::uint16_t{ 0u });
        RequireStatus(
            noTypes,
            ogc::NifBlockDirectoryStatus::invalidBlockTypeTable,
            "reject empty type table");

        auto invalidTypeName = fixture.bytes;
        invalidTypeName[fixture.typeTextOffsets[0]] = std::byte{ 0 };
        RequireStatus(
            invalidTypeName,
            ogc::NifBlockDirectoryStatus::invalidBlockTypeTable,
            "reject noncanonical type name");

        const auto duplicateTypes = BuildFixture(
            { "NiNode", "NiNode" },
            { 0u, 1u },
            { { std::byte{ 1 } }, { std::byte{ 2 } } },
            {},
            {},
            { 0u });
        RequireStatus(
            duplicateTypes.bytes,
            ogc::NifBlockDirectoryStatus::invalidBlockTypeTable,
            "reject duplicate type names");

        auto invalidTypeIndex = fixture.bytes;
        WriteLittle(
            invalidTypeIndex,
            fixture.typeIndicesOffset,
            std::uint16_t{ 2u });
        RequireStatus(
            invalidTypeIndex,
            ogc::NifBlockDirectoryStatus::invalidBlockTypeIndex,
            "reject invalid per-block type index");

        auto truncatedSizeTable = fixture.bytes;
        truncatedSizeTable.resize(fixture.blockSizesOffset + 2u);
        RequireStatus(
            truncatedSizeTable,
            ogc::NifBlockDirectoryStatus::invalidBlockSizeTable,
            "reject truncated block-size table");

        auto invalidExtent = fixture.bytes;
        WriteLittle(
            invalidExtent,
            fixture.blockSizesOffset,
            std::numeric_limits<std::uint32_t>::max());
        RequireStatus(
            invalidExtent,
            ogc::NifBlockDirectoryStatus::invalidBlockExtent,
            "reject block extent beyond input");

        auto tooManyStrings = fixture.bytes;
        WriteLittle(
            tooManyStrings,
            fixture.stringCountOffset,
            std::uint32_t{ 1024u * 1024u + 1u });
        RequireStatus(
            tooManyStrings,
            ogc::NifBlockDirectoryStatus::invalidStringTable,
            "reject string count above safety limit");

        auto smallStringMaximum = fixture.bytes;
        WriteLittle(
            smallStringMaximum,
            fixture.maximumStringLengthOffset,
            std::uint32_t{ 3u });
        RequireStatus(
            smallStringMaximum,
            ogc::NifBlockDirectoryStatus::invalidStringTable,
            "reject string exceeding declared maximum");

        auto tooManyGroups = fixture.bytes;
        WriteLittle(
            tooManyGroups,
            fixture.groupCountOffset,
            std::uint32_t{ 1024u * 1024u + 1u });
        RequireStatus(
            tooManyGroups,
            ogc::NifBlockDirectoryStatus::invalidGroupTable,
            "reject group count above safety limit");

        const auto parserNeutralGroups = BuildFixture(
            { "NiNode" },
            { 0u },
            { { std::byte{ 1 } } },
            {},
            { 0u, 7u },
            { 0u });
        const auto groupResult = ogc::DecodeSseNifBlockDirectory(
            parserNeutralGroups.bytes);
        Require(
            groupResult && groupResult.directory.GroupSizes().size() == 2u &&
                groupResult.directory.GroupSizes()[1] == 7u,
            "retain opaque group values without inventing partition semantics");
    }

    void TestFooterFailures()
    {
        const auto fixture = BuildFixture();

        auto tooManyRoots = fixture.bytes;
        WriteLittle(
            tooManyRoots,
            fixture.rootCountOffset,
            std::uint32_t{ 1024u * 1024u + 1u });
        RequireStatus(
            tooManyRoots,
            ogc::NifBlockDirectoryStatus::invalidFooter,
            "reject root count above safety limit");

        auto invalidRoot = fixture.bytes;
        WriteLittle(
            invalidRoot,
            fixture.rootIndicesOffset,
            std::uint32_t{ 3u });
        RequireStatus(
            invalidRoot,
            ogc::NifBlockDirectoryStatus::invalidFooter,
            "reject out-of-range root index");

        auto trailingBytes = fixture.bytes;
        trailingBytes.push_back(std::byte{ 0 });
        RequireStatus(
            trailingBytes,
            ogc::NifBlockDirectoryStatus::invalidFooter,
            "reject bytes after exact root list");
    }
}

int main()
{
    TestExactDirectoryAndSpans();
    TestRootListIsParserNeutral();
    TestEveryTruncationFails();
    TestHeaderAndTableFailures();
    TestFooterFailures();
    std::cout << "All NIF block-directory tests passed\n";
    return EXIT_SUCCESS;
}
