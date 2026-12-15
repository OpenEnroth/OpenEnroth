#include "LegacyEncodingDetector.h"

#include <cstdint>

TextEncoding detectLegacySaveEncoding(std::string_view names, TextEncoding fallback) {
    // Cyrillic words are all non-ASCII in windows-1251, while western names are ASCII with an accented letter here and
    // there, at most two in a row as in German "Größe". So a run of three or more non-ASCII bytes counts for
    // windows-1251, and a shorter one counts for windows-1252.
    int cyrillicVotes = 0;
    int westernVotes = 0;
    size_t run = 0;
    for (size_t i = 0; i <= names.size(); i++) {
        if (i < names.size() && static_cast<uint8_t>(names[i]) >= 0x80) {
            run++;
            continue;
        }

        if (run >= 3) {
            cyrillicVotes++;
        } else if (run > 0) {
            westernVotes++;
        }
        run = 0;
    }

    if (cyrillicVotes == westernVotes)
        return fallback;
    return cyrillicVotes > westernVotes ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252;
}
