#include "LegacyEncodingDetector.h"

#include <cstdint>

TextEncoding detectLegacySaveEncoding(std::string_view names, TextEncoding fallback) {
    // Cyrillic words are all non-ASCII in windows-1251, while western names are ASCII with the odd accented letter.
    // So a non-ASCII byte next to another one counts for windows-1251, and a lone one counts for windows-1252.
    auto isAscii = [&](size_t i) { return i >= names.size() || static_cast<uint8_t>(names[i]) < 0x80; };
    int cyrillicVotes = 0;
    int westernVotes = 0;
    for (size_t i = 0; i < names.size(); i++) {
        if (isAscii(i))
            continue;
        if ((i > 0 && !isAscii(i - 1)) || !isAscii(i + 1)) {
            cyrillicVotes++;
        } else {
            westernVotes++;
        }
    }

    if (cyrillicVotes == westernVotes)
        return fallback;
    return cyrillicVotes > westernVotes ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252;
}
