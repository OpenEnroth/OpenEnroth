#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/LegacyEncodingDetector.h"

static TextEncoding detect(std::string_view names) {
    // Names are raw bytes, as a savegame stores them.
    return detectLegacySaveEncoding(names, ENCODING_WINDOWS_1252);
}

UNIT_TEST(LegacyEncodingDetector, Russian) {
    // Cyrillic names in windows-1251 should be detected as windows-1251.
    EXPECT_EQ(detect("\xC8\xE2\xE0\xED"), ENCODING_WINDOWS_1251); // "Иван".
    EXPECT_EQ(detect("\xCE\xEB\xFC\xE3\xE0"), ENCODING_WINDOWS_1251); // "Ольга".
    EXPECT_EQ(detect("\xD1\xE5\xF0\xE3\xE5\xE9"), ENCODING_WINDOWS_1251); // "Сергей".
    EXPECT_EQ(detect("\xC7\xEE\xFF"), ENCODING_WINDOWS_1251); // "Зоя".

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
}

UNIT_TEST(LegacyEncodingDetector, LatinPartyCyrillicHireling) {
    // A Russian save whose party has Latin names, which is all OpenEnroth lets players type, should be detected by its
    // Cyrillic hireling.
    EXPECT_EQ(detect("Quicksave Gorn Lisa Kira Dave \xC8\xE2\xE0\xED"), ENCODING_WINDOWS_1251); // Hireling "Иван".
}

UNIT_TEST(LegacyEncodingDetector, Fallback) {
    // Names with nothing outside ASCII give nothing to go on, and get the fallback.
    for (TextEncoding fallback : {ENCODING_WINDOWS_1251, ENCODING_WINDOWS_1252}) {
        EXPECT_EQ(detectLegacySaveEncoding("", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("123", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("Gareth", fallback), fallback);
        EXPECT_EQ(detectLegacySaveEncoding("Zoltan", fallback), fallback);
    }

    // Names with letters outside ASCII are detected, whatever the fallback.
    EXPECT_EQ(detectLegacySaveEncoding("Ren\xE9\x65", ENCODING_WINDOWS_1251), ENCODING_WINDOWS_1252);
    EXPECT_EQ(detectLegacySaveEncoding("\xC8\xE2\xE0\xED", ENCODING_WINDOWS_1252), ENCODING_WINDOWS_1251);
}
