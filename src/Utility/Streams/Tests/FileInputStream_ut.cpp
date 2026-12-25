#ifndef _WINDOWS
#   include <unistd.h> // For pipe(), write(), close().
#endif

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/System/Fs.h"

UNIT_TEST(FileInputStream, NonAsciiName) {
    // A file with a non-ASCII name should open.
    Path path = Path("tmp_\xd0\xbb\xd0\xbe\xd0\xbb_stream.txt");
    ScopedTestFile file(path, "lol");
    EXPECT_EQ(FileInputStream(path).readAll(), "lol");
}

UNIT_TEST(FileInputStream, Skip) {
    Path tmpfile = Path("tmp_test.txt");
    std::string data(3000, 'a');

    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write(data.data(), data.size());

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

    const char data[] = "hello\0world\0!";
    FileOutputStream(tmpfile).write(data, sizeof(data) - 1);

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

    std::string data = alphabetTestData(20000);

    FileOutputStream(tmpfile).write(data.data(), data.size());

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
    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), data);
    in.close();
}

UNIT_TEST(FileInputStream, SkipAndRead) {
    Path tmpfile = Path("tmp_skipread_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data = alphabetTestData(20000);

    FileOutputStream(tmpfile).write(data.data(), data.size());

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

    std::string data = alphabetTestData(2000);

    FileOutputStream(tmpfile).write(data.data(), data.size());

    // A small buffer, so that `skip(500)` still exceeds it after the 78 bytes the first skip leaves buffered.
    FileInputStream in(tmpfile, 128);

    // Small skip: goes through the buffer.
    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    skipped = in.skip(500);
    EXPECT_EQ(skipped, 500);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(550));
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkipPastEnd) {
    Path tmpfile = Path("tmp_largeskip_end_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile, 4);

    // Skip more than the file contains.
    size_t skipped = in.skip(1000);
    EXPECT_EQ(skipped, 5);

    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkipOfMaxSize) {
    // A skip so large that adding it to the position overflows should stop at the end of the file.
    Path tmpfile = Path("tmp_largeskip_max_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write(alphabetTestData(100));

    FileInputStream in(tmpfile, 4);
    EXPECT_EQ(in.skip(10), 10);
    EXPECT_EQ(in.skip(std::numeric_limits<size_t>::max()), 90);
    EXPECT_EQ(in.position(), 100);
    EXPECT_EQ(in.readAll(), "");
}

UNIT_TEST(FileInputStream, LargeSkipAfterFileGrows) {
    // A large skip should also go over what was written into the file after the stream was opened.
    Path tmpfile = Path("tmp_largeskip_grows_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(100);
    FileOutputStream(tmpfile).write(data.substr(0, 10));

    FileInputStream in(tmpfile, 4);
    FileOutputStream(tmpfile).write(data);
    EXPECT_EQ(in.skip(50), 50);
    EXPECT_EQ(in.skip(20), 20);
    EXPECT_EQ(in.position(), 70);
    EXPECT_EQ(in.readAll(), data.substr(70));
}

UNIT_TEST(FileInputStream, LargeSkipAfterFileShrinks) {
    // A large skip should stop at the end of a file that was truncated after the stream was opened.
    Path tmpfile = Path("tmp_largeskip_shrinks_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(100);
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile, 4);
    FileOutputStream(tmpfile).write(data.substr(0, 10));
    EXPECT_EQ(in.skip(50), 10);
    EXPECT_EQ(in.position(), 10);
    EXPECT_EQ(in.readAll(), "");
}

UNIT_TEST(FileInputStream, LargeSkipAfterFileShrinksBelowPosition) {
    // A large skip should go nowhere in a file that was truncated below the stream's position.
    Path tmpfile = Path("tmp_largeskip_shrinks_below_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(100);
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile, 4);
    EXPECT_EQ(in.skip(50), 50);
    FileOutputStream(tmpfile).write(data.substr(0, 10));
    EXPECT_EQ(in.skip(20), 0);
    EXPECT_EQ(in.position(), 50);
    EXPECT_EQ(in.readAll(), "");
}

UNIT_TEST(FileInputStream, OpenDirectory) {
    // Opening a directory should fail.
    EXPECT_THROW(FileInputStream in(Path(".")), Exception);
}

UNIT_TEST(FileInputStream, DevNull) {
    // The null device should open as an unsized stream that reads as empty.
#ifdef _WINDOWS
    FileInputStream in(Path("NUL"), 64);
#else
    FileInputStream in(Path("/dev/null"), 64);
#endif
    EXPECT_EQ(in.size(), -1);
    EXPECT_EQ(in.skip(1000), 0);
    EXPECT_EQ(in.readAll(), "");
    EXPECT_EQ(in.position(), 0);
}

#ifndef _WINDOWS
UNIT_TEST(FileInputStream, DevZero) {
    // /dev/zero should open as an unsized stream, and a large skip should read through it.
    FileInputStream in(Path("/dev/zero"), 64);
    EXPECT_EQ(in.size(), -1);
    EXPECT_EQ(in.skip(5000), 5000);
    EXPECT_EQ(in.position(), 5000);
}

UNIT_TEST(FileInputStream, Pipe) {
    // A pipe should open as an unsized stream that reads up to where the writer closed it.
    int fds[2] = {};
    ASSERT_EQ(pipe(fds), 0);
    ASSERT_EQ(write(fds[1], "hello", 5), 5);
    ::close(fds[1]);

    FileInputStream in(Path("/dev/fd/" + std::to_string(fds[0])));
    EXPECT_EQ(in.size(), -1);
    EXPECT_EQ(in.readAll(), "hello");
    in.close();
    ::close(fds[0]);
}
#endif

#ifdef __linux__
UNIT_TEST(FileInputStream, ProcFile) {
    // /proc/self/status should open as an unsized stream, as it reports a size of 0 whatever it holds.
    FileInputStream in(Path("/proc/self/status"));
    EXPECT_EQ(in.size(), -1);
    EXPECT_TRUE(in.readAll().starts_with("Name:"));
}

UNIT_TEST(FileInputStream, SysFile) {
    // The loopback interface's address in /sys should open as an unsized stream, and a large skip should stop at its
    // 18 bytes, though it reports the size of a page.
    FileInputStream in(Path("/sys/class/net/lo/address"), 4);
    EXPECT_EQ(in.size(), -1);
    EXPECT_EQ(in.skip(100), 18);
}

UNIT_TEST(FileInputStream, FileOver4GiB) {
    // Sizes and positions past 4 GiB should be reported in full, in a 32-bit build too.
    constexpr int64_t gib = 1024 * 1024 * 1024;
    Path tmpfile = Path("tmp_over_4gib_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).close();
    std::filesystem::resize_file(tmpfile.native(), 5 * gib); // Sparse on Linux, so it takes no disk space.

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), 5 * gib);
    EXPECT_EQ(in.skip(3 * gib), 3 * gib); // Two skips, as a 32-bit `size_t` can't hold 5 GiB.
    EXPECT_EQ(in.skip(3 * gib), 2 * gib); // Stops at the end of the file.
    EXPECT_EQ(in.position(), 5 * gib);
}
#endif

UNIT_TEST(FileInputStream, CloseIdempotent) {
    Path tmpfile = Path("tmp_closeidem_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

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

    FileOutputStream(tmpfile1).write("first");
    FileOutputStream(tmpfile2).write("second");

    FileInputStream in(tmpfile1);
    EXPECT_EQ(in.readAll(), "first");
    in.close();

    in.open(tmpfile2);
    EXPECT_TRUE(in.isOpen());
    EXPECT_EQ(in.readAll(), "second");
    in.close();
}

UNIT_TEST(FileInputStream, ReopenWhileOpen) {
    // Reopening an open stream with a bigger buffer size should work.
    Path tmpfile = Path("tmp_reopen_bigger_buffer_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data(100000, 'x');
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile, 4);
    in.skipOrFail(1); // Small skip, so that the stream gets a buffer.
    in.open(tmpfile, 1024 * 1024);
    EXPECT_EQ(in.readAll(), data);
}

UNIT_TEST(FileInputStream, FailedReopen) {
    // A reopen that fails should leave the stream closed.
    Path tmpfile = Path("tmp_failed_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write("x");

    FileInputStream in(tmpfile);
    EXPECT_THROW_MESSAGE(in.open(Path("no_such_dir/tmp_failed_reopen_test.txt")), "no_such_dir");
    EXPECT_FALSE(in.isOpen());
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

    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile, 64);
    EXPECT_EQ(in.readUntil('\0'), data);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllEmpty) {
    Path tmpfile = Path("tmp_readall_empty_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).close(); // Empty file.

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllAfterFileGrows) {
    // readAll should return what was written into the file after the stream was opened, however short it was then.
    Path tmpfile = Path("tmp_readall_grows_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(5000);

    for (size_t sizeAtOpen : {0, 10, 4999}) {
        FileOutputStream(tmpfile).write(data.substr(0, sizeAtOpen));
        FileInputStream in(tmpfile, 4); // Small, so that readAll reads straight into its string, not through the buffer.
        FileOutputStream(tmpfile).write(data);
        EXPECT_EQ(in.readAll(), data);
    }
}

UNIT_TEST(FileInputStream, ReadAllAfterReadPastSize) {
    // readAll after a read past the size the file had when it was opened should return the rest of the file.
    Path tmpfile = Path("tmp_readall_past_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(100);
    FileOutputStream(tmpfile).write(data.substr(0, 5));

    FileInputStream in(tmpfile);
    FileOutputStream(tmpfile).write(data);
    char buf[50];
    ASSERT_EQ(in.read(buf, sizeof(buf)), 50);
    EXPECT_EQ(in.readAll(), data.substr(50));
}

UNIT_TEST(FileInputStream, ReadAllAfterFileShrinks) {
    // readAll should return only what's left of a file that was truncated after the stream was opened.
    Path tmpfile = Path("tmp_readall_shrinks_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(100);
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile);
    FileOutputStream(tmpfile).write(data.substr(0, 10));
    std::string result;
    EXPECT_EQ(in.readAll(&result), 10);
    EXPECT_EQ(result, data.substr(0, 10));
}

UNIT_TEST(FileInputStream, SizeMatchesFileSize) {
    Path tmpfile = Path("tmp_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello world!");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), 12);
    in.close();
}

UNIT_TEST(FileInputStream, EmptyFileSize) {
    // An empty file should open with a size of 0.
    Path tmpfile = Path("tmp_empty_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).close();
    EXPECT_EQ(FileInputStream(tmpfile).size(), 0);
}

UNIT_TEST(FileInputStream, PositionStartsAtZero) {
    Path tmpfile = Path("tmp_pos_start_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.position(), 0);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnRead) {
    Path tmpfile = Path("tmp_pos_read_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello world");

    FileInputStream in(tmpfile);
    char buf[5];
    in.readOrFail(buf, 5);
    EXPECT_EQ(in.position(), 5);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnSkip) {
    Path tmpfile = Path("tmp_pos_skip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(2000, 'x');
    FileOutputStream(tmpfile).write(data);

    // Use small buffer to test skips both within and past the buffer.
    FileInputStream in(tmpfile, 128);

    (void) in.skip(50);
    EXPECT_EQ(in.position(), 50);

    (void) in.skip(200);
    EXPECT_EQ(in.position(), 250);

    EXPECT_EQ(in.readAll(), data.substr(250));
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(FileInputStream, PositionAfterReadAll) {
    Path tmpfile = Path("tmp_pos_readall_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello");
    EXPECT_EQ(in.position(), 5);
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
    EXPECT_EQ(in.position(), 3);
    in.close();

    in.open(tmpfile2);
    EXPECT_EQ(in.position(), 0);
    EXPECT_EQ(in.size(), 7);
    in.close();
}

UNIT_TEST(FileInputStream, ReadInPlace) {
    // readInPlace should refill an empty file buffer, and hand out the whole file in order when mixed with plain reads.
    std::string data = alphabetTestData(1000);
    Path tmpfile = Path("tmp_readinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write(data);

    FileInputStream input(tmpfile, 64);
    testInPlaceMixed(&input, data);
}

