#include "LegacyEncodingDetector.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

static bool isAsciiLetter(char32_t c) {
    return std::u32string_view(U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz").contains(c);
}

static bool isRussianLetter(char32_t c) {
    return std::u32string_view(U"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя").contains(c);
}

static bool isAccentedLetter(char32_t c) {
    return std::u32string_view(U"ÀÂÄÆÇÈÉÊËÎÏÔÖŒÙÛÜŸßàâäæçèéêëîïôöœùûüÿ").contains(c); // German and French.
}

static bool hasRussianWord(std::string_view name) {
    std::vector<std::u32string> words(1);
    for (char32_t c : txt::encodedToUtf32(name, ENCODING_WINDOWS_1251)) {
        if (isAsciiLetter(c) || isRussianLetter(c)) {
            words.back() += c;
        } else {
            words.emplace_back();
        }
    }

    return std::ranges::any_of(words, [](const std::u32string &word) {
        if (word.size() == 2)
            return std::ranges::all_of(word, isRussianLetter); // One letter isn't enough, it can be a French "à".
        return !std::ranges::search_n(word, 3, true, {}, isRussianLetter).empty(); // German and French words have two accented letters in a row at most.
    });
}

static bool hasAccentedWord(std::string_view name) {
    std::u32string text = txt::encodedToUtf32(name, ENCODING_WINDOWS_1252);
    return std::ranges::adjacent_find(text, [](char32_t l, char32_t r) {
        return (isAsciiLetter(l) && isAccentedLetter(r)) || (isAccentedLetter(l) && isAsciiLetter(r));
    }) != text.end();
}

static bool hasForeignLetter(std::string_view name) {
    return std::ranges::any_of(txt::encodedToUtf32(name, ENCODING_WINDOWS_1252), [](char32_t c) {
        return c >= U'À' && c <= U'ÿ' && !isAccentedLetter(c); // All Russian letters but "Ё" are in this range.
    });
}

TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names) {
    if (std::ranges::any_of(names, hasRussianWord))
        return ENCODING_WINDOWS_1251;
    if (std::ranges::any_of(names, hasForeignLetter))
        return ENCODING_BYTES; // Latin names with a Russian letter in them.
    return std::ranges::any_of(names, hasAccentedWord) ? ENCODING_WINDOWS_1252 : ENCODING_BYTES;
}

TextEncoding detectLegacyDataEncoding(std::string_view items) {
    // TODO(captainurist): the Czech fan translation is in windows-1250, which we don't have. Its texts and fonts are
    //                     both read as windows-1252, so they look right on screen, but the characters are wrong. Add
    //                     the encoding, detect it here by "me\xE8", "meč", and tell it apart in
    //                     `detectLegacySaveEncoding` too.
    return items.contains("\xEC\xE5\xF7") ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252; // "меч" in windows-1251.
}
