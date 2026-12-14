#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <system_error>

#ifdef __linux__
#   include <sys/resource.h>
#endif

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/System/Fs.h"

#ifdef __linux__
static void limitFileSize(rlim_t limit) {
    rlimit value = {};
    getrlimit(RLIMIT_FSIZE, &value);
    value.rlim_cur = std::min(limit, value.rlim_max);
    setrlimit(RLIMIT_FSIZE, &value);
}
#endif

UNIT_TEST(FileOutputStream, Write) {
    Path tmpfile = Path("tmp_test.txt");
    const char *tmpfilecontent = "1234\n";
    size_t tmpfilesize = strlen(tmpfilecontent);

    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write(tmpfilecontent, tmpfilesize);
    out.close();

    FileInputStream in(tmpfile);

    char buf[1024] = {};
    size_t bytes = in.read(buf, 1024);;
    EXPECT_EQ(bytes, 5);
    EXPECT_EQ(strcmp(buf, tmpfilecontent), 0);

    bytes = in.read(buf, 1024);
    EXPECT_EQ(bytes, 0);
    in.close();
}

UNIT_TEST(FileOutputStream, FlushMidStream) {
    Path tmpfile = Path("tmp_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.flush();

    {
        FileInputStream in(tmpfile);
        EXPECT_EQ(in.readAll(), "hello");
    }

    out.write(" world");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello world");
}

UNIT_TEST(FileOutputStream, LargeWriteBypassesBuffer) {
    // Use a small buffer so that a large write goes through the direct-write path in _overflow.
    Path tmpfile = Path("tmp_largewrite_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);
    std::string large(1024, 'x');
    out.write(large.data(), large.size());
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), large);
}

UNIT_TEST(FileOutputStream, MixedSmallAndLargeWrites) {
    Path tmpfile = Path("tmp_mixed_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);

    std::string expected;

    out.write("hello");
    expected += "hello";

    std::string large(256, 'y');
    out.write(large.data(), large.size());
    expected += large;

    out.write(" end");
    expected += " end";

    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), expected);
}

