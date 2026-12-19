#include "Testing/Unit/UnitTest.h"

#include "Utility/String/Unicode.h"

UNIT_TEST(Unicode, IsScalarValue) {
    // Code points up to U+10FFFF should be scalar values, except the surrogates.
    EXPECT_TRUE(unicode::isScalarValue(0));
    EXPECT_TRUE(unicode::isScalarValue(0xD7FF));
    EXPECT_FALSE(unicode::isScalarValue(0xD800));
    EXPECT_FALSE(unicode::isScalarValue(0xDFFF));
    EXPECT_TRUE(unicode::isScalarValue(0xE000));
    EXPECT_TRUE(unicode::isScalarValue(unicode::MAX_CODE_POINT));
    EXPECT_FALSE(unicode::isScalarValue(unicode::MAX_CODE_POINT + 1));
}
