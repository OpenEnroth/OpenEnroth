#include "JsonQuote.h"

#include <fmt/format.h>

#include <string>

#include "Utility/String/Encoding.h"

namespace bench {

std::string toUtf8(std::string_view s) {
    if (txt::encodedToUtf8(s, ENCODING_UTF8) == s)
        return std::string(s);
    return txt::encodedToUtf8(s, ENCODING_WINDOWS_1252);
}

std::string jsonQuote(std::string_view s) {
    std::string utf8 = toUtf8(s);

    std::string out = "\"";
    for (char c : utf8) {
        switch (c) {
        case '"':  out += "\\\""; continue;
        case '\\': out += "\\\\"; continue;
        case '\n': out += "\\n"; continue;
        case '\r': out += "\\r"; continue;
        case '\t': out += "\\t"; continue;
        case '\b': out += "\\b"; continue;
        case '\f': out += "\\f"; continue;
        default: break;
        }
        if (static_cast<unsigned char>(c) < 0x20)
            out += fmt::format("\\u{:04x}", static_cast<unsigned char>(c));
        else
            out += c;
    }
    out += "\"";
    return out;
}

} // namespace bench
