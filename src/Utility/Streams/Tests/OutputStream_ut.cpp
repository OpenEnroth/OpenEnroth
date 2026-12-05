#include <cstring>
#include <algorithm>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"

static std::string writeInPlaceMixed(OutputStream *output) {
    std::string expected;
    for (int i = 0; i < 2000; i++) {
        char c = static_cast<char>('a' + i % 26);
        output->writeInPlace([&](void *data, size_t size) {
            EXPECT_GT(size, 0u);
            size_t bytes = std::min<size_t>(size, 37);
            memset(data, c, bytes);
            expected.append(bytes, c);
            return bytes;
        });
        if (i % 3 == 0) {
            output->write("|");
            expected += '|';
        }
        EXPECT_EQ(output->position(), expected.size());
    }
    output->close();
    return expected;
}

UNIT_TEST(OutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should keep exactly the bytes the callback reports.
    Blob blob;
    BlobOutputStream blobOutput(&blob);
    std::string expected = writeInPlaceMixed(&blobOutput);
    EXPECT_EQ(blob.str(), expected);

    Path tmpfile = Path("tmp_writeinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream fileOutput(tmpfile, 64);
    expected = writeInPlaceMixed(&fileOutput);
    EXPECT_EQ(FileInputStream(tmpfile).readAll(), expected);
}
