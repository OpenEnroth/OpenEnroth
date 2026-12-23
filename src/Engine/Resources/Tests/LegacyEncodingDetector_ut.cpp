#include "Testing/Unit/UnitTest.h"

#include "Engine/Resources/LegacyEncodingDetector.h"

UNIT_TEST(LegacyEncodingDetector, Russian) {
    // Cyrillic names in windows-1251 should be detected as windows-1251.
    EXPECT_EQ(detectLegacySaveEncoding({"\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Иван".
    EXPECT_EQ(detectLegacySaveEncoding({"\xCE\xEB\xFC\xE3\xE0"}), ENCODING_WINDOWS_1251); // "Ольга".
    EXPECT_EQ(detectLegacySaveEncoding({"\xD1\xE5\xF0\xE3\xE5\xE9"}), ENCODING_WINDOWS_1251); // "Сергей".
    EXPECT_EQ(detectLegacySaveEncoding({"\xC7\xEE\xFF"}), ENCODING_WINDOWS_1251); // "Зоя".
    EXPECT_EQ(detectLegacySaveEncoding({"\xDF\xED"}), ENCODING_WINDOWS_1251); // "Ян".
    EXPECT_EQ(detectLegacySaveEncoding({"\xDF \xF3 \xE7\xE0\xEC\xEA\xE0"}), ENCODING_WINDOWS_1251); // "Я у замка".

    // Several names.
    EXPECT_EQ(detectLegacySaveEncoding({"\xC8\xE2\xE0\xED", "\xCE\xEB\xFC\xE3\xE0", "\xD1\xE5\xF0\xE3\xE5\xE9"}), ENCODING_WINDOWS_1251);
}

UNIT_TEST(LegacyEncodingDetector, Western) {
    // Western names, ASCII with an accented letter here and there, should be detected as windows-1252.
    EXPECT_EQ(detectLegacySaveEncoding({"Ren\xE9\x65"}), ENCODING_WINDOWS_1252); // "Renée".
    EXPECT_EQ(detectLegacySaveEncoding({"Fr\xE9\x64\xE9ric"}), ENCODING_WINDOWS_1252); // "Frédéric".
    EXPECT_EQ(detectLegacySaveEncoding({"J\xFCrgen"}), ENCODING_WINDOWS_1252); // "Jürgen".
    EXPECT_EQ(detectLegacySaveEncoding({"Sch\xE4""fer"}), ENCODING_WINDOWS_1252); // "Schäfer".

    // A name that starts with an accented letter.
    EXPECT_EQ(detectLegacySaveEncoding({"\xC9tienne"}), ENCODING_WINDOWS_1252); // "Étienne".

    // Two accented letters in a row.
    EXPECT_EQ(detectLegacySaveEncoding({"Gr\xF6\xDF\x65"}), ENCODING_WINDOWS_1252); // "Größe".
    EXPECT_EQ(detectLegacySaveEncoding({"Gr\xFC\xDF\x65 Pr\xFC\x66ung"}), ENCODING_WINDOWS_1252); // "Grüße Prüfung".
}

UNIT_TEST(LegacyEncodingDetector, LatinPartyCyrillicHireling) {
    // A Russian save whose party has Latin names, which is all OpenEnroth lets players type, should be detected by its
    // Cyrillic hireling.
    EXPECT_EQ(detectLegacySaveEncoding({"Quicksave", "Gorn", "Lisa", "Kira", "Dave", "\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // Hireling "Иван".
    EXPECT_EQ(detectLegacySaveEncoding({"Quicksave", "Gorn", "Lisa", "Kira", "Dave", "\xDF\xED"}), ENCODING_WINDOWS_1251); // Hireling "Ян".
}

UNIT_TEST(LegacyEncodingDetector, MixedWords) {
    // Cyrillic hirelings should win over a party of Latin names with a Cyrillic letter in each, as in the savegame of
    // issue 1478, and over western names.
    EXPECT_EQ(detectLegacySaveEncoding({"after2", "Backe\xE5", "Madle\xED", "Brendo\xED", "Alexi\xE8",
                                        "\xD2\xF0\xE8\xED\xE0", "\xCC\xE0\xF0\xE3"}), ENCODING_WINDOWS_1251); // Hirelings "Трина" and "Марг".
    EXPECT_EQ(detectLegacySaveEncoding({"Ren\xE9\x65", "J\xFCrgen", "\xC8\xE2\xE0\xED"}), ENCODING_WINDOWS_1251); // "Renée", "Jürgen", "Иван".

    // A Cyrillic name with one Latin letter in it shouldn't pass for a western one.
    EXPECT_EQ(detectLegacySaveEncoding({"C\xE2\xFF\xF2\xEE\xF1\xEB\xE0\xE2"}), ENCODING_BYTES); // "Cвятослав" with a Latin "C".
}

UNIT_TEST(LegacyEncodingDetector, Punctuation) {
    // Quotes and apostrophes should end a word, also when their byte is a letter in the other encoding.
    EXPECT_EQ(detectLegacySaveEncoding({"\xAB\xC8\xE2\xE0\xED\xBB"}), ENCODING_WINDOWS_1251); // "«Иван»".
    EXPECT_EQ(detectLegacySaveEncoding({"J\xFCrgen\xB4s"}), ENCODING_WINDOWS_1252); // "Jürgen´s".
}

UNIT_TEST(LegacyEncodingDetector, LettersBelowC0) {
    // Letters that an encoding has outside of its main range should count too.
    EXPECT_EQ(detectLegacySaveEncoding({"\xA8\xE6"}), ENCODING_WINDOWS_1251); // "Ёж".
    EXPECT_EQ(detectLegacySaveEncoding({"C\x9Cur"}), ENCODING_WINDOWS_1252); // "Cœur".
}

UNIT_TEST(LegacyEncodingDetector, Undetected) {
    // Names that don't tell the encodings apart, all ASCII, with a lone accented letter between spaces, or with
    // non-ASCII characters that aren't letters, should give no encoding.
    EXPECT_EQ(detectLegacySaveEncoding({}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"123"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Gareth"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Zoltan"}), ENCODING_BYTES);
    EXPECT_EQ(detectLegacySaveEncoding({"Retour \xE0 Harmondale"}), ENCODING_BYTES); // "Retour à Harmondale".
    EXPECT_EQ(detectLegacySaveEncoding({"\xAB\xAB\xAB Gareth \xBB\xBB\xBB"}), ENCODING_BYTES); // "««« Gareth »»»".
}

UNIT_TEST(LegacyEncodingDetector, Data) {
    // Game data should be windows-1251 when it calls a sword "меч", and windows-1252 otherwise.
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC4\xEB\xE8\xED\xED\xFB\xE9 \xEC\xE5\xF7\t50"), ENCODING_WINDOWS_1251); // "Длинный меч".
    EXPECT_EQ(detectLegacyDataEncoding("1\tLongsword\t50"), ENCODING_WINDOWS_1252);
    EXPECT_EQ(detectLegacyDataEncoding("1\t\xC9p\xE9\x65 longue\t50"), ENCODING_WINDOWS_1252); // "Épée longue".
}
