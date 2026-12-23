#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Resources/LegacyEncodingDetector.h"

static TextEncoding detect(std::string_view names) {
    // Names are raw bytes, as a savegame stores them. A fallback that no test expects keeps a tie from passing.
    return detectLegacySaveEncoding(names, ENCODING_UTF8);
}

UNIT_TEST(LegacyEncodingDetector, Russian) {
    // Cyrillic names in windows-1251 should be detected as windows-1251.
    EXPECT_EQ(detect("\xC8\xE2\xE0\xED"), ENCODING_WINDOWS_1251); // "Иван".
    EXPECT_EQ(detect("\xCE\xEB\xFC\xE3\xE0"), ENCODING_WINDOWS_1251); // "Ольга".
    EXPECT_EQ(detect("\xD1\xE5\xF0\xE3\xE5\xE9"), ENCODING_WINDOWS_1251); // "Сергей".
    EXPECT_EQ(detect("\xC7\xEE\xFF"), ENCODING_WINDOWS_1251); // "Зоя".
    EXPECT_EQ(detect("\xDF\xED"), ENCODING_WINDOWS_1251); // "Ян".
    EXPECT_EQ(detect("\xDF \xF3 \xE7\xE0\xEC\xEA\xE0"), ENCODING_WINDOWS_1251); // "Я у замка".

    // A full party, the way the detector sees it.
    EXPECT_EQ(detect("\xC8\xE2\xE0\xED \xCE\xEB\xFC\xE3\xE0 \xD1\xE5\xF0\xE3\xE5\xE9"), ENCODING_WINDOWS_1251);
}

UNIT_TEST(LegacyEncodingDetector, Western) {
    // Western names, ASCII with an accented letter here and there, should be detected as windows-1252.
    EXPECT_EQ(detect("Ren\xE9\x65"), ENCODING_WINDOWS_1252); // "Renée".
    EXPECT_EQ(detect("Fr\xE9\x64\xE9ric"), ENCODING_WINDOWS_1252); // "Frédéric".
    EXPECT_EQ(detect("J\xFCrgen"), ENCODING_WINDOWS_1252); // "Jürgen".
    EXPECT_EQ(detect("Sch\xE4""fer"), ENCODING_WINDOWS_1252); // "Schäfer".

    // A short name that starts with an accented letter.
    EXPECT_EQ(detect("\xC9tienne"), ENCODING_WINDOWS_1252);

    // Two accented letters in a row.
    EXPECT_EQ(detect("Gr\xF6\xDF\x65"), ENCODING_WINDOWS_1252); // "Größe".
    EXPECT_EQ(detect("Gr\xFC\xDF\x65 Pr\xFC\x66ung"), ENCODING_WINDOWS_1252); // "Grüße Prüfung".
}

UNIT_TEST(LegacyEncodingDetector, LatinPartyCyrillicHireling) {
    // A Russian save whose party has Latin names, which is all OpenEnroth lets players type, should be detected by its
    // Cyrillic hireling.
    EXPECT_EQ(detect("Quicksave Gorn Lisa Kira Dave \xC8\xE2\xE0\xED"), ENCODING_WINDOWS_1251); // Hireling "Иван".
    EXPECT_EQ(detect("Quicksave Gorn Lisa Kira Dave \xDF\xED"), ENCODING_WINDOWS_1251); // Hireling "Ян".
}

UNIT_TEST(LegacyEncodingDetector, Fallback) {
    // Names that don't tell the encodings apart, all ASCII or with a lone accented letter between spaces, should get
    // the fallback.
    for (TextEncoding fallback : {ENCODING_WINDOWS_1251, ENCODING_WINDOWS_1252}) {
        EXPECT_EQ(detectLegacySaveEncoding("", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("123", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("Gareth", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("Zoltan", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("Retour \xE0 Harmondale", fallback), fallback); // "Retour à Harmondale".
    }
}

UNIT_TEST(LegacyEncodingDetector, Data) {
    // Game data should be windows-1251 when it calls a sword "меч", and windows-1252 otherwise.
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC4\xEB\xE8\xED\xED\xFB\xE9 \xEC\xE5\xF7\t50"), ENCODING_WINDOWS_1251); // "Длинный меч".
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xCC\xE5\xF7\t50"), ENCODING_WINDOWS_1251); // "Меч".
    EXPECT_EQ(detectLegacyDataEncoding("1\tLongsword\t50"), ENCODING_WINDOWS_1252);
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC9p\xE9\x65 longue\t50"), ENCODING_WINDOWS_1252); // "Épée longue".
}
