#ifndef _WINDOWS
#   include <unistd.h>
#endif

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/System/Fs.h"

UNIT_TEST(Fs, ExistsStat) {
    // Files and missing paths.
    ScopedTestFile tmp("tmp_fs_test.txt", "lol");

    EXPECT_TRUE(fs::exists("tmp_fs_test.txt"));
    EXPECT_EQ(fs::stat("tmp_fs_test.txt"), FileStat(FILE_REGULAR, 3));

    EXPECT_FALSE(fs::exists("tmp_fs_doesnt_exist"));
    EXPECT_EQ(fs::stat("tmp_fs_doesnt_exist"), FileStat());
    EXPECT_EQ(fs::stat("tmp_fs_doesnt_exist").size, -1);
}

UNIT_TEST(Fs, Walk) {
    // `walk` should split a path after the part that exists, and return the whole path if all of it exists.
    ScopedTestFolder dir("tmp_fs_walk");
    fs::mkdirs("tmp_fs_walk/a");
    ScopedTestFile file("tmp_fs_walk/a/b.lod", "lol");

    PathView tail;
    EXPECT_EQ(fs::walk("tmp_fs_walk/a/b.lod", &tail), "tmp_fs_walk/a/b.lod");
    EXPECT_EQ(tail, "");
    EXPECT_EQ(fs::walk("tmp_fs_walk/a/b.lod/c/d", &tail), "tmp_fs_walk/a/b.lod");
    EXPECT_EQ(tail, "c/d");
    EXPECT_EQ(fs::walk("tmp_fs_walk//a//x", &tail), "tmp_fs_walk//a");
    EXPECT_EQ(tail, "x");
    EXPECT_EQ(fs::walk("tmp_fs_doesnt_exist/a", &tail), "");
    EXPECT_EQ(tail, "tmp_fs_doesnt_exist/a");
    EXPECT_EQ(fs::walk("/tmp_fs_doesnt_exist/a", &tail), "/");
    EXPECT_EQ(tail, "tmp_fs_doesnt_exist/a");
    EXPECT_EQ(fs::walk("", &tail), "");
    EXPECT_EQ(tail, "");
#ifdef _WINDOWS
    EXPECT_EQ(fs::walk("tmp_fs_walk\\a/b.lod\\c", &tail), "tmp_fs_walk\\a/b.lod");
    EXPECT_EQ(tail, "c");
#endif
}

UNIT_TEST(Fs, MkdirsRoot) {
    // Creating the root directory, a drive root on Windows, does nothing.
    EXPECT_NO_THROW(fs::mkdirs(fs::cwd().root()));
}

UNIT_TEST(Fs, LsRemoveMkdirs) {
    // A directory tree gets created, listed and removed.
    ScopedTestFolder dir("tmp_fs_dir");

    fs::mkdirs("tmp_fs_dir/a/b");
    EXPECT_TRUE(fs::exists("tmp_fs_dir/a/b"));
    EXPECT_EQ(fs::stat("tmp_fs_dir/a/b"), FileStat(FILE_DIRECTORY, -1));
    fs::mkdirs("tmp_fs_dir/a/b"); // Already exists.

    ScopedTestFile tmp("tmp_fs_dir/1.txt", "");
    std::vector<DirectoryEntry> entries = fs::ls("tmp_fs_dir");
    std::ranges::sort(entries);
    EXPECT_EQ(entries, std::vector<DirectoryEntry>({{"1.txt", FILE_REGULAR}, {"a", FILE_DIRECTORY}}));

    EXPECT_TRUE(fs::remove("tmp_fs_dir"));
    EXPECT_FALSE(fs::remove("tmp_fs_dir"));
    EXPECT_FALSE(fs::exists("tmp_fs_dir"));
}

UNIT_TEST(Fs, RemoveBelowFile) {
    // Nothing can be below a file, so removing a path there should find nothing to remove.
    ScopedTestFile file("tmp_fs_file.txt", "lol");

    EXPECT_FALSE(fs::remove("tmp_fs_file.txt/a"));
    EXPECT_TRUE(fs::exists("tmp_fs_file.txt"));
}

