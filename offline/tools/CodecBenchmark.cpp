#include "ogc/PackedInstance.h"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <vector>

int main(int argc, char** argv)
{
    std::size_t iterations = 10'000'000;
    if (argc == 2) {
        iterations = static_cast<std::size_t>(std::strtoull(argv[1], nullptr, 10));
    }

    const ogc::PackedInstance prototype{
        { 0x701C, 0xEFD5, 0x65B3, 0x3B4F,
          0x3032, 0x3BED, 0xA912, 0x285C,
          0xBBEC, 0x303F, 0x2912, 0x3BFD,
          0x29B2, 0x30E5, 0x0000, 0x0000 }
    };
    constexpr std::size_t kDatasetSize = 4096;
    std::vector<ogc::PackedInstance> records(kDatasetSize, prototype);
    for (std::size_t index = 0; index < records.size(); ++index) {
        records[index].words[13] = static_cast<std::uint16_t>(
            0x2000u + (index & 0x0FFFu));
    }

    double checksum = 0.0;
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t index = 0; index < iterations; ++index) {
        const auto decoded = ogc::DecodeInstance(
            records[index & (kDatasetSize - 1)]);
        checksum += decoded.blockCoordinates[index % 3] + decoded.orientation[index % 9];
        checksum += decoded.heightVariation;
    }
    const auto elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start).count();

    std::cout << "decoded " << iterations << " records in " << elapsed
              << " seconds (" << static_cast<double>(iterations) / elapsed
              << " records/second), checksum=" << checksum << '\n';
    return EXIT_SUCCESS;
}
