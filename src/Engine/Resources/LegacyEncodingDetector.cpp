#include "LegacyEncodingDetector.h"

#include <string>
#include <string_view>
#include <vector>

static constexpr std::u32string_view ASCII_LETTERS = U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

// All non-ASCII letters of an encoding.
static constexpr std::u32string_view WINDOWS_1251_LETTERS =
    U"АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя"
    U"ЂЃЄЅІЇЈЉЊЋЌЎЏҐђѓєѕіїјљњћќўџґ";
static constexpr std::u32string_view WINDOWS_1252_LETTERS =
    U"ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞßàáâãäåæçèéêëìíîïðñòóôõöøùúûüýþÿ"
    U"ŠŒŽšœžŸ";

TextEncoding detectLegacySaveEncoding(const std::vector<std::string> &names) {
    int words1251 = 0;
    int words1252 = 0;
    for (const std::string &name : names) {
        std::u32string chars1251 = txt::encodedToUtf32(name, ENCODING_WINDOWS_1251);
        std::u32string chars1252 = txt::encodedToUtf32(name, ENCODING_WINDOWS_1252);

        for (size_t i = 0; i < name.size(); i++) {
            // Go through one word. Anything that isn't a letter in either encoding ends it.
            size_t length = 0;
            size_t asciiLetters = 0;
            size_t letters1251 = 0;
            size_t letters1252 = 0;
            for (; i < name.size(); i++, length++) {
                bool isAscii = ASCII_LETTERS.contains(chars1252[i]);
                bool is1251 = WINDOWS_1251_LETTERS.contains(chars1251[i]);
                bool is1252 = WINDOWS_1252_LETTERS.contains(chars1252[i]);
                if (!isAscii && !is1251 && !is1252)
                    break;

                asciiLetters += isAscii;
                letters1251 += is1251;
                letters1252 += is1252;
            }

            if (length >= 2 && letters1251 == length) { // One letter could be either, like the French "à".
                words1251++;
            } else if (asciiLetters > 0 && letters1252 > 0 && asciiLetters + letters1252 == length) {
                words1252++;
            }
        }
    }

    if (words1251 == words1252)
        return ENCODING_BYTES;
    return words1251 > words1252 ? ENCODING_WINDOWS_1251 : ENCODING_WINDOWS_1252;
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
