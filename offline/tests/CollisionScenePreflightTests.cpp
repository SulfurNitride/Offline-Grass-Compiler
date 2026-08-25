#include "ogc/CollisionScenePreflight.h"
#include "ogc/GrassSettings.h"
#include "ogc/LoadOrder.h"
#include "ogc/LandscapeRecords.h"
#include "ogc/PluginScanner.h"

#include <array>
#include <cstdint>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    constexpr std::uint32_t Type(std::string_view value) noexcept
    {
        return static_cast<std::uint32_t>(value[0]) |
            (static_cast<std::uint32_t>(value[1]) << 8u) |
            (static_cast<std::uint32_t>(value[2]) << 16u) |
            (static_cast<std::uint32_t>(value[3]) << 24u);
    }

    template <class T>
    void Append(std::vector<std::byte>& bytes, T value)
    {
        for (std::size_t index = 0u; index < sizeof(T); ++index) {
            bytes.push_back(static_cast<std::byte>(
                (static_cast<std::uint64_t>(value) >> (index * 8u)) & 0xFFu));
        }
    }

    void AppendFloat(std::vector<std::byte>& bytes, float value)
    {
        Append(bytes, std::bit_cast<std::uint32_t>(value));
    }

    void AppendText(std::vector<std::byte>& bytes, std::string_view value)
    {
        for (const auto character : value) {
            bytes.push_back(static_cast<std::byte>(character));
        }
    }

    void AppendSubrecord(
        std::vector<std::byte>& bytes,
        std::uint32_t type,
        std::span<const std::byte> data)
    {
        Append(bytes, type);
        Append(bytes, static_cast<std::uint16_t>(data.size()));
        bytes.insert(bytes.end(), data.begin(), data.end());
    }

    std::vector<std::byte> Node(
        std::uint32_t collision,
        std::vector<std::uint32_t> children = {})
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t value = 0u; value < 3u; ++value) {
            AppendFloat(bytes, static_cast<float>(value));
        }
        constexpr std::array rotation{
            1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F };
        for (const auto value : rotation) AppendFloat(bytes, value);
        AppendFloat(bytes, 1.0F);
        Append(bytes, collision);
        Append(bytes, static_cast<std::uint32_t>(children.size()));
        for (const auto child : children) Append(bytes, child);
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> CollisionObject()
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, std::uint32_t{ 3u });
        return bytes;
    }

    std::vector<std::byte> Rigid()
    {
        std::vector<std::byte> bytes(250u, std::byte{ 0 });
        for (std::size_t index = 0u; index < sizeof(std::uint32_t); ++index) {
            bytes[index] = static_cast<std::byte>((4u >> (index * 8u)) & 0xFFu);
        }
        bytes[sizeof(std::uint32_t)] = std::byte{ 7u };
        return bytes;
    }

    std::vector<std::byte> Mopp()
    {
        std::vector<std::byte> bytes;
        Append(bytes, std::uint32_t{ 5u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 1.0F);
        Append(bytes, std::uint32_t{ 0u });
        for (std::uint32_t index = 0u; index < 4u; ++index) {
            AppendFloat(bytes, 0.0F);
        }
        Append(bytes, std::uint8_t{ 2u });
        return bytes;
    }

    std::vector<std::byte> Shape()
    {
        std::vector<std::byte> bytes;
        Append(bytes, ogc::kNifNoReference);
        Append(bytes, std::uint32_t{ 0u });
        AppendFloat(bytes, 0.1F);
        Append(bytes, std::uint32_t{ 0xFFFFFFFFu });
        for (std::uint32_t index = 0u; index < 4u; ++index) {
            AppendFloat(bytes, 1.0F);
        }
        AppendFloat(bytes, 0.1F);
        for (std::uint32_t index = 0u; index < 4u; ++index) {
            AppendFloat(bytes, 1.0F);
        }
        Append(bytes, std::uint32_t{ 6u });
        return bytes;
    }

    std::vector<std::byte> CompressedMeshData()
    {
        std::vector<std::byte> bytes;
        for (std::uint32_t index = 0u; index < 4u; ++index) {
            Append(bytes, index);
        }
        AppendFloat(bytes, 0.0F);
        for (std::uint32_t index = 0u; index < 8u; ++index) {
            AppendFloat(bytes, 0.0F);
        }
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        for (std::uint32_t index = 0u; index < 4u; ++index) {
            Append(bytes, std::uint32_t{ 0u });
        }
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 3u });
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 1.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 1.0F);
        AppendFloat(bytes, 0.0F);
        AppendFloat(bytes, 0.0F);
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint16_t{ 0u });
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, std::uint16_t{ 2u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint16_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> Nif()
    {
        const std::vector<std::string_view> types{
            "NiNode", "bhkCollisionObject", "bhkRigidBody",
            "bhkMoppBvTreeShape", "bhkCompressedMeshShape",
            "bhkCompressedMeshShapeData" };
        const std::vector<std::vector<std::byte>> blocks{
            Node(ogc::kNifNoReference, { 1u }),
            Node(2u), CollisionObject(), Rigid(), Mopp(), Shape(),
            CompressedMeshData() };
        const std::array<std::uint16_t, 7u> typeIndices{
            0u, 0u, 1u, 2u, 3u, 4u, 5u };
        std::vector<std::byte> bytes;
        AppendText(bytes, "Gamebryo File Format, Version 20.2.0.7\n");
        Append(bytes, std::uint32_t{ 0x14020007u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint32_t{ 12u });
        Append(bytes, static_cast<std::uint32_t>(blocks.size()));
        Append(bytes, std::uint32_t{ 100u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, static_cast<std::uint16_t>(types.size()));
        for (const auto type : types) {
            Append(bytes, static_cast<std::uint32_t>(type.size()));
            AppendText(bytes, type);
        }
        for (const auto index : typeIndices) Append(bytes, index);
        for (const auto& block : blocks) {
            Append(bytes, static_cast<std::uint32_t>(block.size()));
        }
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        for (const auto& block : blocks) {
            bytes.insert(bytes.end(), block.begin(), block.end());
        }
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }

    std::vector<std::byte> GrassNif()
    {
        std::vector<std::byte> root;
        Append(root, ogc::kNifNoReference);
        Append(root, std::uint32_t{ 0u });
        Append(root, ogc::kNifNoReference);
        for (std::size_t index = 0u; index < 56u; ++index) {
            root.push_back(std::byte{});
        }
        Append(root, ogc::kNifNoReference);
        Append(root, std::uint32_t{ 1u });
        Append(root, std::uint32_t{ 1u });
        Append(root, std::uint32_t{ 0u });

        std::vector<std::byte> shape;
        Append(shape, ogc::kNifNoReference);
        Append(shape, std::uint32_t{ 0u });
        Append(shape, ogc::kNifNoReference);
        for (std::size_t index = 0u; index < 56u; ++index) {
            shape.push_back(std::byte{});
        }
        Append(shape, ogc::kNifNoReference);
        for (std::size_t index = 0u; index < 16u; ++index) {
            shape.push_back(std::byte{});
        }
        Append(shape, ogc::kNifNoReference);
        Append(shape, ogc::kNifNoReference);
        Append(shape, ogc::kNifNoReference);
        constexpr std::uint64_t vertexDescription =
            (std::uint64_t{ 1u } << 44u) | 4u;
        Append(shape, vertexDescription);
        Append(shape, std::uint16_t{ 1u });
        Append(shape, std::uint16_t{ 3u });
        Append(shape, std::uint32_t{ 54u });
        for (std::size_t index = 0u; index < 54u; ++index) {
            shape.push_back(std::byte{});
        }
        Append(shape, std::uint32_t{ 0u });

        constexpr std::string_view header =
            "Gamebryo File Format, Version 20.2.0.7\n";
        std::vector<std::byte> bytes;
        AppendText(bytes, header);
        Append(bytes, std::uint32_t{ 0x14020007u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint32_t{ 12u });
        Append(bytes, std::uint32_t{ 2u });
        Append(bytes, std::uint32_t{ 100u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint8_t{ 1u });
        Append(bytes, std::uint8_t{ 0u });
        Append(bytes, std::uint16_t{ 2u });
        for (const auto type : { std::string_view("NiNode"),
                                 std::string_view("BSTriShape") }) {
            Append(bytes, static_cast<std::uint32_t>(type.size()));
            AppendText(bytes, type);
        }
        Append(bytes, std::uint16_t{ 0u });
        Append(bytes, std::uint16_t{ 1u });
        Append(bytes, static_cast<std::uint32_t>(root.size()));
        Append(bytes, static_cast<std::uint32_t>(shape.size()));
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 10u });
        Append(bytes, std::uint32_t{ 10u });
        AppendText(bytes, "Scene Root");
        Append(bytes, std::uint32_t{ 0u });
        bytes.insert(bytes.end(), root.begin(), root.end());
        bytes.insert(bytes.end(), shape.begin(), shape.end());
        Append(bytes, std::uint32_t{ 1u });
        Append(bytes, std::uint32_t{ 0u });
        return bytes;
    }
    std::vector<std::byte> Bytes(std::uint8_t marker)
    {
        std::vector<std::byte> bytes(24u, std::byte{ 0 });
        bytes[0] = static_cast<std::byte>(marker);
        return bytes;
    }

    class Source final : public ogc::AssetSource
    {
    public:
        std::map<std::string, std::vector<std::byte>> entries;

        [[nodiscard]] ogc::AssetReadResult Read(
            std::string_view path) const override
        {
            const auto found = entries.find(std::string(path));
            if (found == entries.end()) {
                return { ogc::AssetReadStatus::notFound, std::string(path),
                    {}, {}, {} };
            }
            return { ogc::AssetReadStatus::found, std::string(path),
                found->second,
                { ogc::AssetSourceKind::inMemory, "synthetic", "synthetic" },
                {} };
        }
    };

    std::vector<std::byte> ExteriorCell()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 2u> flags{
            std::byte{ 0u }, std::byte{ 0u } };
        AppendSubrecord(bytes, Type("DATA"), flags);
        const std::array<std::byte, 8u> coordinates{
            std::byte{ 1u }, std::byte{ 0u }, std::byte{ 0u }, std::byte{ 0u },
            std::byte{ 2u }, std::byte{ 0u }, std::byte{ 0u }, std::byte{ 0u } };
        AppendSubrecord(bytes, Type("XCLC"), coordinates);
        return bytes;
    }

    std::vector<std::byte> PlacementCell()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 2u> flags{
            std::byte{ 0u }, std::byte{ 0u } };
        AppendSubrecord(bytes, Type("DATA"), flags);
        const std::array<std::byte, 8u> coordinates{};
        AppendSubrecord(bytes, Type("XCLC"), coordinates);
        return bytes;
    }

    std::vector<std::byte> BaseObject()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 12u> bounds{};
        AppendSubrecord(bytes, Type("OBND"), bounds);
        const std::array<std::byte, 17u> model{
            std::byte{ 'm' }, std::byte{ 'e' }, std::byte{ 's' }, std::byte{ 'h' },
            std::byte{ 'e' }, std::byte{ 's' }, std::byte{ '/' }, std::byte{ 'r' },
            std::byte{ 'e' }, std::byte{ 'a' }, std::byte{ 'd' }, std::byte{ 'y' },
            std::byte{ '.' }, std::byte{ 'n' }, std::byte{ 'i' }, std::byte{ 'f' },
            std::byte{ 0 } };
        AppendSubrecord(bytes, Type("MODL"), model);
        return bytes;
    }

    std::vector<std::byte> Reference()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 4u> base{
            std::byte{ 0x00 }, std::byte{ 0x02 }, std::byte{ 0x00 }, std::byte{ 0x00 } };
        AppendSubrecord(bytes, Type("NAME"), base);
        std::array<std::byte, 24u> transform{};
        transform[0] = std::byte{ 0 };
        transform[4] = std::byte{ 0 };
        transform[8] = std::byte{ 0 };
        AppendSubrecord(bytes, Type("DATA"), transform);
        return bytes;
    }

    std::vector<std::byte> PlacementReference()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 4u> base{
            std::byte{ 0x00 }, std::byte{ 0x03 }, std::byte{ 0x00 }, std::byte{ 0x00 } };
        AppendSubrecord(bytes, Type("NAME"), base);
        std::array<std::byte, 24u> transform{};
        const std::array<float, 6u> values{
            0.0F, -8192.0F, -16384.0F, 0.0F, 0.0F, 0.0F };
        std::memcpy(transform.data(), values.data(), sizeof(values));
        AppendSubrecord(bytes, Type("DATA"), transform);
        const float scale = 4096.0F;
        AppendSubrecord(
            bytes,
            Type("XSCL"),
            std::as_bytes(std::span(&scale, 1u)));
        return bytes;
    }

    std::vector<std::byte> Landscape()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 4u> flags{};
        AppendSubrecord(bytes, Type("DATA"), flags);
        return bytes;
    }

    std::vector<std::byte> PlacementLandscape()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 4u> flags{};
        AppendSubrecord(bytes, Type("DATA"), flags);
        std::array<std::byte, 1096u> heights{};
        AppendSubrecord(bytes, Type("VHGT"), heights);
        std::array<std::byte, ogc::kLandscapeVertexCount * 3u> normals{};
        for (std::size_t index = 0u; index < ogc::kLandscapeVertexCount; ++index) {
            normals[index * 3u + 2u] = std::byte{ 127u };
        }
        AppendSubrecord(bytes, Type("VNML"), normals);
        for (std::uint8_t quadrant = 0u;
             quadrant < ogc::kLandscapeQuadrantCount;
             ++quadrant) {
            std::array<std::byte, 8u> layer{};
            const std::uint32_t texture = 0x200u;
            std::memcpy(layer.data(), &texture, sizeof(texture));
            layer[4] = static_cast<std::byte>(quadrant);
            AppendSubrecord(bytes, Type("BTXT"), layer);
        }
        return bytes;
    }

    std::vector<std::byte> PlacementGrass()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 12u> bounds{};
        AppendSubrecord(bytes, Type("OBND"), bounds);
        const std::array<std::byte, 18u> model{
            std::byte{ 'm' }, std::byte{ 'e' }, std::byte{ 's' }, std::byte{ 'h' },
            std::byte{ 'e' }, std::byte{ 's' }, std::byte{ '/' }, std::byte{ 'g' },
            std::byte{ 'r' }, std::byte{ 'a' }, std::byte{ 's' }, std::byte{ 's' },
            std::byte{ '.' }, std::byte{ 'n' }, std::byte{ 'i' }, std::byte{ 'f' },
            std::byte{ 0 }, std::byte{ 0 } };
        AppendSubrecord(bytes, Type("MODL"), model);
        std::array<std::byte, 32u> data{};
        data[0] = std::byte{ 255u };
        data[1] = std::byte{ 0u };
        data[2] = std::byte{ 90u };
        const float positionRange = 256.0F;
        const float heightRange = 0.25F;
        const float colorRange = 0.0F;
        const float wavePeriod = 60.0F;
        std::memcpy(data.data() + 12u, &positionRange, sizeof(positionRange));
        std::memcpy(data.data() + 16u, &heightRange, sizeof(heightRange));
        std::memcpy(data.data() + 20u, &colorRange, sizeof(colorRange));
        std::memcpy(data.data() + 24u, &wavePeriod, sizeof(wavePeriod));
        data[28] = std::byte{ 0u };
        AppendSubrecord(bytes, Type("DATA"), data);
        return bytes;
    }

    std::vector<std::byte> PlacementTexture()
    {
        std::vector<std::byte> bytes;
        const std::array<std::byte, 4u> grass{
            std::byte{ 0x00 }, std::byte{ 0x01 }, std::byte{ 0x00 }, std::byte{ 0x00 } };
        AppendSubrecord(bytes, Type("GNAM"), grass);
        return bytes;
    }

    void AppendRecord(
        std::vector<std::byte>& bytes,
        std::uint32_t type,
        std::uint32_t formId,
        std::span<const std::byte> payload)
    {
        Append(bytes, type);
        Append(bytes, static_cast<std::uint32_t>(payload.size()));
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, formId);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        bytes.insert(bytes.end(), payload.begin(), payload.end());
    }

    void AppendGroup(
        std::vector<std::byte>& bytes,
        std::uint32_t label,
        std::uint32_t groupType,
        std::span<const std::byte> children)
    {
        Append(bytes, Type("GRUP"));
        Append(bytes, static_cast<std::uint32_t>(24u + children.size()));
        Append(bytes, label);
        Append(bytes, groupType);
        Append(bytes, std::uint32_t{ 0u });
        Append(bytes, std::uint32_t{ 0u });
        bytes.insert(bytes.end(), children.begin(), children.end());
    }

    struct FixturePlugin
    {
        ogc::ScannedPluginSnapshot snapshot;
    };

    std::vector<std::byte> MakeNonemptyPluginBytes(
        std::size_t referenceCount = 1u)
    {
        std::vector<std::byte> bytes;
        AppendRecord(
            bytes, Type("TES4"), 0u,
            std::span<const std::byte>{});
        AppendRecord(
            bytes, Type("STAT"), 0x200u, BaseObject());
        std::vector<std::byte> childRecords;
        AppendRecord(
            childRecords, Type("WRLD"), 0x3Cu,
            std::span<const std::byte>{});
        std::vector<std::byte> cellRecords;
        AppendRecord(
            cellRecords, Type("CELL"), 0x100u, ExteriorCell());
        std::vector<std::byte> placedRecords;
        for (std::size_t index = 0u; index < referenceCount; ++index) {
            AppendRecord(
                placedRecords,
                Type("REFR"),
                static_cast<std::uint32_t>(0x1000u + index),
                Reference());
        }
        std::vector<std::byte> landscapeRecords;
        AppendRecord(
            landscapeRecords, Type("LAND"), 0x400u, Landscape());
        std::vector<std::byte> cellChildren;
        AppendGroup(cellChildren, 0x100u, 8u, landscapeRecords);
        AppendGroup(cellChildren, 0x100u, 9u, placedRecords);
        cellRecords.insert(cellRecords.end(), cellChildren.begin(), cellChildren.end());
        AppendGroup(childRecords, 0x100u, 6u, cellRecords);
        AppendGroup(bytes, 0x3Cu, 1u, childRecords);
        return bytes;
    }

    std::vector<std::byte> MakePlacementPluginBytes()
    {
        std::vector<std::byte> bytes;
        AppendRecord(
            bytes, Type("TES4"), 0u, std::span<const std::byte>{});
        AppendRecord(bytes, Type("GRAS"), 0x100u, PlacementGrass());
        AppendRecord(bytes, Type("LTEX"), 0x200u, PlacementTexture());
        AppendRecord(bytes, Type("STAT"), 0x300u, BaseObject());
        std::vector<std::byte> childRecords;
        AppendRecord(
            childRecords, Type("WRLD"), 0x3Cu,
            std::span<const std::byte>{});
        std::vector<std::byte> cellRecords;
        AppendRecord(cellRecords, Type("CELL"), 0x400u, PlacementCell());
        std::vector<std::byte> placedRecords;
        AppendRecord(
            placedRecords, Type("REFR"), 0x1000u, PlacementReference());
        std::vector<std::byte> landscapeRecords;
        AppendRecord(
            landscapeRecords, Type("LAND"), 0x500u, PlacementLandscape());
        std::vector<std::byte> cellChildren;
        AppendGroup(cellChildren, 0x400u, 8u, landscapeRecords);
        AppendGroup(cellChildren, 0x400u, 9u, placedRecords);
        cellRecords.insert(
            cellRecords.end(), cellChildren.begin(), cellChildren.end());
        AppendGroup(childRecords, 0x3Cu, 6u, cellRecords);
        AppendGroup(bytes, 0x3Cu, 1u, childRecords);
        return bytes;
    }

    FixturePlugin MakeNonemptyPlugin(std::size_t referenceCount = 1u)
    {
        auto snapshot = ogc::ScanPluginSnapshot(
            MakeNonemptyPluginBytes(referenceCount), "synthetic.esm");
        Require(static_cast<bool>(snapshot), "nonempty synthetic plugin scan");
        return FixturePlugin{ std::move(*snapshot.value) };
    }

    void TestScannedSnapshotIdentity()
    {
        static_assert(std::is_same_v<
            decltype(std::declval<const ogc::ScannedPluginSnapshot&>().Bytes()),
            std::span<const std::byte>>);
        static_assert(std::is_same_v<
            decltype(std::declval<const ogc::ScannedPluginSnapshot&>().Index()),
            const ogc::PluginIndex&>);
        static_assert(std::is_same_v<
            decltype(std::declval<const ogc::ScannedPluginSnapshot&>().Header()),
            const ogc::PluginHeader&>);
        const auto firstScan = ogc::ScanPluginSnapshot(
            MakeNonemptyPluginBytes(1u), "first.esm");
        const auto secondScan = ogc::ScanPluginSnapshot(
            MakeNonemptyPluginBytes(2u), "second.esm");
        Require(static_cast<bool>(firstScan), "first nonempty scan");
        Require(static_cast<bool>(secondScan), "second nonempty scan");
        const std::array<ogc::AssetSourcePtr, 0> sources{};

        const auto firstDigest = firstScan.value->Sha256();
        const std::array firstSnapshots{ &*firstScan.value };
        const auto ready = ogc::BuildCollisionScenePreflight(
            firstSnapshots,
            sources);
        Require(static_cast<bool>(ready), "matching scanned snapshot is accepted");

        auto mutated = MakeNonemptyPluginBytes(1u);
        mutated.back() = std::byte{ 1u };
        const auto mutatedScan = ogc::ScanPluginSnapshot(
            std::move(mutated), "mutated.esm");
        Require(static_cast<bool>(mutatedScan), "mutated snapshot scan");
        const auto mutatedResult = ogc::BuildCollisionScenePreflight(
            std::array{ &*mutatedScan.value },
            sources);
        Require(
            static_cast<bool>(mutatedResult) &&
                mutatedScan.value->Sha256() != firstDigest,
            "mutated payload has an independent snapshot identity");
        Require(
            firstScan.value->Bytes().front() == std::byte{ 'T' } &&
                firstScan.value->Sha256() == firstDigest,
            "mutating a replacement payload cannot alter an existing snapshot");

        const auto reordered = ogc::BuildCollisionScenePreflight(
            std::array{ &*secondScan.value, &*firstScan.value }, sources);
        Require(
            static_cast<bool>(reordered),
            "snapshot pointer ordering is the supported load-order input");

        const auto malformed = ogc::ScanPluginSnapshot(
            std::vector<std::byte>{ std::byte{ 0x01u } }, "malformed.esm");
        Require(
            !malformed && !malformed.value.has_value(),
            "malformed scan produces no opaque snapshot");
        const auto headerFailure = ogc::ScanPluginSnapshot(
            Bytes(3u), "header-failure.esm");
        Require(
            !headerFailure && !headerFailure.value.has_value(),
            "failed header decode produces no opaque snapshot");
    }

    void TestNonemptyReadyDirectSlice()
    {
        static_assert(!std::is_copy_constructible_v<
            ogc::CollisionScenePreflightCellSnapshot>);
        static_assert(!std::is_copy_assignable_v<
            ogc::CollisionScenePreflightCellSnapshot>);
        static_assert(std::is_move_constructible_v<
            ogc::CollisionScenePreflightCellSnapshot>);
        static_assert(std::is_same_v<
            decltype(std::declval<const ogc::CollisionScenePreflightCellSnapshot&>()
                .Scene()),
            const ogc::NifCollisionCellSceneResult*>);
        static_assert(std::is_same_v<
            decltype(std::declval<const ogc::CollisionScenePreflightCellSnapshot&>()
                .Provider()),
            const ogc::NormalizedCollisionSceneProvider*>);

        auto fixture = MakeNonemptyPlugin();

        auto source = std::make_shared<Source>();
        source->entries.emplace("meshes/ready.nif", Nif());
        const ogc::AssetSourcePtr sourcePtr = source;
        const std::array<ogc::AssetSourcePtr, 1> sources{ sourcePtr };
        const std::array snapshots{ &fixture.snapshot };
        const auto preflight = ogc::BuildCollisionScenePreflight(
            snapshots, sources);
        Require(static_cast<bool>(preflight), "nonempty preflight prerequisites");

        const ogc::GrassSceneCellIdentity identity{
            { "synthetic.esm", 0x3Cu },
            { "synthetic.esm", 0x100u },
            { 1, 2 },
        };
        Require(
            preflight.context.FindCell(identity).has_value(),
            "preflight indexes the exact FormKey and coordinates");
        auto owned = ogc::BuildCollisionScenePreflightCellSnapshot(
            preflight.context, identity);
        Require(static_cast<bool>(owned),
            "owned preflight snapshot/provider is ready");
        Require(
            owned.summary.providerReady &&
                owned.summary.providerSceneCount == 1u &&
                owned.summary.providerQueryHitWorkspace != 0u,
            "owned preflight reports bounded provider evidence");
        Require(owned.snapshot.has_value(),
            "ready preflight retains one transactional owned snapshot");
        const auto* scene = owned.snapshot->Scene();
        const auto* provider = owned.snapshot->Provider();
        Require(scene != nullptr && provider != nullptr &&
                    scene->identity == identity && scene->triangles.size() == 1u &&
                    scene->bodies.size() == 1u &&
                    scene->triangles.front().key.body ==
                        scene->bodies.front().bodyId,
            "owned scene binds identity, triangle, and stable body metadata");
        const auto availability = owned.snapshot->CheckScene(identity);
        Require(availability.status == ogc::NgioProviderStatus::ready &&
                    availability.reportedIdentity != nullptr &&
                    *availability.reportedIdentity == identity,
            "owned provider checks the exact FormKey and coordinates");
        const ogc::GrassSceneCellIdentity absentIdentity{
            { "synthetic.esm", 0x3Cu },
            { "synthetic.esm", 0x100u },
            { 9, 10 },
        };
        Require(owned.snapshot->CheckScene(absentIdentity).status ==
                    ogc::NgioProviderStatus::unsupported,
            "owned provider refuses an absent cell identity");
        ogc::NgioCastRequest ray{};
        ray.shape = ogc::NgioCastShape::ray;
        ray.start = { 0.25F, 2.25F, -1.0F };
        ray.end = { 0.25F, 2.25F, 7.0F };
        ray.verticalSpan = 8.0F;
        const auto firstQuery = owned.snapshot->QueryRay(identity, ray);
        Require(firstQuery.status == ogc::NgioProviderStatus::ready &&
                    firstQuery.hits.size() == 1u &&
                    firstQuery.bodies.size() == 1u &&
                    firstQuery.hits.front().bodyId ==
                        scene->triangles.front().key.body &&
                    firstQuery.bodies.front().bodyId ==
                        scene->bodies.front().bodyId,
            "owned provider ray query hits the expected normalized triangle body");
        const auto firstHitBody = firstQuery.hits.front().bodyId;
        const auto firstHitOrder = firstQuery.hits.front().collectorOrder;
        const auto firstHitFraction = firstQuery.hits.front().fraction;
        const auto firstHitPosition = firstQuery.hits.front().position;
        const auto firstHitNormal = firstQuery.hits.front().normal;
        const auto firstHitCount = firstQuery.hits.size();
        const auto repeatedQuery = owned.snapshot->QueryRay(identity, ray);
        Require(repeatedQuery.status == firstQuery.status &&
                    repeatedQuery.hits.size() == firstHitCount &&
                    repeatedQuery.hits.front().bodyId == firstHitBody &&
                    repeatedQuery.hits.front().collectorOrder ==
                        firstHitOrder &&
                    repeatedQuery.hits.front().fraction ==
                        firstHitFraction &&
                    repeatedQuery.hits.front().position == firstHitPosition &&
                    repeatedQuery.hits.front().normal == firstHitNormal,
            "owned provider ray query is deterministic");
        auto movedSnapshot = std::move(*owned.snapshot);
        Require(movedSnapshot.Provider() != nullptr &&
                    movedSnapshot.QueryRay(identity, ray).status ==
                        ogc::NgioProviderStatus::ready,
            "move-only snapshot preserves its owned provider");
        Require(owned.snapshot->Provider() == nullptr &&
                    owned.snapshot->QueryRay(identity, ray).status ==
                        ogc::NgioProviderStatus::unsupported,
            "moved-from snapshot refuses queries safely");

        const auto cell = ogc::BuildCollisionScenePreflightCell(
            preflight.context, identity);
        Require(
            cell.status == ogc::CollisionScenePreflightCellStatus::ready &&
                cell.referenceStatus ==
                    ogc::NifCollisionReferencePlacementStatus::
                        normalizedReferenceSpaceReady &&
                cell.counters.references == 1u &&
                cell.counters.directCandidates == 1u &&
                cell.counters.normalizedReferences == 1u &&
                cell.counters.triangles == 1u && cell.bodies == 1u &&
                cell.retainedBytes != 0u && !cell.nativeSceneComplete &&
                cell.unresolvedPhysicalBlockers ==
                    ogc::PhysicalReferenceBlocker::largeReferenceMergeUnknown,
            "nonempty preflight reaches one ready normalized direct slice");
        Require(cell.providerReady && cell.providerSceneCount == 1u &&
                    cell.providerQueryHitWorkspace != 0u,
            "counter-only projection preserves provider readiness evidence");
        const auto repeated = ogc::BuildCollisionScenePreflightCell(
            preflight.context, identity);
        Require(
            repeated.status == cell.status &&
                repeated.counters.triangles == cell.counters.triangles &&
                repeated.bodies == cell.bodies &&
                repeated.retainedBytes == cell.retainedBytes,
            "repeated cell assembly is deterministic without retained transformed geometry");
    }

    void TestKnownEmptyProviderScene()
    {
        auto fixture = MakeNonemptyPlugin(0u);
        auto source = std::make_shared<Source>();
        source->entries.emplace("meshes/ready.nif", Nif());
        const std::array<ogc::AssetSourcePtr, 1> sources{
            static_cast<ogc::AssetSourcePtr>(source) };
        const std::array snapshots{ &fixture.snapshot };
        const auto preflight = ogc::BuildCollisionScenePreflight(
            snapshots, sources);
        Require(static_cast<bool>(preflight),
            "empty-cell preflight prerequisites");
        const ogc::GrassSceneCellIdentity identity{
            { "synthetic.esm", 0x3Cu },
            { "synthetic.esm", 0x100u },
            { 1, 2 },
        };
        const auto owned = ogc::BuildCollisionScenePreflightCellSnapshot(
            preflight.context, identity);
        Require(static_cast<bool>(owned) && owned.snapshot.has_value() &&
                    owned.summary.counters.references == 0u &&
                    owned.summary.counters.triangles == 0u &&
                    owned.summary.providerReady &&
                    owned.summary.providerSceneCount == 1u &&
                    owned.summary.nativeSceneComplete == false,
            "known empty cell remains a ready normalized provider scene");
        ogc::NgioCastRequest ray{};
        ray.shape = ogc::NgioCastShape::ray;
        ray.start = { 0.25F, 2.25F, -1.0F };
        ray.end = { 0.25F, 2.25F, 7.0F };
        ray.verticalSpan = 8.0F;
        const auto query = owned.snapshot->QueryRay(identity, ray);
        Require(query.status == ogc::NgioProviderStatus::noHit &&
                    query.hits.empty() && query.bodies.empty(),
            "known empty provider scene returns deterministic no-hit");
    }

    int WriteCliFixture(
        const std::filesystem::path& root,
        std::size_t referenceCount)
    {
        std::error_code error;
        if (!std::filesystem::create_directories(root / "assets" / "meshes", error) &&
            error) {
            std::cerr << "fixture directory creation failed: " << error.message() << '\n';
            return EXIT_FAILURE;
        }
        const auto pluginPath = root / "fixture.esm";
        const auto nifPath = root / "assets" / "meshes" / "ready.nif";
        if (std::filesystem::exists(pluginPath) ||
            std::filesystem::exists(nifPath)) {
            std::cerr << "fixture output already exists\n";
            return EXIT_FAILURE;
        }
        const auto pluginBytes = MakeNonemptyPluginBytes(referenceCount);
        const auto nif = Nif();
        std::ofstream plugin(pluginPath, std::ios::binary);
        std::ofstream asset(nifPath, std::ios::binary);
        if (!plugin || !asset) {
            std::cerr << "fixture output open failed\n";
            return EXIT_FAILURE;
        }
        plugin.write(
            reinterpret_cast<const char*>(pluginBytes.data()),
            static_cast<std::streamsize>(pluginBytes.size()));
        asset.write(
            reinterpret_cast<const char*>(nif.data()),
            static_cast<std::streamsize>(nif.size()));
        if (!plugin || !asset) {
            std::cerr << "fixture output write failed\n";
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }

    int WriteCliPlacementFixture(const std::filesystem::path& root)
    {
        std::error_code error;
        if (!std::filesystem::create_directories(
                root / "assets" / "meshes", error) && error) {
            std::cerr << "placement fixture directory creation failed: "
                      << error.message() << '\n';
            return EXIT_FAILURE;
        }
        const auto pluginPath = root / "fixture.esm";
        const auto nifPath = root / "assets" / "meshes" / "ready.nif";
        const auto grassPath = root / "assets" / "meshes" / "grass.nif";
        if (std::filesystem::exists(pluginPath) ||
            std::filesystem::exists(nifPath) ||
            std::filesystem::exists(grassPath)) {
            std::cerr << "placement fixture output already exists\n";
            return EXIT_FAILURE;
        }
        const auto pluginBytes = MakePlacementPluginBytes();
        const auto nif = Nif();
        const auto grassNif = GrassNif();
        std::ofstream plugin(pluginPath, std::ios::binary);
        std::ofstream asset(nifPath, std::ios::binary);
        std::ofstream grassAsset(grassPath, std::ios::binary);
        if (!plugin || !asset || !grassAsset) {
            std::cerr << "placement fixture output open failed\n";
            return EXIT_FAILURE;
        }
        plugin.write(
            reinterpret_cast<const char*>(pluginBytes.data()),
            static_cast<std::streamsize>(pluginBytes.size()));
        asset.write(
            reinterpret_cast<const char*>(nif.data()),
            static_cast<std::streamsize>(nif.size()));
        grassAsset.write(
            reinterpret_cast<const char*>(grassNif.data()),
            static_cast<std::streamsize>(grassNif.size()));
        return plugin && asset && grassAsset ? EXIT_SUCCESS : EXIT_FAILURE;
    }
}