UNIT_TEST(Fs, LsNonAscii) {
    // Non-ASCII names have to come back from `ls` unchanged.
    std::string name = "\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB.txt"; // "файл.txt" in UTF-8.
    ScopedTestFolder dir("tmp_fs_non_ascii");
    ScopedTestFile tmp(Path("tmp_fs_non_ascii") / name, "");

    EXPECT_EQ(fs::ls("tmp_fs_non_ascii"), std::vector<DirectoryEntry>({{name, FILE_REGULAR}}));
}

UNIT_TEST(Fs, LsNotADirectory) {
    // `ls` throws for a path that isn't a directory.
    ScopedTestFile file("tmp_fs_not_a_dir.txt", "lol");

    EXPECT_THROW_MESSAGE((void) fs::ls("tmp_fs_doesnt_exist"), "Couldn't list 'tmp_fs_doesnt_exist': ");
    EXPECT_THROW((void) fs::ls("tmp_fs_not_a_dir.txt"), Exception);

    EXPECT_THROW(fs::mkdirs("tmp_fs_not_a_dir.txt"), Exception);

    ScopedTestFolder dir("tmp_fs_empty_dir");
    EXPECT_TRUE(fs::ls("tmp_fs_empty_dir").empty());
}

UNIT_TEST(Fs, Absolute) {
    // A relative path resolves against the cwd, and an absolute path stays as it is.
    Path cwd = fs::cwd();
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(fs::absolute("a").normalized(), (cwd / "a").normalized());
    EXPECT_EQ(fs::absolute(cwd), cwd);
}

UNIT_TEST(Fs, EmptyPath) {
    // An empty path is invalid, and behaves as a path that doesn't exist and can't be created.
    EXPECT_FALSE(fs::exists(""));
    EXPECT_EQ(fs::stat(""), FileStat());
    EXPECT_THROW((void) fs::ls(""), Exception);
    EXPECT_FALSE(fs::remove(""));
    EXPECT_THROW(fs::mkdirs(""), Exception);
    EXPECT_THROW((void) fs::absolute(""), Exception);
    EXPECT_THROW((void) fs::read(""), Exception);
    EXPECT_THROW(fs::write("", Blob::view("lol")), Exception);
}

UNIT_TEST(Fs, TrailingSlash) {
    // A folder should work with a trailing slash. A file shouldn't be found, read, written to or removed with one.
    ScopedTestFolder dir("tmp_fs_slash");
    ScopedTestFile file("tmp_fs_slash/file.txt", "lol");

    EXPECT_FALSE(fs::exists("tmp_fs_slash/file.txt/"));
    EXPECT_EQ(fs::stat("tmp_fs_slash/file.txt/"), FileStat());
    PathView tail;
    EXPECT_EQ(fs::walk("tmp_fs_slash/file.txt/", &tail), "tmp_fs_slash/file.txt");
    EXPECT_EQ(tail, ".");
    EXPECT_THROW((void) fs::ls("tmp_fs_slash/file.txt/"), Exception);
    EXPECT_THROW((void) fs::read("tmp_fs_slash/file.txt/"), Exception);
    EXPECT_THROW(fs::write("tmp_fs_slash/file.txt/", Blob::view("new")), Exception);
    EXPECT_THROW(fs::mkdirs("tmp_fs_slash/file.txt/"), Exception);
    EXPECT_FALSE(fs::remove("tmp_fs_slash/file.txt/"));
    EXPECT_THROW(FileInputStream("tmp_fs_slash/file.txt/"), Exception);
    EXPECT_THROW(FileOutputStream("tmp_fs_slash/file.txt/"), Exception);
    EXPECT_EQ(fs::read("tmp_fs_slash/file.txt").str(), "lol");

    EXPECT_TRUE(fs::exists("tmp_fs_slash/"));
    EXPECT_EQ(fs::stat("tmp_fs_slash/"), FileStat(FILE_DIRECTORY, -1));
    EXPECT_EQ(fs::walk("tmp_fs_slash/", &tail), "tmp_fs_slash/");
    EXPECT_EQ(tail, "");
    EXPECT_EQ(fs::ls("tmp_fs_slash/"), std::vector<DirectoryEntry>({{"file.txt", FILE_REGULAR}}));
    EXPECT_EQ(fs::absolute("tmp_fs_slash/").name(), ""); // The slash should stay.
    fs::mkdirs("tmp_fs_slash/a/");
    EXPECT_TRUE(fs::exists("tmp_fs_slash/a"));
    EXPECT_TRUE(fs::remove("tmp_fs_slash/a/"));
    EXPECT_FALSE(fs::exists("tmp_fs_slash/a"));
}

