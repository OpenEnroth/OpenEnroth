#include "LegacyEncodingDetector.h"

#include <cstdint>

TextEncoding detectLegacySaveEncoding(std::string_view names, TextEncoding fallback) {
    // Cyrillic words are all non-ASCII in windows-1251, while western words are ASCII letters with an accented one
    // here and there, at most two in a row as in German "Größe". So a run of three or more non-ASCII bytes counts for
    // windows-1251, and a shorter one counts for windows-1252 when it's part of a word with ASCII letters in it. Of the
    // shorter runs that stand alone, two bytes count for windows-1251, as in the name "Ян", and a single byte could be
    // either, like French "à" or "№".
    auto isNonAscii = [&](size_t i) { return i < names.size() && static_cast<uint8_t>(names[i]) >= 0x80; };
    auto isAsciiLetter = [&](size_t i) {
        return i < names.size() && ((names[i] >= 'a' && names[i] <= 'z') || (names[i] >= 'A' && names[i] <= 'Z'));
    };

    int cyrillicVotes = 0;
    int westernVotes = 0;
    for (size_t start = 0; start < names.size(); start++) {
        if (!isNonAscii(start))
            continue;

        size_t end = start;
        while (isNonAscii(end))
            end++;

        size_t length = end - start;
        bool inLatinWord = (start > 0 && isAsciiLetter(start - 1)) || isAsciiLetter(end);
        if (length >= 3) {
            cyrillicVotes++;
        } else if (inLatinWord) {
            westernVotes++;
        } else if (length == 2) {
            cyrillicVotes++;
        }
        start = end;
    }

    if (cyrillicVotes == westernVotes)
        return fallback;
    return cyrillicVotes > westernVotes ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252;
}

TextEncoding detectLegacyDataEncoding(std::string_view items) {
    // TODO(captainurist): the Czech fan translation is in windows-1250, which we don't have. Its texts and fonts are
    //                     both read as windows-1252, so they look right on screen, but the characters are wrong. Add
    //                     the encoding and detect it by "me\xE8", "meč".
    for (std::string_view sword : {"\xEC\xE5\xF7", "\xCC\xE5\xF7"}) // "меч" and "Меч" in windows-1251.
        if (items.contains(sword))
            return ENCODING_WINDOWS_1251;
    return ENCODING_WINDOWS_1252;
}