int main(int argc, char** argv)
{
    if (argc == 3 && std::string_view(argv[1]) == "--write-cli-fixture") {
        return WriteCliFixture(argv[2], 1u);
    }
    if (argc == 3 && std::string_view(argv[1]) ==
            "--write-cli-placement-fixture") {
        return WriteCliPlacementFixture(argv[2]);
    }
    if (argc == 3 && std::string_view(argv[1]) ==
            "--write-cli-failure-fixture") {
        return WriteCliFixture(argv[2], 4097u);
    }
    if (argc != 1) {
        std::cerr << "usage: offline_collision_scene_preflight_tests "
                     "[--write-cli-fixture DIR | --write-cli-placement-fixture DIR | "
                     "--write-cli-failure-fixture DIR]\n";
        return EXIT_FAILURE;
    }
    TestScannedSnapshotIdentity();
    TestNonemptyReadyDirectSlice();
    TestKnownEmptyProviderScene();
    const std::array<ogc::AssetSourcePtr, 0> sources{};

    const std::array<const ogc::ScannedPluginSnapshot*, 0> plugins{};
    const auto empty = ogc::BuildCollisionScenePreflight(
        plugins, sources);
    Require(
        empty.status == ogc::CollisionScenePreflightBuildStatus::invalidInput,
        "empty collision preflight refuses without a scanned snapshot");

    auto fixture = MakeNonemptyPlugin();
    const std::array fixtureSnapshots{ &fixture.snapshot };
    const auto ready = ogc::BuildCollisionScenePreflight(
        fixtureSnapshots, sources);
    Require(static_cast<bool>(ready), "missing-cell context prerequisites");

    const ogc::GrassSceneCellIdentity identity{
        { "synthetic.esm", 0x3Cu },
        { "synthetic.esm", 0x100u },
        { 99, 100 },
    };
    const auto missing = ogc::BuildCollisionScenePreflightCell(
        ready.context, identity);
    Require(
        missing.status ==
                ogc::CollisionScenePreflightCellStatus::missingPhysicalCell &&
            !missing.nativeSceneComplete && missing.counters.triangles == 0u,
        "missing cell is an explicit non-ready preflight result");

    const std::array nullSnapshot{
        static_cast<const ogc::ScannedPluginSnapshot*>(nullptr) };
    const auto mismatch = ogc::BuildCollisionScenePreflight(
        nullSnapshot, sources);
    Require(
        mismatch.status ==
                ogc::CollisionScenePreflightBuildStatus::invalidInput &&
            !mismatch.error.empty(),
        "null snapshot input refuses globally");
    return EXIT_SUCCESS;
}