UNIT_TEST(Fs, Read) {
    // A file reads back as written, with its absolute path as the display path.
    ScopedTestFile file("tmp_fs_read.txt", "0123456789");
    Blob blob = fs::read("tmp_fs_read.txt");
    EXPECT_EQ(blob.str(), "0123456789");
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(blob.displayPath()).normalized(), (fs::cwd() / "tmp_fs_read.txt").normalized());
}

UNIT_TEST(Fs, ReadSubBlob) {
    // A part of a file's blob keeps the mapping alive after the blob itself is gone.
    ScopedTestFile file("tmp_fs_read_sub.txt", "0123456789");
    Blob blob = fs::read("tmp_fs_read_sub.txt");
    Blob tail = blob.subBlob(5, 5);
    blob = Blob();
    EXPECT_EQ(tail.str(), "56789");
}

UNIT_TEST(Fs, ReadEmptyFile) {
    // An empty file reads as an empty blob, with its absolute path as the display path.
    ScopedTestFile file("tmp_fs_read_empty.txt", "");
    Blob blob = fs::read("tmp_fs_read_empty.txt");
    EXPECT_TRUE(!blob);
    EXPECT_EQ(PathView(blob.displayPath()).normalized(), (fs::cwd() / "tmp_fs_read_empty.txt").normalized());
}

UNIT_TEST(Fs, ReadNonAscii) {
    // A file with a non-ASCII name reads through `fs::read`.
    Path path = Path("tmp_\xd0\xbb\xd0\xbe\xd0\xbb.txt");
    ScopedTestFile file(path, "lol");
    EXPECT_EQ(fs::read(path).str(), "lol");
}

UNIT_TEST(Fs, ReadErrors) {
    // Reading a missing file or a directory throws an `Exception` naming the action and the path.
    ScopedTestFolder dir("tmp_fs_errors");
    EXPECT_THAT([] { (void) fs::read("tmp_fs_errors/missing"); },
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("read"), testing::HasSubstr("'tmp_fs_errors/missing'"))));
    EXPECT_THAT([] { (void) fs::read("tmp_fs_errors"); },
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("read"), testing::HasSubstr("'tmp_fs_errors'"))));
}

UNIT_TEST(Fs, ReadDevNull) {
    // The null device should read as empty.
#ifdef _WINDOWS
    EXPECT_EQ(fs::read("NUL").size(), 0);
#else
    EXPECT_EQ(fs::read("/dev/null").size(), 0);
#endif
}

#ifndef _WINDOWS
UNIT_TEST(Fs, ReadPipe) {
    // A pipe should be read up to where the writer closed it.
    int fds[2] = {};
    ASSERT_EQ(pipe(fds), 0);
    ASSERT_EQ(write(fds[1], "hello", 5), 5);
    close(fds[1]);

    EXPECT_EQ(fs::read(Path("/dev/fd/" + std::to_string(fds[0]))).str(), "hello");
    close(fds[0]);
}
#endif

#ifdef __linux__
UNIT_TEST(Fs, ReadProcFile) {
    // A file in /proc should be read in full, though it reports a size of 0.
    Blob blob = fs::read("/proc/self/status");
    EXPECT_TRUE(blob.str().starts_with("Name:"));
    EXPECT_TRUE(blob.str().contains("\nnonvoluntary_ctxt_switches:")); // Close to the end of the file.
}

UNIT_TEST(Fs, ReadOver4GiB) {
    // A file over 4 GiB should be read in full, or not at all in a 32-bit build, where it can't fit into memory.
    constexpr int64_t gib = 1024 * 1024 * 1024;
    Path path = Path("tmp_fs_read_over_4gib.txt");
    ScopedTestFile file(path, "");
    std::filesystem::resize_file(path.native(), 5 * gib); // Sparse on Linux, so this is quick and takes no disk space.

    if constexpr (sizeof(size_t) == 4) {
        EXPECT_THROW_MESSAGE((void) fs::read(path), "too large");
    } else {
        EXPECT_EQ(fs::read(path).size(), 5 * gib); // Quick too, the file is only mapped, and none of it gets loaded.
    }
}
#endif