UNIT_TEST(FileOutputStream, CloseIdempotent) {
    Path tmpfile = Path("tmp_closeidem_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();
    EXPECT_FALSE(out.isOpen());
    EXPECT_NO_THROW(out.close()); // Double close is fine.
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(FileOutputStream, ReopenAfterClose) {
    Path tmpfile = Path("tmp_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("first");
    out.close();

    out.open(tmpfile);
    out.write("second");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "second"); // File is overwritten, not appended.
}

UNIT_TEST(FileOutputStream, ReopenWhileOpen) {
    // Reopening an open stream should flush the first file, and write the second one with the new buffer size.
    Path tmpfile1 = Path("tmp_reopen_open1_test.txt");
    Path tmpfile2 = Path("tmp_reopen_open2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);
    std::string data(100, 'x');

    FileOutputStream out(tmpfile1, 4);
    out.write("abc"); // Fits into the buffer, so nothing reaches the file before the reopen.
    out.open(tmpfile2, 1024);
    out.write(data);
    out.close();

    EXPECT_EQ(FileInputStream(tmpfile1).readAll(), "abc");
    EXPECT_EQ(FileInputStream(tmpfile2).readAll(), data);
}

UNIT_TEST(FileOutputStream, FailedReopen) {
    // A reopen that fails should leave the stream closed.
    Path tmpfile = Path("tmp_failed_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream out(tmpfile);
    EXPECT_THROW_MESSAGE(out.open(Path("no_such_dir/tmp_failed_reopen_test.txt")), "no_such_dir");
    EXPECT_FALSE(out.isOpen());
}

#ifdef __linux__ // Only Linux has /dev/full, which fails every write.
UNIT_TEST(FileOutputStream, FailedClose) {
    // A close that fails should still close the stream.
    FileOutputStream out(Path("/dev/full"));
    out.write("abc"); // Fits into the buffer, so the write fails only at the close.
    EXPECT_THROW(out.close(), Exception);
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(FileOutputStream, WriteAfterFailedWrite) {
    // After a failed write, writes that reach the file and the close should throw without trying to write again.
    FileOutputStream out(Path("/dev/full"), 64);
    out.write("abc");
    EXPECT_THROW_MESSAGE(out.flush(), std::make_error_code(std::errc::no_space_on_device).message());
    EXPECT_THROW_MESSAGE(out.write(std::string(100, 'x')), "an earlier write failed");
    EXPECT_THROW_MESSAGE(out.close(), "an earlier write failed");
    EXPECT_FALSE(out.isOpen());
}
#endif // __linux__

#ifdef __linux__ // Linux cuts a write short at the file size limit, and fails the next one.
UNIT_TEST(FileOutputStream, FailedFlushNotWrittenAgain) {
    // A flush that only partly reached the file should not be written again by close.
    Path tmpfile = Path("tmp_failed_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(50);

    EXPECT_EXIT({
        signal(SIGXFSZ, SIG_IGN); // Otherwise writing past the file size limit kills the process.
        FileOutputStream out(tmpfile, 64);
        out.write(data);
        limitFileSize(20);
        try {
            out.flush();
        } catch (const Exception &) {}
        limitFileSize(RLIM_INFINITY);
        try {
            out.close();
        } catch (const Exception &) {}
        fprintf(stderr, "written: %s\n", FileInputStream(tmpfile).readAll().c_str());
        std::_Exit(0);
    }, testing::ExitedWithCode(0), testing::HasSubstr("written: " + data.substr(0, 20) + "\n"));
}

UNIT_TEST(FileOutputStream, FailedLargeWriteNotWrittenAgain) {
    // A large write that only partly reached the file should not have the buffer before it written again by close.
    Path tmpfile = Path("tmp_failed_large_write_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetTestData(110);

    EXPECT_EXIT({
        signal(SIGXFSZ, SIG_IGN); // Otherwise writing past the file size limit kills the process.
        FileOutputStream out(tmpfile, 64);
        out.write(data.substr(0, 10));
        limitFileSize(15);
        try {
            out.write(data.substr(10));
        } catch (const Exception &) {}
        limitFileSize(RLIM_INFINITY);
        try {
            out.close();
        } catch (const Exception &) {}
        fprintf(stderr, "written: %s\n", FileInputStream(tmpfile).readAll().c_str());
        std::_Exit(0);
    }, testing::ExitedWithCode(0), testing::HasSubstr("written: " + data.substr(0, 15) + "\n"));
}
#endif // __linux__

UNIT_TEST(FileOutputStream, PositionStartsAtZero) {
    Path tmpfile = Path("tmp_pos_start_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    EXPECT_EQ(out.position(), 0u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAdvancesOnWrite) {
    Path tmpfile = Path("tmp_pos_write_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    EXPECT_EQ(out.position(), 5u);
    out.write(" world");
    EXPECT_EQ(out.position(), 11u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAfterFlush) {
    Path tmpfile = Path("tmp_pos_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.flush();
    EXPECT_EQ(out.position(), 5u);
    out.write(" world");
    EXPECT_EQ(out.position(), 11u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAfterLargeWrite) {
    Path tmpfile = Path("tmp_pos_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);
    std::string large(1024, 'x');
    out.write(large);
    EXPECT_EQ(out.position(), 1024u);
    out.close();
}

UNIT_TEST(FileOutputStream, DestructorFlushesBuffer) {
    Path tmpfile = Path("tmp_dtor_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    {
        FileOutputStream out(tmpfile);
        out.write("hello");
        // No explicit close() - destructor should flush.
    }

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello");
}

UNIT_TEST(FileOutputStream, PositionResetsOnReopen) {
    Path tmpfile = Path("tmp_pos_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    EXPECT_EQ(out.position(), 5u);
    out.close();

    out.open(tmpfile);
    EXPECT_EQ(out.position(), 0u);
    out.close();
}

UNIT_TEST(FileOutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should write the data into the file unchanged.
    std::string data = alphabetTestData(10000);
    Path tmpfile = Path("tmp_writeinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream output(tmpfile, 64);
    testInPlaceMixed(&output, data, [&] { return FileInputStream(tmpfile).readAll(); });
}
