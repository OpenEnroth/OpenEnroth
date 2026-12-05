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
    auto produce = [&](size_t maxSize) {
        output->writeInPlace([&](void *buffer, size_t bufferSize) {
            size_t bytes = std::min({bufferSize, maxSize, rest.size()});
            memcpy(buffer, rest.data(), bytes);
            rest.remove_prefix(bytes);
            return bytes;
        });
    };

    int rounds = 0;
    while (!rest.empty()) {
        produce(rest.size()); // Fills all the free space, so that the next call has to make room.
        produce(50);
        if (!rest.empty()) {
            output->write(rest.data(), 1);
            rest.remove_prefix(1);
        }
        rounds++;
    }
    EXPECT_EQ(output->position(), data.size());
    output->close();

    EXPECT_EQ(readBack(), data);
    EXPECT_GE(rounds, 2); // The data didn't fit into one buffer, so writeInPlace had to make room.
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
