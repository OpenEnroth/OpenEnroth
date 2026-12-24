#include "LegacyEncodingDetector.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

static constexpr std::u32string_view ASCII_LETTERS = U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
static constexpr std::u32string_view RUSSIAN_LETTERS = U"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя";
static constexpr std::u32string_view GERMAN_FRENCH_LETTERS = U"ÀÂÄÆÇÈÉÊËÎÏÔÖŒÙÛÜŸßàâäæçèéêëîïôöœùûüÿ"; // Non-ASCII ones.

static bool hasRussianWord(std::string_view name) {
    std::vector<std::u32string> words(1);
    for (char32_t c : txt::encodedToUtf32(name, ENCODING_WINDOWS_1251)) {
        if (ASCII_LETTERS.contains(c) || RUSSIAN_LETTERS.contains(c)) {
            words.back() += c;
        } else {
            words.emplace_back();
        }
    }

    // One letter isn't enough, it can be a French "à".
    return std::ranges::any_of(words, [](const std::u32string &word) {
        return word.size() >= 2 && word.find_first_of(ASCII_LETTERS) == std::u32string::npos;
    });
}

TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names) {
    if (std::ranges::any_of(names, hasRussianWord))
        return ENCODING_WINDOWS_1251;

    // Latin names with a Russian letter in them look accented too, but only half of the Russian letters look German or
    // French.
    bool isWestern = false;
    for (const std::string &name : names) {
        std::u32string text = txt::encodedToUtf32(name, ENCODING_WINDOWS_1252);
        if (std::ranges::any_of(text, [](char32_t c) { return c >= 0x80 && !GERMAN_FRENCH_LETTERS.contains(c); }))
            return ENCODING_BYTES;
        if (text.find_first_of(ASCII_LETTERS) != std::u32string::npos && text.find_first_of(GERMAN_FRENCH_LETTERS) != std::u32string::npos)
            isWestern = true;
    }
    return isWestern ? ENCODING_WINDOWS_1252 : ENCODING_BYTES;
}

TextEncoding detectLegacyDataEncoding(std::string_view items) {
    // TODO(captainurist): the Czech fan translation is in windows-1250, which we don't have. Its texts and fonts are
    //                     both read as windows-1252, so they look right on screen, but the characters are wrong. Add
    //                     the encoding, detect it here by "me\xE8", "meč", and tell it apart in
    //                     `detectLegacySaveEncoding` too.
    return items.contains("\xEC\xE5\xF7") ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252; // "меч" in windows-1251.
}
