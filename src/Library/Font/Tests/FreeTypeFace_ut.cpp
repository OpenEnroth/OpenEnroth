#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FreeTypeFace.h"

UNIT_TEST(FreeTypeFace, FamilyNameNotUtf8) {
    // A family name that isn't UTF-8 should come back with U+FFFD in place of its bad bytes.
    std::string bdf =
        "STARTFONT 2.1\n"
        "FONT -Test-Test-Medium-R-Normal--1-10-72-72-P-0-ISO10646-1\n"
        "SIZE 1 72 72\n"
        "FONTBOUNDINGBOX 1 1 0 0\n"
        "STARTPROPERTIES 5\n"
        "FAMILY_NAME \"Caf\xE9\"\n"
        "FONT_ASCENT 1\n"
        "FONT_DESCENT 0\n"
        "CHARSET_REGISTRY \"ISO10646\"\n"
        "CHARSET_ENCODING \"1\"\n"
        "ENDPROPERTIES\n"
        "CHARS 1\n"
        "STARTCHAR A\n"
        "ENCODING 65\n"
        "SWIDTH 1000 0\n"
        "DWIDTH 1 0\n"
        "BBX 1 1 0 0\n"
        "BITMAP\n"
        "80\n"
        "ENDCHAR\n"
        "ENDFONT\n";
    FreeTypeLibrary library;
    FreeTypeFace face(library, Blob::fromString(bdf), 0);
    EXPECT_EQ(face.family(), "Caf\uFFFD");
}
