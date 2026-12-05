#include <cstdlib>
#include <algorithm>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/System/Fs.h"

UNIT_TEST(FileInputStream, Skip) {
    Path tmpfile = Path("tmp_test.txt");
    std::string data(3000, 'a');

    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    FileInputStream in(tmpfile);
    size_t bytes = in.skip(50);
    EXPECT_EQ(bytes, 50);

    bytes = in.skip(2000);
    EXPECT_EQ(bytes, 2000);

    char buf[1024] = {};
    bytes = in.read(buf, 1024);
    EXPECT_EQ(bytes, 950);
    EXPECT_EQ(std::string_view(buf, 950), std::string(950, 'a'));
    in.close();
}

UNIT_TEST(FileInputStream, ExceptionMessages) {
    const char *fileName = "afjhrbluxnkskghelxrigjmgdhckeog.txt";

    EXPECT_FALSE(fs::exists(fileName));
    EXPECT_THROW_MESSAGE(FileInputStream in(fileName), fileName);
}

UNIT_TEST(FileInputStream, ReadUntil) {
    Path tmpfile = Path("tmp_readuntil_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    const char data[] = "hello\0world\0!";
    out.write(data, sizeof(data) - 1);
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readUntil('\0'), "hello");
    EXPECT_EQ(in.readUntil('\0'), "world");
    EXPECT_EQ(in.readAll(), "!");
    in.close();
}

UNIT_TEST(FileInputStream, ReadUntilLargeData) {
    Path tmpfile = Path("tmp_readuntil_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string first(10000, 'a');
    std::string second(5000, 'b');

    FileOutputStream out(tmpfile);
    out.write(first.data(), first.size());
    char delim = '\0';
    out.write(&delim, 1);
    out.write(second.data(), second.size());
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readUntil('\0'), first);
    EXPECT_EQ(in.readAll(), second);
    in.close();
}

UNIT_TEST(FileInputStream, ReadSmallChunks) {
    Path tmpfile = Path("tmp_readchunks_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(20000, 'x');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    FileInputStream in(tmpfile);
    std::string result;
    char buf[100];
    while (true) {
        size_t bytes = in.read(buf, sizeof(buf));
        if (bytes == 0) break;
        result.append(buf, bytes);
    }
    EXPECT_EQ(result, data);
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllLargeFile) {
    Path tmpfile = Path("tmp_readall_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(50000, 'z');
    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), data);
    in.close();
}

