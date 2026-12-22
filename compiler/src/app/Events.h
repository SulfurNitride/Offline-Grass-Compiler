#pragma once

#include "ogc/records/LoadOrder.h"

#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

// The program reports everything as events: one JSON object per line on
// stdout (schema 1), which the MO2 plugin and the output lock read. Each
// helper returns JSON text.
namespace ogc
{
    // Writes one event; `fields` starts with "event":"<name>".
    void Emit(std::string_view fields);
    void EmitError(std::string_view message);

    [[nodiscard]] std::string JsonString(std::string_view value);
    [[nodiscard]] std::string JsonFloat(const std::optional<float>& value);
    [[nodiscard]] std::string JsonFormKey(const std::optional<FormKey>& value);
    [[nodiscard]] std::string JsonFormKeyList(std::span<const FormKey> values);

    template <class T>
    std::string JsonNumber(T value)
    {
        if constexpr (std::is_floating_point_v<T>) {
            std::ostringstream output;
            output << std::setprecision(
                std::numeric_limits<T>::max_digits10) << value;
            return output.str();
        } else {
            return std::to_string(value);
        }
    }

    template <class T>
    std::string JsonUnsigned(const std::optional<T>& value)
    {
        return value ? std::to_string(static_cast<std::uint64_t>(*value)) :
                       "null";
    }

    // Plain text, not JSON: "plugin.esm:00ABCD" and 16 hex digits.
    [[nodiscard]] std::string FormKeyText(const FormKey& key);
    [[nodiscard]] std::string Hex64(std::uint64_t value);

    // Seconds left, from the share of the work done so far.
    [[nodiscard]] double EstimateRemaining(
        double elapsed,
        std::size_t completed,
        std::size_t total);
}
