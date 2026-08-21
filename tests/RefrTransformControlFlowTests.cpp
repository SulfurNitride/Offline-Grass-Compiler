#include "RefrTransformControlFlow.h"

#include <array>
#include <cstddef>
#include <iostream>

using grass_oracle::refr_control_flow::Scan;
using grass_oracle::refr_control_flow::kMaximumFunctionBytes;

namespace
{
    int failures = 0;

    void Check(bool condition, const char* expression, int line)
    {
        if (!condition) {
            std::cerr << "FAIL line " << line << ": " << expression << '\n';
            ++failures;
        }
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    void CompleteE8IsNotTailTransfer()
    {
        constexpr std::array bytes{ std::byte{ 0xE8 }, std::byte{ 0x01 },
            std::byte{ 0x00 }, std::byte{ 0x00 }, std::byte{ 0x00 } };
        const auto result = Scan(bytes);
        CHECK(result.complete);
        CHECK(!result.truncated);
        CHECK(!result.rangeCapped);
        CHECK(!result.unsafe);
    }

    void IndirectCallAndJumpsFailClosed()
    {
        constexpr std::array call{ std::byte{ 0xFF }, std::byte{ 0xD0 } };
        constexpr std::array farCall{ std::byte{ 0xFF }, std::byte{ 0x18 } };
        constexpr std::array jump{ std::byte{ 0xFF }, std::byte{ 0xE0 } };
        constexpr std::array farJump{ std::byte{ 0xFF }, std::byte{ 0x28 } };
        CHECK(!Scan(call).complete);
        CHECK(!Scan(farCall).complete);
        CHECK(!Scan(jump).complete);
        CHECK(!Scan(farJump).complete);
        CHECK(Scan(call).unsafe);
        CHECK(Scan(farCall).unsafe);
        CHECK(Scan(jump).unsafe);
        CHECK(Scan(farJump).unsafe);
    }

    void RelativeTailTransfersFailClosed()
    {
        constexpr std::array nearJump{ std::byte{ 0xE9 }, std::byte{ 0x00 },
            std::byte{ 0x00 }, std::byte{ 0x00 }, std::byte{ 0x00 } };
        constexpr std::array shortJump{ std::byte{ 0xEB }, std::byte{ 0x00 } };
        CHECK(!Scan(nearJump).complete);
        CHECK(!Scan(shortJump).complete);
        CHECK(Scan(nearJump).unsafe);
        CHECK(Scan(shortJump).unsafe);
    }

    void TruncationAndRangeCapAreReported()
    {
        constexpr std::array truncatedE8{ std::byte{ 0xE8 }, std::byte{ 0x00 } };
        constexpr std::array truncatedJump{ std::byte{ 0xEB } };
        CHECK(Scan(truncatedE8).truncated);
        CHECK(Scan(truncatedJump).truncated);
        CHECK(Scan(truncatedE8).unsafe);
        CHECK(Scan(truncatedJump).unsafe);

        const std::array<std::byte, kMaximumFunctionBytes + 1u> oversized{};
        const auto result = Scan(oversized);
        CHECK(!result.complete);
        CHECK(result.rangeCapped);
        CHECK(result.unsafe);
    }
}

int main()
{
    CompleteE8IsNotTailTransfer();
    IndirectCallAndJumpsFailClosed();
    RelativeTailTransfersFailClosed();
    TruncationAndRangeCapAreReported();
    return failures == 0 ? 0 : 1;
}
