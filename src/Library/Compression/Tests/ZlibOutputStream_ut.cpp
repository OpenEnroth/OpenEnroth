#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Library/Compression/Compression.h"
#include "Library/Compression/Tests/ZlibTestData.h"
#include "Library/Compression/ZlibOutputStream.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/System/Fs.h"

class FailOnceOutputStream : public BlobOutputStream {
 public:
    using BlobOutputStream::BlobOutputStream;

 protected:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override {
        if (++_calls == 1)
            throw Exception("Cannot write");
        BlobOutputStream::_overflow(buffer, data, size);
    }

 private:
    int _calls = 0;
};

UNIT_TEST(ZlibOutputStream, Write) {
    // Small and large writes should decompress back into the data written, whatever the buffer size.
    std::string data = zlibTestData();
    for (size_t bufferSize : {0, 100, 1000000}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        std::string_view rest = data;
        for (size_t size : {1, 1, 37, 99, 101, 1, 1000, 70000}) {
            out.write(rest.substr(0, size));
            rest.remove_prefix(size);
        }
        out.write(rest);
        out.close();
        target.close();

        EXPECT_EQ(zlib::uncompress(compressed).str(), data);
    }
}

UNIT_TEST(ZlibOutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should decompress back into the data written, whatever the buffer size.
    std::string data = zlibTestData();
    for (size_t bufferSize : {0, 100}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        testInPlaceMixed(&out, data, [&] {
            target.close();
            return std::string(zlib::uncompress(compressed).str());
        });
    }
}

UNIT_TEST(ZlibOutputStream, Empty) {
    // A stream with nothing written should still make a complete zlib stream.
    Blob compressed;
    BlobOutputStream target(&compressed);
    ZlibOutputStream out(&target);
    out.close();
    target.close();

    EXPECT_EQ(zlib::uncompress(compressed).size(), 0);
}

UNIT_TEST(ZlibOutputStream, Flush) {
    // Flushing should make everything written so far decompress from the target once that's flushed too, whatever
    // the buffer size.
    std::string data = zlibTestData();
    for (size_t bufferSize : {0, 1000000}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        out.write(data);
        out.flush();
        out.flush(); // zlib reports a flush with nothing new as Z_BUF_ERROR.
        EXPECT_EQ(compressed.size(), 0); // BlobOutputStream fills the blob only when flushed.
        target.flush();

        ZlibErrors errors; // The zlib stream isn't finished yet, so this takes the overload that doesn't throw.
        EXPECT_EQ(zlib::uncompress(compressed, 0, &errors).str(), data);

        out.write("tail");
        out.close();
        target.close();
        EXPECT_EQ(zlib::uncompress(compressed).str(), data + "tail");
    }
}

UNIT_TEST(ZlibOutputStream, FlushIntoSmallBuffer) {
    // Flushing into a target that only ever has a few bytes of room should finish, and make the data decompress.
    std::string data = zlibTestData().substr(0, 4000); // Compressible, so deflate holds back its output until the flush.
    Path tmpfile = Path("tmp_zlib_flush_test.bin");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream target(tmpfile, 4);
    ZlibOutputStream out(&target);
    out.write(data);
    out.flush();
    target.flush();

    ZlibErrors errors; // The zlib stream isn't finished yet, so this takes the overload that doesn't throw.
    EXPECT_EQ(zlib::uncompress(fs::read(tmpfile), 0, &errors).str(), data);
}

UNIT_TEST(ZlibOutputStream, LeavesTargetOpen) {
    // Closing should finish the zlib stream and leave the target open.
    Blob blob;
    BlobOutputStream target(&blob);
    target.write("head");
    ZlibOutputStream out(&target);
    out.write("hello");
    out.close();
    ASSERT_TRUE(target.isOpen());
    target.write("tail");
    target.close();

    EXPECT_EQ(zlib::uncompress(blob.subBlob(4, blob.size() - 8)).str(), "hello");
}

UNIT_TEST(ZlibOutputStream, DestructorFinishes) {
    // A stream destroyed without a close should still finish the zlib stream.
    Blob compressed;
    BlobOutputStream target(&compressed);
    {
        ZlibOutputStream out(&target);
        out.write("hello");
    }
    target.close();

    EXPECT_EQ(zlib::uncompress(compressed).str(), "hello");
}

UNIT_TEST(ZlibOutputStream, TargetThrows) {
    // A write the target fails should make later writes and the close throw, and leave the zlib stream unfinished.
    Blob blob;
    FailOnceOutputStream target(&blob);
    ZlibOutputStream out(&target);
    EXPECT_THROW(out.write("hello"), Exception);
    EXPECT_THROW(out.write("world"), Exception);
    EXPECT_THROW(out.close(), Exception);
    target.close();

    EXPECT_THROW((void) zlib::uncompress(blob), Exception);
}

UNIT_TEST(ZlibOutputStream, TargetThrowsOnClose) {
    // A close that the target fails should throw, and still close the stream.
    Blob blob;
    FailOnceOutputStream target(&blob);
    ZlibOutputStream out(&target, 100); // Buffered, so that the close is the first to reach the target.
    out.write("hello");
    EXPECT_THROW(out.close(), Exception);
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(ZlibOutputStream, TargetThrowsInDestructor) {
    // Destroying a stream whose target fails should not throw.
    Blob blob;
    FailOnceOutputStream target(&blob);
    ZlibOutputStream out(&target, 100); // Buffered, so that the destructor is the first to reach the target.
    out.write("hello");
}

UNIT_TEST(ZlibOutputStream, ReopenThrowsOnClose) {
    // Opening a stream that's open should close it first, and throw if that close fails.
    Blob failing;
    FailOnceOutputStream failingTarget(&failing);
    Blob blob;
    BlobOutputStream target(&blob);
    ZlibOutputStream out(&failingTarget, 100); // Buffered, so that the close is the first to reach the target.
    out.write("hello");
    EXPECT_THROW(out.open(&target), Exception);
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(ZlibOutputStream, ReopenAfterClose) {
    // A stream reopened after a close should write a new zlib stream into the new target.
    Blob first;
    Blob second;
    BlobOutputStream firstTarget(&first);
    BlobOutputStream secondTarget(&second);
    ZlibOutputStream out;
    out.open(&firstTarget);
    out.write("first");
    out.close();
    out.open(&secondTarget);
    out.write("second");
    out.close();
    firstTarget.close();
    secondTarget.close();

    EXPECT_EQ(zlib::uncompress(first).str(), "first");
    EXPECT_EQ(zlib::uncompress(second).str(), "second");
}
