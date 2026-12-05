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
    bool bufferFull = false;
    size_t roomsMade = 0;
    for (int i = 0; i < 2000; i++) {
        char c = static_cast<char>('a' + i % 26);
        output->writeInPlace([&](void *data, size_t size) {
            EXPECT_GT(size, 0u);
            if (bufferFull)
                roomsMade++;
            size_t bytes = std::min<size_t>(size, 37);
            memset(data, c, bytes);
            expected.append(bytes, c);
            bufferFull = bytes == size;
            return bytes;
        });
        if (i % 3 == 0) {
            output->write("|");
            expected += '|';
            bufferFull = false;
        }
        EXPECT_EQ(output->position(), expected.size());
    }
    output->close();

    EXPECT_GT(roomsMade, 0u);
    return expected;
}

UNIT_TEST(OutputStream, BlobWriteInPlace) {
    // writeInPlace mixed with plain writes should keep exactly the bytes the callback reports.
    Blob blob;
    BlobOutputStream output(&blob);
    std::string expected = writeInPlaceMixed(&output);
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(OutputStream, FileWriteInPlace) {
    // writeInPlace into a file mixed with plain writes should write exactly the bytes the callback reports.
    Path tmpfile = Path("tmp_writeinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream output(tmpfile, 64);
    std::string expected = writeInPlaceMixed(&output);
    EXPECT_EQ(FileInputStream(tmpfile).readAll(), expected);
}
