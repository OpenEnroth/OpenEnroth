#include "LegacyEncodingDetector.h"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "Utility/String/Split.h"

static constexpr std::u32string_view ASCII_LETTERS = U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
static constexpr std::u32string_view RUSSIAN_LETTERS = U"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя";
static constexpr std::u32string_view RUSSIAN_ONLY_LETTERS = U"ЁБГЕМНРСТУХЧШЪЭЮёбгемнрстухчшъэю"; // Read as windows-1252 they aren't German or French letters, "е" is "å".
static constexpr std::u32string_view RUSSIAN_LOOKALIKES = U"ABCEHKMOPTXYaceopxy"; // ASCII letters that look like Russian ones.
static constexpr std::u32string_view GERMAN_FRENCH_LETTERS = U"ÀÂÄÆÇÈÉÊËÎÏÔÖŒÙÛÜŸßàâäæçèéêëîïôöœùûüÿ"; // Non-ASCII ones.

/**
 * @param names                         Names, raw bytes.
 * @param encoding                      Encoding to read the names in.
 * @param letters                       Letters to look for.
 * @param lookalikes                    ASCII letters that can stand in for one of `letters`.
 * @return                              Names with `*` for one of `letters`, `+` for one of `lookalikes`, `a` for any
 *                                      other ASCII letter and a space for anything else, with a space around each name.
 */
static std::string letterPattern(const std::vector<std::string> &names, TextEncoding encoding,
                                 std::u32string_view letters, std::u32string_view lookalikes) {
    std::string result = " ";
    for (const std::string &name : names) {
        for (char32_t c : txt::encodedToUtf32(name, encoding))
            result += letters.contains(c) ? '*' : lookalikes.contains(c) ? '+' : ASCII_LETTERS.contains(c) ? 'a' : ' ';
        result += ' ';
    }
    return result;
}

TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names) {
    // No text in the German and French data has three accented letters in a row. A lone letter can be a French "à".
    std::string russian = letterPattern(names, ENCODING_WINDOWS_1251, RUSSIAN_LETTERS, RUSSIAN_LOOKALIKES);
    for (std::string_view word : split(russian).by(' '))
        if (word == "**" || (word.contains("***") && !word.contains('a')))
            return ENCODING_WINDOWS_1251;

    if (letterPattern(names, ENCODING_WINDOWS_1251, RUSSIAN_ONLY_LETTERS, U"").contains('*'))
        return ENCODING_BYTES; // Latin names with a Russian letter in them, or names in another language, like "Åsa".

    std::string western = letterPattern(names, ENCODING_WINDOWS_1252, GERMAN_FRENCH_LETTERS, U"");
    return western.contains("a*") || western.contains("*a") ? ENCODING_WINDOWS_1252 : ENCODING_BYTES;
}

TextEncoding pickLegacySaveEncoding(const std::vector<std::string> &names, TextEncoding gameEncoding) {
    std::string text;
    for (const std::string &name : names)
        text += name;

    return std::ranges::min(std::array{gameEncoding, ENCODING_WINDOWS_1251, ENCODING_WINDOWS_1252}, {}, [&] (TextEncoding encoding) {
        return std::ranges::count(txt::utf8ToEncoded(text, encoding), '?'); // Every character the encoding lacks becomes a `?`.
    });
}

TextEncoding detectLegacyDataEncoding(std::string_view items) {
    // TODO(captainurist): the Czech fan translation is in windows-1250, which we don't have. Its texts and fonts are
    //                     both read as windows-1252, so they look right on screen, but the characters are wrong. Add
    //                     the encoding, detect it here by "me\xE8", "meč", and tell it apart in
    //                     `detectLegacySaveEncoding` too.
    return items.contains("\xEC\xE5\xF7") ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252; // "меч" in windows-1251.
}
