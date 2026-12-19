#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Benchmark/JsonQuote.h"

// a replay response held the raw byte 0x85, the Windows-1252 ellipsis from game text, which is not valid
// UTF-8 and crashed strict readers.

UNIT_TEST(BenchmarkJsonQuote, Windows1252IsTranscoded) {
    EXPECT_EQ(bench::jsonQuote("Wait\x85 what"), "\"Wait\xe2\x80\xa6 what\"");
    EXPECT_EQ(bench::jsonQuote("caf\xe9"), "\"caf\xc3\xa9\"");
}

UNIT_TEST(BenchmarkJsonQuote, ToUtf8) {
    EXPECT_EQ(bench::toUtf8("a\x85"), "a\xe2\x80\xa6");
    EXPECT_EQ(bench::toUtf8("a\xe2\x80\xa6"), "a\xe2\x80\xa6");
}

UNIT_TEST(BenchmarkJsonQuote, ValidUtf8AndAsciiPassThrough) {
    EXPECT_EQ(bench::jsonQuote("plain"), "\"plain\"");
    EXPECT_EQ(bench::jsonQuote("caf\xc3\xa9"), "\"caf\xc3\xa9\"");
}

UNIT_TEST(BenchmarkJsonQuote, EscapesControlCharacters) {
    EXPECT_EQ(bench::jsonQuote("a\"b\\c\nd\x01"), "\"a\\\"b\\\\c\\nd\\u0001\"");
}
