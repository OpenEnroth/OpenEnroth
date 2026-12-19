#include <algorithm>
#include <string>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/System/Fs.h"

UNIT_TEST(Fs, ExistsStat) {
    // Files and missing paths.
    ScopedTestFile tmp("tmp_fs_test.txt", "lol");

    EXPECT_TRUE(fs::exists("tmp_fs_test.txt"));
    EXPECT_EQ(fs::stat("tmp_fs_test.txt"), FileStat(FILE_REGULAR, 3));

    EXPECT_FALSE(fs::exists("tmp_fs_doesnt_exist"));
    EXPECT_EQ(fs::stat("tmp_fs_doesnt_exist"), FileStat());
}

UNIT_TEST(Fs, Walk) {
    // walk stops at the first segment that doesn't exist, and a file in the middle of the path ends the prefix.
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
    EXPECT_EQ(fs::walk("tmp_fs_walk/a/", &tail), "tmp_fs_walk/a");
    EXPECT_EQ(tail, "");
    EXPECT_EQ(fs::walk("tmp_fs_walk/a/b.lod/", &tail), "tmp_fs_walk/a/b.lod");
    EXPECT_EQ(tail, "");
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

UNIT_TEST(Fs, LsRemoveMkdirs) {
    // A directory tree gets created, listed and removed.
    ScopedTestFolder dir("tmp_fs_dir");

    fs::mkdirs("tmp_fs_dir/a/b");
    EXPECT_TRUE(fs::exists("tmp_fs_dir/a/b"));
    EXPECT_EQ(fs::stat("tmp_fs_dir/a/b"), FileStat(FILE_DIRECTORY, 0));
    fs::mkdirs("tmp_fs_dir/a/b"); // Already exists.

    ScopedTestFile tmp("tmp_fs_dir/1.txt", "");
    std::vector<DirectoryEntry> entries = fs::ls("tmp_fs_dir");
    std::ranges::sort(entries);
    EXPECT_EQ(entries, std::vector<DirectoryEntry>({{"1.txt", FILE_REGULAR}, {"a", FILE_DIRECTORY}}));

    EXPECT_TRUE(fs::remove("tmp_fs_dir"));
    EXPECT_FALSE(fs::remove("tmp_fs_dir"));
    EXPECT_FALSE(fs::exists("tmp_fs_dir"));
}

UNIT_TEST(Fs, LsNonAscii) {
    // Non-ASCII names have to come back from ls unchanged.
    std::string name = "\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB.txt"; // "файл.txt" in UTF-8.
    ScopedTestFolder dir("tmp_fs_non_ascii");
    ScopedTestFile tmp(Path("tmp_fs_non_ascii") / name, "");

    EXPECT_EQ(fs::ls("tmp_fs_non_ascii"), std::vector<DirectoryEntry>({{name, FILE_REGULAR}}));
}

UNIT_TEST(Fs, LsNotADirectory) {
    // ls throws for a path that isn't a directory.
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

UNIT_TEST(Fs, Canonical) {
    // Two spellings of an existing directory should resolve to the same path, and a missing one should fail.
    ScopedTestFolder dir("tmp_fs_canonical");
    fs::mkdirs("tmp_fs_canonical/a");
    EXPECT_EQ(fs::canonical("tmp_fs_canonical/a/../a"), fs::canonical(fs::absolute("tmp_fs_canonical/a")));
    EXPECT_THROW((void) fs::canonical("tmp_fs_canonical/missing"), Exception);
}

UNIT_TEST(Fs, EmptyPath) {
    // An empty path is invalid, and behaves as a path that doesn't exist and can't be created.
    EXPECT_FALSE(fs::exists(""));
    EXPECT_EQ(fs::stat(""), FileStat());
    EXPECT_THROW((void) fs::ls(""), Exception);
    EXPECT_FALSE(fs::remove(""));
    EXPECT_THROW(fs::mkdirs(""), Exception);
    EXPECT_THROW((void) fs::absolute(""), Exception);
    EXPECT_THROW((void) fs::canonical(""), Exception);
    EXPECT_THROW((void) fs::read(""), Exception);
    EXPECT_THROW(fs::write("", Blob::fromString("lol")), Exception);
}

UNIT_TEST(Fs, ReadErrors) {
    // A missing file and a directory should fail to read with an `Exception`, like the other `fs` functions.
    ScopedTestFolder dir("tmp_fs_read_errors");
    EXPECT_THROW((void) fs::read("tmp_fs_read_errors/missing"), Exception);
    EXPECT_THROW((void) fs::read("tmp_fs_read_errors"), Exception);
}

UNIT_TEST(Fs, WriteOwnMapping) {
    // Writing a file from a mapping of itself should keep its contents, or fail without touching them.
    ScopedTestFile file("tmp_fs_own_mapping.txt", "lol");
    Blob data = fs::read("tmp_fs_own_mapping.txt");
    try {
        fs::write("tmp_fs_own_mapping.txt", data);
    } catch (const Exception &) {} // Windows won't open a file for writing while a mapping of it is open.
    data = Blob();
    EXPECT_EQ(fs::read("tmp_fs_own_mapping.txt").str(), "lol");
}

UNIT_TEST(Fs, Tmp) {
    // The temp directory exists.
    EXPECT_EQ(fs::stat(fs::tmp()).type, FILE_DIRECTORY);
}
