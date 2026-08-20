#include "ogc/Json.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }
}

int main()
{
    Require(
        ogc::EscapeJsonString(std::string("\0\n\r\t\b\f\"\\", 8u)) ==
            "\"\\u0000\\n\\r\\t\\b\\f\\\"\\\\\"",
        "JSON controls, quote, and slash use valid escapes");
    Require(
        ogc::EscapeJsonString(
            std::string("valid ") + "\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80") ==
            "\"valid \xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80\"",
        "valid UTF-8 sequences are preserved");
    Require(
        ogc::EscapeJsonString(
            std::string("\x80\xC2\xE0\x80\x80\xED\xA0\x80\xF4\x90\x80\x80\xFF")) ==
            "\"\\u0080\\u00c2\\u00e0\\u0080\\u0080\\u00ed\\u00a0\\u0080\\u00f4\\u0090\\u0080\\u0080\\u00ff\"",
        "isolated, truncated, overlong, surrogate, and out-of-range bytes are escaped");
    Require(
        ogc::EscapeJsonString(std::string("\xE2\x82\xF0\x90\x80")) ==
            "\"\\u00e2\\u0082\\u00f0\\u0090\\u0080\"",
        "truncated three- and four-byte UTF-8 sequences are escaped bytewise");

    const auto escaped = ogc::EscapeJsonString(
        std::string("prefix\xE2\x28\xA1suffix"));
    Require(
        escaped == "\"prefix\\u00e2(\\u00a1suffix\"",
        "invalid UTF-8 is escaped byte by byte without changing valid ASCII");
    Require(
        escaped.front() == '"' && escaped.back() == '"' &&
            escaped.find('\\') != std::string::npos,
        "escaped output remains a complete JSON string");
    std::cout << "JsonTests: all tests passed\n";
}
