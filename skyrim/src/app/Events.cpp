#include "Events.h"

#include <cmath>
#include <iostream>

namespace ogc
{
    void Emit(std::string_view fields)
    {
        std::cout << "{\"schema_version\":1," << fields << "}\n"
                  << std::flush;
    }

    void EmitError(std::string_view message)
    {
        Emit("\"event\":\"error\",\"message\":" + JsonString(message));
    }

    std::string JsonString(std::string_view value)
    {
        std::ostringstream output;
        output << '"';
        for (const unsigned char byte : value) {
            switch (byte) {
            case '"': output << "\\\""; break;
            case '\\': output << "\\\\"; break;
            case '\b': output << "\\b"; break;
            case '\f': output << "\\f"; break;
            case '\n': output << "\\n"; break;
            case '\r': output << "\\r"; break;
            case '\t': output << "\\t"; break;
            default:
                if (byte < 0x20u) {
                    output << "\\u" << std::hex << std::setw(4)
                           << std::setfill('0') << static_cast<unsigned>(byte)
                           << std::dec;
                } else {
                    output << static_cast<char>(byte);
                }
            }
        }
        output << '"';
        return output.str();
    }

    std::string Hex64(std::uint64_t value)
    {
        std::ostringstream output;
        output << std::hex << std::setw(16) << std::setfill('0') << value;
        return output.str();
    }

    std::string FormKeyText(const FormKey& key)
    {
        std::ostringstream output;
        output << key.plugin << ':' << std::uppercase << std::hex
               << std::setw(6) << std::setfill('0') << key.localId;
        return output.str();
    }

    std::string JsonFloat(const std::optional<float>& value)
    {
        if (!value || !std::isfinite(*value)) {
            return "null";
        }
        std::ostringstream output;
        output << std::setprecision(std::numeric_limits<float>::max_digits10)
               << *value;
        return output.str();
    }

    std::string JsonFormKey(const std::optional<FormKey>& value)
    {
        return value ? JsonString(FormKeyText(*value)) : "null";
    }

    std::string JsonFormKeyList(std::span<const FormKey> values)
    {
        std::string json = "[";
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (index != 0) json += ',';
            json += JsonString(FormKeyText(values[index]));
        }
        json += ']';
        return json;
    }

    double EstimateRemaining(
        double elapsed,
        std::size_t completed,
        std::size_t total)
    {
        if (completed == 0 || completed >= total) {
            return 0.0;
        }
        return elapsed * static_cast<double>(total - completed) /
            static_cast<double>(completed);
    }

}