UNIT_TEST(Fs, WriteCreatesDirectories) {
    // Writing a file into directories that don't exist yet creates them.
    ScopedTestFolder dir("tmp_fs_write_dirs");
    fs::write("tmp_fs_write_dirs/a/b/c.txt", Blob::view("lol"));
    EXPECT_EQ(fs::read("tmp_fs_write_dirs/a/b/c.txt").str(), "lol");
}

UNIT_TEST(Fs, WriteErrors) {
    // A write that fails at opening the file or at writing it throws an `Exception` naming the action and the path.
    ScopedTestFolder dir("tmp_fs_errors");
    EXPECT_THAT([] { fs::write("tmp_fs_errors", Blob::view("lol")); },
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("write"), testing::HasSubstr("'tmp_fs_errors'"))));
#ifdef __linux__
    EXPECT_THAT([] { fs::write("/dev/full", Blob::view("lol")); }, // `/dev/full` opens, but every write to it fails.
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("write"), testing::HasSubstr("'/dev/full'"))));
#endif
}

UNIT_TEST(Fs, Rename) {
    // Renaming a file creates the missing directories, and replaces a file that's already there.
    ScopedTestFolder dir("tmp_fs_rename");
    fs::write("tmp_fs_rename/1.txt", Blob::view("new"));
    fs::rename("tmp_fs_rename/1.txt", "tmp_fs_rename/a/b.txt");
    EXPECT_FALSE(fs::exists("tmp_fs_rename/1.txt"));
    EXPECT_EQ(fs::read("tmp_fs_rename/a/b.txt").str(), "new");

    fs::write("tmp_fs_rename/2.txt", Blob::view("newer"));
    fs::rename("tmp_fs_rename/2.txt", "tmp_fs_rename/a/b.txt");
    EXPECT_FALSE(fs::exists("tmp_fs_rename/2.txt"));
    EXPECT_EQ(fs::read("tmp_fs_rename/a/b.txt").str(), "newer");
}

UNIT_TEST(Fs, RenameErrors) {
    // A rename that fails names the path that it failed for, and both files stay as they were.
    ScopedTestFolder dir("tmp_fs_rename_errors");
    fs::write("tmp_fs_rename_errors/1.txt", Blob::view("new"));
    fs::write("tmp_fs_rename_errors/2.txt", Blob::view("old"));
    fs::mkdirs("tmp_fs_rename_errors/dir");

    EXPECT_THROW_MESSAGE(fs::rename("tmp_fs_rename_errors/3.txt", "tmp_fs_rename_errors/2.txt"), "'tmp_fs_rename_errors/3.txt'"); // Missing file.
    EXPECT_THROW_MESSAGE(fs::rename("tmp_fs_rename_errors/dir", "tmp_fs_rename_errors/dir2"), "'tmp_fs_rename_errors/dir'"); // Directory.
    EXPECT_THROW_MESSAGE(fs::rename("tmp_fs_rename_errors/1.txt", "tmp_fs_rename_errors/dir"), "'tmp_fs_rename_errors/1.txt'"); // Into the place of a directory.

    std::filesystem::permissions("tmp_fs_rename_errors/2.txt", std::filesystem::perms::owner_write, std::filesystem::perm_options::remove);
    EXPECT_THROW_MESSAGE(fs::rename("tmp_fs_rename_errors/1.txt", "tmp_fs_rename_errors/2.txt"), "'tmp_fs_rename_errors/2.txt'"); // Write-protected.
    std::filesystem::permissions("tmp_fs_rename_errors/2.txt", std::filesystem::perms::owner_write, std::filesystem::perm_options::add); // Windows can't remove the folder otherwise.

    EXPECT_EQ(fs::read("tmp_fs_rename_errors/1.txt").str(), "new");
    EXPECT_EQ(fs::read("tmp_fs_rename_errors/2.txt").str(), "old");
}

UNIT_TEST(Fs, Tmp) {
    // The temp directory exists.
    EXPECT_EQ(fs::stat(fs::tmp()).type, FILE_DIRECTORY);
}
