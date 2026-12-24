#include "Testing/Unit/UnitTest.h"

#include "Engine/Resources/LegacyEncodingDetector.h"

UNIT_TEST(LegacyEncodingDetector, Russian) {
    // A Russian word in any of the names should give windows-1251.
    EXPECT_EQ(detectLegacySaveEncoding({"\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Иван".
    EXPECT_EQ(detectLegacySaveEncoding({"\xDF\xED"}), ENCODING_WINDOWS_1251); // "Ян".
    EXPECT_EQ(detectLegacySaveEncoding({"\xA8\xE6"}), ENCODING_WINDOWS_1251); // "Ёж".
    EXPECT_EQ(detectLegacySaveEncoding({"\xDF \xF3 \xE7\xE0\xEC\xEA\xE0"}), ENCODING_WINDOWS_1251); // "Я у замка".
    EXPECT_EQ(detectLegacySaveEncoding({"Ren\xE9\x65", "J\xFCrgen", "\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Renée", "Jürgen", "Иван".
}

UNIT_TEST(LegacyEncodingDetector, Western) {
    // Names with German and French letters should give windows-1252.
    EXPECT_EQ(detectLegacySaveEncoding({"Gareth", "Ren\xE9\x65"}), ENCODING_WINDOWS_1252); // "Renée".
    EXPECT_EQ(detectLegacySaveEncoding({"\xC9t\xE9"}), ENCODING_WINDOWS_1252); // "Été".
    EXPECT_EQ(detectLegacySaveEncoding({"Gr\xF6\xDF\x65"}), ENCODING_WINDOWS_1252); // "Größe".
    EXPECT_EQ(detectLegacySaveEncoding({"C\x9Cur"}), ENCODING_WINDOWS_1252); // "Cœur".
    EXPECT_EQ(detectLegacySaveEncoding({"Retour \xE0 Harmondale"}), ENCODING_WINDOWS_1252); // "Retour à Harmondale".
}

UNIT_TEST(LegacyEncodingDetector, MixedNames) {
    // Latin names with a Russian letter in them, like the party of issue 1478, shouldn't pass for western ones.
    EXPECT_EQ(detectLegacySaveEncoding({"Backe\xE5", "Madle\xED", "Brendo\xED", "Alexi\xE8"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"NWC\xF8\xEA\xE0"}), ENCODING_BYTES); // "NWCшка".
}

UNIT_TEST(LegacyEncodingDetector, Undetected) {
    // Names that are ASCII, or have no word to go by, should give no encoding.
    EXPECT_EQ(detectLegacySaveEncoding({}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Gareth"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"\xDF"}), ENCODING_BYTES); // "Я", or a "ß".
    EXPECT_EQ(detectLegacySaveEncoding({"\xA3\xA3"}), ENCODING_BYTES); // "££".
}

UNIT_TEST(LegacyEncodingDetector, Data) {
    // Game data should be windows-1251 when it calls a sword "меч", and windows-1252 otherwise.
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC4\xEB\xE8\xED\xED\xFB\xE9 \xEC\xE5\xF7\t50"), ENCODING_WINDOWS_1251); // "Длинный меч".
    EXPECT_EQ(detectLegacyDataEncoding("1\tLongsword\t50"), ENCODING_WINDOWS_1252);
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC9p\xE9\x65 longue\t50"), ENCODING_WINDOWS_1252); // "Épée longue".
}
