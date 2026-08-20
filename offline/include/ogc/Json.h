#pragma once

#include <string>
#include <string_view>

namespace ogc
{
    // Escapes an arbitrary byte string as a JSON string. Valid UTF-8 sequences
    // are preserved. Invalid bytes are deterministically emitted as `\\u00XX`
    // byte escapes, so diagnostic paths never produce invalid UTF-8 JSON. JSON
    // controls, quotes, and backslashes use the standard JSON escapes.
    [[nodiscard]] std::string EscapeJsonString(std::string_view value);
}
