#include <random>
#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Library/Compression/Compression.h"
#include "Library/Compression/ZlibInputStream.h"
#include "Library/Compression/ZlibOutputStream.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/Streams/Tests/UnsizedInputStream.h"

static std::string testData() {
    std::mt19937 rng(0);
    std::string result;
    for (size_t i = 0; i < 100000; i++)
        result += static_cast<char>(i < 50000 ? i * i % 251 : rng()); // Compressible, then random.
    return result;
}

class FailOnceInputStream : public UnsizedInputStream {
 public:
    using UnsizedInputStream::UnsizedInputStream;

 protected:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override {
        if (++_calls == 2)
            throw Exception("Cannot read");
        return UnsizedInputStream::_underflow(data, size, buffer);
    }

 private:
    int _calls = 0;
};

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
    std::string data = testData();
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
    std::string data = testData();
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
    std::string data = testData();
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
    std::string data = testData().substr(0, 4000); // Compressible, so deflate holds back its output until the flush.
    Path tmpfile = Path("tmp_zlib_flush_test.bin");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream target(tmpfile, 4);
    ZlibOutputStream out(&target);
    out.write(data);
    out.flush();
    target.flush();

    ZlibErrors errors; // The zlib stream isn't finished yet, so this takes the overload that doesn't throw.
    EXPECT_EQ(zlib::uncompress(Blob::fromFile(tmpfile), 0, &errors).str(), data);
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

UNIT_TEST(ZlibInputStream, Read) {
    // Reads of any size should give back the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {0, 100, 1000000}) {
        for (size_t readSize : {1, 37, 5000}) {
            BlobInputStream source(compressed);
            ZlibInputStream in(&source, bufferSize);
            std::string result;
            std::string chunk(readSize, '\0');
            while (size_t bytesRead = in.read(chunk.data(), readSize))
                result.append(chunk, 0, bytesRead);

            EXPECT_EQ(result, data);
        }
    }
}

UNIT_TEST(ZlibInputStream, ReadFromSmallSourceBuffer) {
    // Reading should give back the original data when the source hands out the compressed data a few bytes at a time.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    UnsizedInputStream source(compressed.data(), compressed.size(), 7);
    ZlibInputStream in(&source);
    EXPECT_EQ(in.readAll(), data);
}

UNIT_TEST(ZlibInputStream, ReadInPlace) {
    // readInPlace mixed with plain reads should give back the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {0, 100}) {
        BlobInputStream source(compressed);
        ZlibInputStream in(&source, bufferSize);
        testInPlaceMixed(&in, data);
    }
}

UNIT_TEST(ZlibInputStream, SkipAndReadUntil) {
    // Skips and reads up to a delimiter should land where they would in the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {0, 1, 100, 1000000}) {
        BlobInputStream source(compressed);
        ZlibInputStream in(&source, bufferSize);

        EXPECT_EQ(in.skip(1000), 1000);
        size_t delimiter = data.find('\0', 1000);
        EXPECT_EQ(in.readUntil('\0'), data.substr(1000, delimiter - 1000));
        EXPECT_EQ(in.skip(60000), 60000);
        EXPECT_EQ(in.readAll(), data.substr(delimiter + 1 + 60000));
        EXPECT_EQ(in.skip(1), 0);
    }
}

UNIT_TEST(ZlibInputStream, SkipPastEnd) {
    // A skip past the end of the stream should skip what's left and stop there, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {0, 100, 1000000}) {
        BlobInputStream source(compressed);
        ZlibInputStream in(&source, bufferSize);
        EXPECT_EQ(in.skip(500), 500);
        std::string read(10, '\0');
        in.readOrFail(read.data(), read.size());
        EXPECT_EQ(read, data.substr(500, 10));
        EXPECT_EQ(in.skip(data.size()), data.size() - 510);
    }
}

UNIT_TEST(ZlibInputStream, Empty) {
    // An empty zlib stream should read as empty.
    BlobInputStream source(zlib::compress(Blob()));
    ZlibInputStream in(&source);
    EXPECT_EQ(in.readAll(), "");
}

UNIT_TEST(ZlibInputStream, TrailingData) {
    // Data after the end of the zlib stream should stay unread in the source.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    BlobInputStream source(Blob::fromString(compressed + "garbage"));
    ZlibInputStream in(&source);
    EXPECT_EQ(in.readAll(), "hello");
    EXPECT_EQ(source.readAll(), "garbage");
}

