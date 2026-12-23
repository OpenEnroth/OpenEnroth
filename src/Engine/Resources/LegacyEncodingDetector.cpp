#include "LegacyEncodingDetector.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

static constexpr std::u32string_view ASCII_LETTERS = U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

// Non-ASCII letters of an encoding.
static constexpr std::u32string_view WINDOWS_1251_LETTERS =
    U"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя"
    U"ЂЃЄЅІЇЈЉЊЋЌЎЏҐђѓєѕіїјљњћќўџґ";
static constexpr std::u32string_view WINDOWS_1252_LETTERS =
    U"ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞßàáâãäåæçèéêëìíîïðñòóôõöøùúûüýþÿ"
    U"ŠŒŽšœžŸ";

static std::vector<std::u32string> splitWords(std::string_view text, TextEncoding encoding, std::u32string_view letters) {
    std::vector<std::u32string> result(1);
    for (char32_t c : txt::encodedToUtf32(text, encoding)) {
        if (ASCII_LETTERS.contains(c) || letters.contains(c)) {
            result.back() += c;
        } else {
            result.emplace_back();
        }
    }
    return result;
}

static size_t countAsciiLetters(std::u32string_view word) {
    return std::ranges::count_if(word, [](char32_t c) { return ASCII_LETTERS.contains(c); });
}

TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names) {
    // An all-Cyrillic word settles it, western words are never like that. One letter isn't enough, it can be a French
    // "à".
    for (const std::string &name : names)
        for (const std::u32string &word : splitWords(name, ENCODING_WINDOWS_1251, WINDOWS_1251_LETTERS))
            if (word.size() >= 2 && countAsciiLetters(word) == 0)
                return ENCODING_WINDOWS_1251;

    // A western word has a few accented letters among the ASCII ones.
    for (const std::string &name : names) {
        for (const std::u32string &word : splitWords(name, ENCODING_WINDOWS_1252, WINDOWS_1252_LETTERS)) {
            size_t asciiCount = countAsciiLetters(word);
            size_t accentedCount = word.size() - asciiCount;
            if (accentedCount > 0 && asciiCount >= accentedCount)
                return ENCODING_WINDOWS_1252;
        }
    }

    return ENCODING_BYTES;
}

TextEncoding detectLegacyDataEncoding(std::string_view items) {
    // TODO(captainurist): the Czech fan translation is in windows-1250, which we don't have. Its texts and fonts are
    //                     both read as windows-1252, so they look right on screen, but the characters are wrong. Add
    //                     the encoding, and detect it by "me\xE8", "meč", here, and in the names above.
    return items.contains("\xEC\xE5\xF7") ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252; // "меч" in windows-1251.
}
