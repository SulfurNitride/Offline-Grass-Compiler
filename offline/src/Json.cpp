#include "ogc/Json.h"

#include <cstddef>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool Continuation(unsigned char value) noexcept
        {
            return (value & 0xC0u) == 0x80u;
        }

        [[nodiscard]] std::size_t ValidUtf8Length(
            std::string_view value,
            std::size_t index) noexcept
        {
            const auto first = static_cast<unsigned char>(value[index]);
            const auto available = value.size() - index;
            if (first < 0x80u) return 1u;
            if (first >= 0xC2u && first <= 0xDFu && available >= 2u) {
                return Continuation(static_cast<unsigned char>(value[index + 1u])) ?
                    2u : 0u;
            }
            if (first >= 0xE0u && first <= 0xEFu && available >= 3u) {
                const auto second = static_cast<unsigned char>(value[index + 1u]);
                const auto third = static_cast<unsigned char>(value[index + 2u]);
                const auto secondValid = first == 0xE0u ?
                    second >= 0xA0u && second <= 0xBFu :
                    first == 0xEDu ? second >= 0x80u && second <= 0x9Fu :
                    Continuation(second);
                return secondValid && Continuation(third) ? 3u : 0u;
            }
            if (first >= 0xF0u && first <= 0xF4u && available >= 4u) {
                const auto second = static_cast<unsigned char>(value[index + 1u]);
                const auto third = static_cast<unsigned char>(value[index + 2u]);
                const auto fourth = static_cast<unsigned char>(value[index + 3u]);
                const auto secondValid = first == 0xF0u ?
                    second >= 0x90u && second <= 0xBFu :
                    first == 0xF4u ? second >= 0x80u && second <= 0x8Fu :
                    Continuation(second);
                return secondValid && Continuation(third) &&
                    Continuation(fourth) ? 4u : 0u;
            }
            return 0u;
        }

        void AppendHexByte(std::string& output, unsigned char value)
        {
            constexpr char hex[] = "0123456789abcdef";
            output += "\\u00";
            output.push_back(hex[(value >> 4u) & 0x0Fu]);
            output.push_back(hex[value & 0x0Fu]);
        }
    }

    std::string EscapeJsonString(std::string_view value)
    {
        std::string result;
        result.reserve(value.size() + 2u);
        result.push_back('"');
        for (std::size_t index = 0u; index < value.size();) {
            const auto byte = static_cast<unsigned char>(value[index]);
            const auto utf8Length = ValidUtf8Length(value, index);
            if (utf8Length != 0u && byte >= 0x80u) {
                result.append(value, index, utf8Length);
                index += utf8Length;
                continue;
            }
            switch (byte) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            default:
                if (byte < 0x20u || utf8Length == 0u) {
                    AppendHexByte(result, byte);
                } else {
                    result.push_back(static_cast<char>(byte));
                }
                break;
            }
            ++index;
        }
        result.push_back('"');
        return result;
    }
}
