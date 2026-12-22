#include "ogc/grass/PackedInstance.h"

#include "ogc/grass/Half.h"

namespace ogc
{
    DecodedInstance DecodeInstance(const PackedInstance& packed) noexcept
    {
        DecodedInstance decoded{};
        for (std::size_t index = 0; index < 3; ++index) {
            decoded.blockCoordinates[index] = DecodeBinary16(packed.words[index]);
        }
        decoded.lighting = DecodeBinary16(packed.words[3]);
        for (std::size_t index = 0; index < decoded.orientation.size(); ++index) {
            decoded.orientation[index] = DecodeBinary16(packed.words[index + 4]);
        }
        decoded.heightVariation = DecodeBinary16(packed.words[13]);
        decoded.reserved = { packed.words[14], packed.words[15] };
        return decoded;
    }

    PackedInstance EncodeInstance(const DecodedInstance& decoded) noexcept
    {
        PackedInstance packed{};
        for (std::size_t index = 0; index < 3; ++index) {
            packed.words[index] = EncodeBinary16(decoded.blockCoordinates[index]);
        }
        packed.words[3] = EncodeBinary16(decoded.lighting);
        for (std::size_t index = 0; index < decoded.orientation.size(); ++index) {
            packed.words[index + 4] = EncodeBinary16(decoded.orientation[index]);
        }
        packed.words[13] = EncodeBinary16(decoded.heightVariation);
        packed.words[14] = decoded.reserved[0];
        packed.words[15] = decoded.reserved[1];
        return packed;
    }

    std::uint64_t UpdatePackedWordsFnv1a64(
        std::uint64_t digest,
        std::span<const std::uint16_t> words) noexcept
    {
        constexpr std::uint64_t prime = 1099511628211ull;
        for (const auto word : words) {
            digest ^= static_cast<std::uint8_t>(word & 0xFFu);
            digest *= prime;
            digest ^= static_cast<std::uint8_t>(word >> 8u);
            digest *= prime;
        }
        return digest;
    }
}
