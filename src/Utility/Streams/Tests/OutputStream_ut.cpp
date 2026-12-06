#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"

static std::string testData() {
    std::string result;
    for (int i = 0; i < 50000; i++)
        result += static_cast<char>('a' + i % 26);
    return result;
}

UNIT_TEST(OutputStream, BlobWriteInPlace) {
    // writeInPlace mixed with plain writes should write the data unchanged.
    std::string data = testData();
    Blob blob;
    BlobOutputStream output(&blob);
    testInPlaceMixed(&output, data, [&] { return blob.str(); });
}

UNIT_TEST(OutputStream, FileWriteInPlace) {
    // writeInPlace into a file mixed with plain writes should write the data unchanged.
    std::string data = testData();
    Path tmpfile = Path("tmp_writeinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream output(tmpfile, 64);
    testInPlaceMixed(&output, data, [&] { return FileInputStream(tmpfile).readAll(); });
}
