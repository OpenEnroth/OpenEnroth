#include <cstring>
#include <algorithm>
#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"

static std::string testData() {
    std::string result;
    for (int i = 0; i < 50000; i++)
        result += static_cast<char>('a' + i % 26);
    return result;
}

template<class ReadBack>
static void testInPlaceMixed(OutputStream *output, std::string_view data, ReadBack readBack) {
    std::string_view rest = data;
    bool bufferFull = false;
    size_t overflows = 0;
    for (int i = 0; !rest.empty(); i++) {
        output->writeInPlace([&](void *buffer, size_t size) {
            EXPECT_GT(size, 0u);
            if (bufferFull)
                overflows++;
            size_t bytes = std::min({size, rest.size(), size_t(37)});
            memcpy(buffer, rest.data(), bytes);
            rest.remove_prefix(bytes);
            bufferFull = bytes == size;
            return bytes;
        });
        if (i % 3 == 0 && !rest.empty()) {
            output->write(rest.data(), 1);
            rest.remove_prefix(1);
            bufferFull = false;
        }
        EXPECT_EQ(output->position(), data.size() - rest.size());
    }
    output->close();

    EXPECT_EQ(readBack(), data);
    EXPECT_GT(overflows, 0u);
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