UNIT_TEST(FileInputStream, SkipAndRead) {
    Path tmpfile = Path("tmp_skipread_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(20000, 'a');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    FileInputStream in(tmpfile);

    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    skipped = in.skip(15000);
    EXPECT_EQ(skipped, 15000);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(15050));
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkip) {
    Path tmpfile = Path("tmp_largeskip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(2000, 'a');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    // Use a small buffer so that skip(200) exceeds buffer size and triggers the seek path.
    FileInputStream in(tmpfile, 128);

    // Small skip: goes through buffered fread.
    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    // Large skip: exceeds buffer size, triggers fseeko.
    skipped = in.skip(200);
    EXPECT_EQ(skipped, 200);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(250));
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkipPastEnd) {
    Path tmpfile = Path("tmp_largeskip_end_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();

    FileInputStream in(tmpfile, 4);

    // Skip more than the file contains.
    size_t skipped = in.skip(1000);
    EXPECT_EQ(skipped, 5);

    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, CloseIdempotent) {
    Path tmpfile = Path("tmp_closeidem_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();

    FileInputStream in(tmpfile);
    in.close();
    EXPECT_FALSE(in.isOpen());
    EXPECT_NO_THROW(in.close()); // Double close is fine.
    EXPECT_FALSE(in.isOpen());
}

UNIT_TEST(FileInputStream, ReopenAfterClose) {
    Path tmpfile1 = Path("tmp_reopen1_test.txt");
    Path tmpfile2 = Path("tmp_reopen2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);

    {
        FileOutputStream out(tmpfile1);
        out.write("first");
        out.close();
    }
    {
        FileOutputStream out(tmpfile2);
        out.write("second");
        out.close();
    }

    FileInputStream in(tmpfile1);
    EXPECT_EQ(in.readAll(), "first");
    in.close();

    in.open(tmpfile2);
    EXPECT_TRUE(in.isOpen());
    EXPECT_EQ(in.readAll(), "second");
    in.close();
}

UNIT_TEST(FileInputStream, ReadUntilMultiRefill) {
    Path tmpfile = Path("tmp_readuntil_multirefill_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    // 500 bytes of 'a', then a '\0' delimiter, then 200 bytes of 'b'.
    // With a 64-byte buffer, readUntil needs ~8 refills to find the delimiter.
    std::string first(500, 'a');
    std::string second(200, 'b');

    FileOutputStream out(tmpfile);
    out.write(first.data(), first.size());
    char delim = '\0';
    out.write(&delim, 1);
    out.write(second.data(), second.size());
    out.close();

    FileInputStream in(tmpfile, 64);
    EXPECT_EQ(in.readUntil('\0'), first);
    EXPECT_EQ(in.readAll(), second);
    in.close();
}

UNIT_TEST(FileInputStream, ReadUntilNotFound) {
    Path tmpfile = Path("tmp_readuntil_notfound_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    // No delimiter in data — readUntil should return everything.
    std::string data(300, 'x');

    FileOutputStream out(tmpfile);
    out.write(data.data(), data.size());
    out.close();

    FileInputStream in(tmpfile, 64);
    EXPECT_EQ(in.readUntil('\0'), data);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllEmpty) {
    Path tmpfile = Path("tmp_readall_empty_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.close(); // Empty file.

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, SizeMatchesFileSize) {
    Path tmpfile = Path("tmp_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello world!");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), 12u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionStartsAtZero) {
    Path tmpfile = Path("tmp_pos_start_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.position(), 0u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnRead) {
    Path tmpfile = Path("tmp_pos_read_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello world");
    out.close();

    FileInputStream in(tmpfile);
    char buf[5];
    in.readOrFail(buf, 5);
    EXPECT_EQ(in.position(), 5u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnSkip) {
    Path tmpfile = Path("tmp_pos_skip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(2000, 'x');
    FileOutputStream out(tmpfile);
    out.write(data);
    out.close();

    // Use small buffer to test both buffered and seeked skips.
    FileInputStream in(tmpfile, 128);

    (void) in.skip(50);
    EXPECT_EQ(in.position(), 50u);

    (void) in.skip(200); // Large skip via seek.
    EXPECT_EQ(in.position(), 250u);

    EXPECT_EQ(in.readAll(), data.substr(250));
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(FileInputStream, PositionAfterReadAll) {
    Path tmpfile = Path("tmp_pos_readall_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello");
    EXPECT_EQ(in.position(), 5u);
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(FileInputStream, PositionResetsOnReopen) {
    Path tmpfile1 = Path("tmp_pos_reopen1_test.txt");
    Path tmpfile2 = Path("tmp_pos_reopen2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);

    FileOutputStream out1(tmpfile1);
    out1.write("first");
    out1.close();

    FileOutputStream out2(tmpfile2);
    out2.write("second!");
    out2.close();

    FileInputStream in(tmpfile1);
    (void) in.skip(3);
    EXPECT_EQ(in.position(), 3u);
    in.close();

    in.open(tmpfile2);
    EXPECT_EQ(in.position(), 0u);
    EXPECT_EQ(in.size(), 7u);
    in.close();
}

UNIT_TEST(FileInputStream, ReadInPlace) {
    // readInPlace should refill an empty buffer, and hand out the whole stream in order when mixed with plain reads.
    Path tmpfile = Path("tmp_readinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data;
    for (int i = 0; i < 1000; i++)
        data += static_cast<char>('a' + i % 26);
    FileOutputStream out(tmpfile);
    out.write(data);
    out.close();

    FileInputStream in(tmpfile, 64);
    std::string result;
    auto consume = [&](size_t maxSize) {
        in.readInPlace([&](const void *buffer, size_t size) {
            EXPECT_EQ(size == 0, result.size() == data.size());
            size_t bytes = std::min(size, maxSize);
            result.append(static_cast<const char *>(buffer), bytes);
            return bytes;
        });
    };
    while (result.size() < data.size()) {
        consume(data.size()); // Takes everything buffered, so that the next call has to refill.
        consume(50);
        char c;
        result.append(&c, in.read(&c, 1));
        EXPECT_EQ(in.position(), result.size());
    }
    consume(data.size());
    EXPECT_EQ(result, data);
}