UNIT_TEST(ZlibInputStream, Broken) {
    // A broken header, a broken checksum or a stream cut short should make reading to the end throw.
    std::string compressed(zlib::compress(Blob::fromString(testData())).str());
    std::string brokenHeader = compressed;
    brokenHeader[0] ^= 0xFF;
    std::string brokenChecksum = compressed;
    brokenChecksum.back() ^= 0xFF; // The last 4 bytes are the adler32.
    std::string truncated = compressed.substr(0, compressed.size() / 2);

    auto readToEnd = [](const std::string &broken) {
        BlobInputStream source(Blob::fromString(broken));
        ZlibInputStream in(&source);
        (void) in.readAll();
    };
    EXPECT_THROW(readToEnd(brokenHeader), Exception);
    EXPECT_THROW(readToEnd(brokenChecksum), Exception);
    EXPECT_THROW(readToEnd(truncated), Exception);
}

UNIT_TEST(ZlibInputStream, SourceThrows) {
    // A read that the source fails partway should throw, and so should every read after it.
    Blob compressed = zlib::compress(Blob::fromString("hello"));
    size_t refillSize = (compressed.size() + 1) / 2; // Two refills for the whole stream, and the second one throws.
    FailOnceInputStream source(compressed.data(), compressed.size(), refillSize);
    ZlibInputStream in(&source);
    std::string read(5, '\0');
    EXPECT_THROW((void) in.read(read.data(), read.size()), Exception);
    EXPECT_THROW((void) in.read(read.data(), read.size()), Exception);
}

UNIT_TEST(ZlibInputStream, BrokenStaysBroken) {
    // After a read finds the zlib stream broken, reads should keep throwing, and closing should not throw again.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    compressed[0] ^= 0xFF;
    BlobInputStream source(Blob::fromString(compressed));
    ZlibInputStream in(&source);
    EXPECT_THROW((void) in.readAll(), Exception);
    EXPECT_THROW((void) in.readAll(), Exception);
    EXPECT_NO_THROW(in.close());
}

UNIT_TEST(ZlibInputStream, CloseChecksChecksum) {
    // Closing after reading all the data should check the checksum, close the stream and leave the source after the
    // zlib stream.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    for (bool corrupt : {false, true}) {
        std::string payload = compressed + "tail";
        if (corrupt)
            payload[compressed.size() - 1] ^= 0xFF; // The last 4 bytes of the zlib stream are the adler32.
        UnsizedInputStream source(payload.data(), payload.size(), 1); // The read stops before the checksum.
        ZlibInputStream in(&source);
        std::string read(5, '\0');
        in.readOrFail(read.data(), read.size());
        EXPECT_EQ(read, "hello");
        if (corrupt) {
            EXPECT_THROW(in.close(), Exception);
        } else {
            EXPECT_NO_THROW(in.close());
        }
        EXPECT_FALSE(in.isOpen());
        EXPECT_EQ(source.readAll(), "tail");
    }
}

UNIT_TEST(ZlibInputStream, CloseWithDataLeft) {
    // Closing with data left unread should not check the checksum, also when the stream's buffer holds the rest.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    compressed.back() ^= 0xFF; // The last 4 bytes are the adler32.
    for (size_t bufferSize : {0, 5}) {
        // One byte per refill, so a 5-byte buffer fills up before zlib reaches the checksum.
        UnsizedInputStream source(compressed.data(), compressed.size(), 1);
        ZlibInputStream in(&source, bufferSize);
        char c = 0;
        in.readOrFail(&c, 1);
        EXPECT_EQ(c, 'h');
        EXPECT_NO_THROW(in.close());
    }
}

UNIT_TEST(ZlibInputStream, CloseWithDataBeforeCut) {
    // Closing with data left should not throw when the source is cut after that data.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    BlobInputStream source(Blob::fromString(compressed.substr(0, 5))); // Holds the codes for "he".
    ZlibInputStream in(&source);
    char c = 0;
    in.readOrFail(&c, 1);
    EXPECT_EQ(c, 'h');
    EXPECT_NO_THROW(in.close());
}

UNIT_TEST(ZlibInputStream, ReopenAfterClose) {
    // A stream reopened after reading to the end should read the new source from its start.
    BlobInputStream first(zlib::compress(Blob::fromString("first")));
    BlobInputStream second(zlib::compress(Blob::fromString("second")));
    ZlibInputStream in;
    in.open(&first);
    EXPECT_EQ(in.readAll(), "first");
    in.close();
    in.open(&second);
    EXPECT_EQ(in.readAll(), "second");
}
