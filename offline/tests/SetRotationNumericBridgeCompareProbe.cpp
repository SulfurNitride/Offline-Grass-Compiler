#include "ogc/SetRotationNumericBridge.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace
{
    constexpr std::size_t kRecordCount = 39;
    constexpr std::size_t kInputWordCount = 4;
    constexpr std::size_t kOutputWordCount = 12;
    constexpr std::size_t kWordCount = kInputWordCount + kOutputWordCount;
    constexpr std::size_t kMaxLineBytes = 512;

    struct Record
    {
        std::uint32_t index{};
        std::array<std::uint32_t, kInputWordCount> input{};
        std::array<std::uint32_t, kOutputWordCount> expected{};
    };

    // Read a line into fixed storage.  This probe is fed private words by a
    // trusted controller, but the parser remains bounded when exercised with
    // hostile stdin in tests.
    bool ReadLine(
        std::array<char, kMaxLineBytes + 1>& storage,
        std::size_t& length,
        bool& hadInput)
    {
        length = 0;
        hadInput = false;
        for (;;) {
            const int value = std::cin.get();
            if (value == std::char_traits<char>::eof()) {
                return hadInput;
            }
            hadInput = true;
            if (value == '\n') {
                storage[length] = '\0';
                return true;
            }
            if (value < 0 || value > 0x7F || length == kMaxLineBytes) {
                return false;
            }
            storage[length++] = static_cast<char>(value);
        }
    }

    bool NextToken(std::string_view line, std::size_t& cursor, std::string_view& token)
    {
        if (cursor >= line.size()) {
            return false;
        }
        const std::size_t start = cursor;
        while (cursor < line.size() && line[cursor] != ' ') {
            if (line[cursor] == '\t' || line[cursor] == '\r') {
                return false;
            }
            ++cursor;
        }
        token = line.substr(start, cursor - start);
        if (token.empty()) {
            return false;
        }
        if (cursor < line.size()) {
            ++cursor;
            if (cursor == line.size()) {
                return false;
            }
        }
        return true;
    }

    bool ParseUnsigned(
        std::string_view token,
        int base,
        std::uint32_t maximum,
        std::uint32_t& value)
    {
        if (token.empty()) {
            return false;
        }
        std::uint32_t parsed{};
        const char* begin = token.data();
        const char* end = begin + token.size();
        const auto result = std::from_chars(begin, end, parsed, base);
        if (result.ec != std::errc{} || result.ptr != end || parsed > maximum) {
            return false;
        }
        value = parsed;
        return true;
    }

    bool ParseRecord(std::string_view line, std::uint32_t expectedIndex, Record& record)
    {
        std::size_t cursor = 0;
        std::string_view token;
        if (!NextToken(line, cursor, token) ||
            !ParseUnsigned(token, 10, static_cast<std::uint32_t>(kRecordCount - 1), record.index) ||
            record.index != expectedIndex) {
            return false;
        }
        for (std::size_t word = 0; word < kWordCount; ++word) {
            if (!NextToken(line, cursor, token)) {
                return false;
            }
            std::uint32_t value{};
            if (token.size() != 8 || !ParseUnsigned(token, 16, 0xFFFFFFFFu, value)) {
                return false;
            }
            if (word < kInputWordCount) {
                record.input[word] = value;
            } else {
                record.expected[word - kInputWordCount] = value;
            }
        }
        return cursor == line.size();
    }

    int Refuse()
    {
        std::cerr << "compare-protocol-refused\n";
        return EXIT_FAILURE;
    }

    const char* StatusName(const ogc::SetRotationNumericBridgeStatus status) noexcept
    {
        using Status = ogc::SetRotationNumericBridgeStatus;
        switch (status) {
        case Status::numericReady:
            return "numericReady";
        case Status::inputWordInvalid:
            return "inputWordInvalid";
        case Status::inputNonFinite:
            return "inputNonFinite";
        case Status::inputNonzeroSubnormal:
            return "inputNonzeroSubnormal";
        case Status::inputComponentOutOfSupportedDomain:
            return "inputComponentOutOfSupportedDomain";
        case Status::intermediateNonFinite:
            return "intermediateNonFinite";
        case Status::intermediateNonzeroSubnormal:
            return "intermediateNonzeroSubnormal";
        case Status::arithmeticOverflow:
            return "arithmeticOverflow";
        case Status::outputEnvelopeExceeded:
            return "outputEnvelopeExceeded";
        case Status::internalInvariantFailure:
            return "internalInvariantFailure";
        }
        return "unknownStatus";
    }
}

int main()
{
    std::array<char, kMaxLineBytes + 1> storage{};
    std::size_t length = 0;
    bool hadInput = false;
    std::size_t matchedLanes = 0;
    std::size_t refusedRecords = 0;
    std::size_t mismatchRecords = 0;
    for (std::uint32_t index = 0; index < kRecordCount; ++index) {
        if (!ReadLine(storage, length, hadInput) || !hadInput) {
            return Refuse();
        }
        Record record{};
        if (!ParseRecord(std::string_view(storage.data(), length), index, record)) {
            return Refuse();
        }
        const auto result = ogc::EvaluateSetRotationNumericBridge(
            ogc::SetRotationNumericBridgeInput{record.input});
        if (result.status != ogc::SetRotationNumericBridgeStatus::numericReady) {
            ++refusedRecords;
            std::cout << index << " refused-" << StatusName(result.status) << '\n';
        } else if (result.outputWords != record.expected) {
            ++mismatchRecords;
            std::cout << index << " output-mismatch\n";
        } else {
            matchedLanes += kOutputWordCount;
            std::cout << index << " matched\n";
        }
    }
    if (ReadLine(storage, length, hadInput) && hadInput) {
        return Refuse();
    }
    if (!std::cin.eof()) {
        return Refuse();
    }
    std::cout << "summary matched_lanes=" << matchedLanes
              << " refused_records=" << refusedRecords
              << " mismatched_records=" << mismatchRecords << '\n';
    return EXIT_SUCCESS;
}
