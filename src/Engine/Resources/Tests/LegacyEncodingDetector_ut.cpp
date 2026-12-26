#include "Testing/Unit/UnitTest.h"

#include "Engine/Resources/LegacyEncodingDetector.h"

UNIT_TEST(LegacyEncodingDetector, Russian) {
    // A Russian word in any of the names should give windows-1251.
    EXPECT_EQ(detectLegacySaveEncoding({"\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Иван".
    EXPECT_EQ(detectLegacySaveEncoding({"\xA8\xE6"}), ENCODING_WINDOWS_1251); // "Ёж".
    EXPECT_EQ(detectLegacySaveEncoding({"Lord \xDF\xED"}), ENCODING_WINDOWS_1251); // "Lord Ян".
    EXPECT_EQ(detectLegacySaveEncoding({"C\xEB\xE0\xE2\xE0"}), ENCODING_WINDOWS_1251); // "Cлава" with a Latin "C".
    EXPECT_EQ(detectLegacySaveEncoding({"Ren\xE9\x65", "J\xFCrgen", "\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Renée", "Jürgen", "Иван".
}

UNIT_TEST(LegacyEncodingDetector, Western) {
    // Names with German and French letters should give windows-1252.
    EXPECT_EQ(detectLegacySaveEncoding({"Gareth", "Andr\xE9"}), ENCODING_WINDOWS_1252); // "André".
    EXPECT_EQ(detectLegacySaveEncoding({"\xC9lodie"}), ENCODING_WINDOWS_1252); // "Élodie".
    EXPECT_EQ(detectLegacySaveEncoding({"Gr\xF6\xDF\x65"}), ENCODING_WINDOWS_1252); // "Größe".
    EXPECT_EQ(detectLegacySaveEncoding({"C\x9Cur"}), ENCODING_WINDOWS_1252); // "Cœur".
    EXPECT_EQ(detectLegacySaveEncoding({"Sch\xF6\xF6\xF6n"}), ENCODING_WINDOWS_1252); // "Schööön".
    EXPECT_EQ(detectLegacySaveEncoding({"J\xFCrgen\xB4s"}), ENCODING_WINDOWS_1252); // "Jürgen´s".
}

UNIT_TEST(LegacyEncodingDetector, MixedNames) {
    // Names should pass for western ones only when all their accented letters are German or French. The party of issue
    // 1478 has a Russian letter in each name.
    EXPECT_EQ(detectLegacySaveEncoding({"Alexi\xE8", "Backe\xE5", "Madle\xED", "Brendo\xED"}), ENCODING_BYTES); // "Alexiи", "Backeе", "Madleн", "Brendoн".
    EXPECT_EQ(detectLegacySaveEncoding({"Alexi\xE8", "Backe\xB8"}), ENCODING_BYTES); // "Alexiи", "Backeё".
    EXPECT_EQ(detectLegacySaveEncoding({"Ji\xF8\xED\xE8\x65k"}), ENCODING_BYTES); // "Jiříček" in windows-1250.
}

UNIT_TEST(LegacyEncodingDetector, Undetected) {
    // Names that are ASCII, or have no word to go by, should give no encoding.
    EXPECT_EQ(detectLegacySaveEncoding({}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Gareth"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Retour \xE0 Harmondale"}), ENCODING_BYTES); // "Retour à Harmondale", or a Russian "а".
}

UNIT_TEST(LegacyEncodingDetector, Pick) {
    // Names should be written in the encoding that loses the fewest letters, and in the game's own when it doesn't matter.
    EXPECT_EQ(pickLegacySaveEncoding({"Gareth"}, ENCODING_WINDOWS_1251), ENCODING_WINDOWS_1251);
    EXPECT_EQ(pickLegacySaveEncoding({"Gareth"}, ENCODING_WINDOWS_1252), ENCODING_WINDOWS_1252);
    EXPECT_EQ(pickLegacySaveEncoding({"Gareth", "Иван"}, ENCODING_WINDOWS_1252), ENCODING_WINDOWS_1251);
    EXPECT_EQ(pickLegacySaveEncoding({"Jörg", "Святослав"}, ENCODING_WINDOWS_1252), ENCODING_WINDOWS_1251);
    EXPECT_EQ(pickLegacySaveEncoding({"Jürgen Größe", "Ян"}, ENCODING_WINDOWS_1251), ENCODING_WINDOWS_1252);
    EXPECT_EQ(pickLegacySaveEncoding({"さくら"}, ENCODING_WINDOWS_1251), ENCODING_WINDOWS_1251);
}

UNIT_TEST(LegacyEncodingDetector, Data) {
    // Game data should be windows-1251 when it calls a sword "меч", and windows-1252 otherwise.
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC4\xEB\xE8\xED\xED\xFB\xE9 \xEC\xE5\xF7\t50"), ENCODING_WINDOWS_1251); // "Длинный меч".
    EXPECT_EQ(detectLegacyDataEncoding("1\tLongsword\t50"), ENCODING_WINDOWS_1252);
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC9p\xE9\x65 longue\t50"), ENCODING_WINDOWS_1252); // "Épée longue".
}
