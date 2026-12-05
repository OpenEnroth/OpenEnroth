#include <cstring>
#include <algorithm>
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

static std::string testData() {
    std::mt19937 rng(0);
    std::string result;
    for (size_t i = 0; i < 100000; i++)
        result += static_cast<char>(i < 50000 ? i * i % 251 : rng()); // Compressible, then random.
    return result;
}

class ThrowingOutputStream : public OutputStream {
 public:
    ThrowingOutputStream() {
        open({}, {});
    }

    virtual ~ThrowingOutputStream() {
        destroy();
    }

 private:
    virtual void _overflow(Buffer *, const void *, size_t) override {
        throw Exception("Cannot write");
    }

    virtual void _flush(Buffer *) override {}

    virtual void _close(Buffer *buffer, bool canThrow) override {
        OutputStream::_close(buffer, canThrow);
    }
};

UNIT_TEST(ZlibOutputStream, Write) {
    // Small and large writes should decompress back into the data written, whatever the buffer size.
    std::string data = testData();
    for (size_t bufferSize : {0, 100, 1000000}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        std::string_view rest = data;
        for (size_t size : {1, 1, 37, 99, 101, 1000, 70000}) {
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
        std::string_view rest = data;
        while (!rest.empty()) {
            out.writeInPlace([&](void *buffer, size_t size) {
                size_t bytes = std::min({size, rest.size(), size_t(37)});
                memcpy(buffer, rest.data(), bytes);
                rest.remove_prefix(bytes);
                return bytes;
            });
            std::string_view plain = rest.substr(0, 3);
            out.write(plain);
            rest.remove_prefix(plain.size());
        }
        out.close();
        target.close();

        EXPECT_EQ(zlib::uncompress(compressed).str(), data);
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
    // Flushing should make everything written so far decompress from the target, whatever the buffer size.
    for (size_t bufferSize : {0, 100}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        out.write("hello");
        out.flush();
        out.flush(); // zlib reports a flush with nothing new as Z_BUF_ERROR.

        ZlibErrors errors;
        EXPECT_EQ(zlib::uncompress(compressed, 0, &errors).str(), "hello");
        EXPECT_EQ(errors, ZLIB_STREAM_ERROR); // The zlib stream isn't finished yet.

        out.write(" world");
        out.close();
        target.close();
        EXPECT_EQ(zlib::uncompress(compressed).str(), "hello world");
    }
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
    // An error from the target should come out of close, but not out of the destructor that runs after it.
    ThrowingOutputStream target;
    ZlibOutputStream out(&target, 100); // Buffered, so that close is the first to reach the target.
    out.write("hello");
    EXPECT_THROW(out.close(), Exception);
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
    for (size_t bufferSize : {1, 100, 1000000}) {
        for (size_t readSize : {1, 37, 5000}) {
            BlobInputStream source(compressed);
            ZlibInputStream in(&source, bufferSize);
            std::string result;
            std::string chunk(readSize, '\0');
            while (size_t bytesRead = in.read(chunk.data(), readSize))
                result.append(chunk, 0, bytesRead);

            EXPECT_EQ(result, data);
            EXPECT_EQ(in.position(), data.size());
        }
    }
}

UNIT_TEST(ZlibInputStream, SkipAndReadUntil) {
    // Skips and reads up to a delimiter should land where they would in the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {1, 100, 1000000}) {
        BlobInputStream source(compressed);
        ZlibInputStream in(&source, bufferSize);

        EXPECT_EQ(in.skip(1000), 1000);
        size_t delimiter = data.find('\0', 1000);
        EXPECT_EQ(in.readUntil('\0'), data.substr(1000, delimiter - 1000));
        EXPECT_EQ(in.skip(60000), 60000);
        EXPECT_EQ(in.readAll(), data.substr(delimiter + 1 + 60000));
        EXPECT_EQ(in.skip(1), 0);
        EXPECT_EQ(in.position(), data.size());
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
    // A broken header, a broken checksum or a stream cut short should make reading throw by the time a read hits the
    // end of the zlib stream.
    std::string data = testData();
    std::string compressed(zlib::compress(Blob::fromString(data)).str());
    std::string brokenHeader = compressed;
    brokenHeader[0] ^= 0xFF;
    std::string brokenChecksum = compressed;
    brokenChecksum.back() ^= 0xFF; // The last 4 bytes are the adler32.
    std::string truncated = compressed.substr(0, compressed.size() / 2);

    auto readToEnd = [&](const std::string &broken) {
        BlobInputStream source(Blob::fromString(broken));
        ZlibInputStream in(&source);
        std::string result(data.size(), '\0');
        in.readOrFail(result.data(), result.size());
        (void) in.skip(1);
    };
    EXPECT_THROW(readToEnd(brokenHeader), Exception);
    EXPECT_THROW(readToEnd(brokenChecksum), Exception);
    EXPECT_THROW(readToEnd(truncated), Exception);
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
