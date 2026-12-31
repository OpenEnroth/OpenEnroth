#include <filesystem>
#include <ranges>
#include <string>
#include <vector>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Native/NativeFileSystem.h"

#include "Utility/Streams/FileOutputStream.h"
#include "Utility/System/Fs.h"

UNIT_TEST(NativeFileSystem, LsRoot) {
    // Make sure passing empty paths works as intended.
    ScopedTestFile tmp("1.txt", "");

    NativeFileSystem fs1(fs::cwd());
    std::vector<DirectoryEntry> entries = fs1.ls("");
    EXPECT_TRUE(std::ranges::find(entries, "1.txt", &DirectoryEntry::name) != std::ranges::end(entries))
        << "size = " << entries.size() << ", [0] = " << (entries.empty() ? "<nothing>" : entries[0].name);

    NativeFileSystem fs2("this_dir_doesnt_exist"); // Non-existent dir.
    EXPECT_TRUE(fs2.ls("").empty());

    NativeFileSystem fs3("1.txt"); // Not-a-dir.
    EXPECT_TRUE(fs3.ls("").empty());
}

UNIT_TEST(NativeFileSystem, LsFile) {
    // Make sure ls() throws when called on a file.
    ScopedTestFile tmp("1.txt", "");

    NativeFileSystem fs(fs::cwd());
    EXPECT_THROW_MESSAGE((void) fs.ls("1.txt"), "is not a directory");
}

UNIT_TEST(NativeFileSystem, LsNonExistent) {
    // Make sure ls() throws when called on a folder that doesn't exist.
    NativeFileSystem fs(fs::cwd());
    EXPECT_THROW_MESSAGE((void) fs.ls("this_dir_doesnt_exist"), "doesn't exist");
}

UNIT_TEST(NativeFileSystem, ExistsRoot) {
    // Make sure exists("") works as intented.
    NativeFileSystem fs1(fs::cwd());
    EXPECT_TRUE(fs1.exists(""));

    NativeFileSystem fs2("this_dir_doesnt_exist");
    EXPECT_TRUE(fs2.exists(""));

    ScopedTestFile tmp("1.txt", "");
    NativeFileSystem fs3("1.txt");
    EXPECT_TRUE(fs3.exists(""));
}

UNIT_TEST(NativeFileSystem, StatRoot) {
    // Make sure stat("") works as intented.
    NativeFileSystem fs1(fs::cwd());
    EXPECT_EQ(fs1.stat("").type, FILE_DIRECTORY);

    NativeFileSystem fs2("this_dir_doesnt_exist"); // Non-existent dir.
    EXPECT_EQ(fs2.stat("").type, FILE_DIRECTORY);

    ScopedTestFile tmp("1.txt", "");
    NativeFileSystem fs3("1.txt"); // Not-a-dir.
    EXPECT_EQ(fs3.stat("").type, FILE_DIRECTORY);
}

UNIT_TEST(NativeFileSystem, ReadRootAsFile) {
    // Root is always assumed to be a dir, we can't read it as a file even if it IS a file.
    ScopedTestFile tmp("1.txt", "");

    NativeFileSystem fs("1.txt");
    EXPECT_ANY_THROW((void) fs.read(""));
}

UNIT_TEST(NativeFileSystem, WriteRootAsFile) {
    // Root is always assumed to be a dir, we can't write it as a file if it doesn't exist.
    NativeFileSystem fs("1.txt");
    EXPECT_ANY_THROW(fs.write("", Blob()));
}

UNIT_TEST(NativeFileSystem, WriteCreatesDirs) {
    // Writing creates the missing directories, the root included.
    ScopedTestFolder dir("tmp_dfs_dir");
    NativeFileSystem fs("tmp_dfs_dir/root");

    fs.write("1.txt", Blob::fromString("a"));
    fs.openForWriting("a/b/2.txt")->write("bc");
    EXPECT_EQ(fs.read("1.txt").str(), "a");
    EXPECT_EQ(fs.read("a/b/2.txt").str(), "bc");
}

#ifndef _WINDOWS
UNIT_TEST(NativeFileSystem, LsHidesBackslashNames) {
    // A backslash is an ordinary character in a POSIX file name, but a separator in a FileSystem path.
    ScopedTestFolder dir("tmp_dfs_backslash");
    ScopedTestFile tmp("tmp_dfs_backslash/a\\b.txt", "");

    NativeFileSystem fs("tmp_dfs_backslash");
    EXPECT_TRUE(fs.ls("").empty());
}
#endif

UNIT_TEST(NativeFileSystem, DisplayPathSymmetry) {
    ScopedTestFile tmp("1.txt", "");

    NativeFileSystem fs(fs::cwd());
    Blob blob = fs.read("1.txt");
    std::unique_ptr<InputStream> stream = fs.openForReading("1.txt");

    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(blob.displayPath()).normalized(), (fs::cwd() / "1.txt").normalized());
    EXPECT_EQ(blob.displayPath(), stream->displayPath());
}

UNIT_TEST(NativeFileSystem, DotDotStaysInside) {
    // ".." stops at the root, so "../1.txt" and "../2.txt" are read and written inside "a", not next to it.
    ScopedTestFolder tmp("tmp_dfs_dotdot");
    ScopedTestFolder tmp2("tmp_dfs_dotdot/a");
    ScopedTestFile tmp3("tmp_dfs_dotdot/1.txt", "outer");
    ScopedTestFile tmp4("tmp_dfs_dotdot/a/1.txt", "inner");

    NativeFileSystem fs("tmp_dfs_dotdot/a");

    EXPECT_EQ(fs.read("../1.txt").str(), "inner");

    fs.write("../2.txt", Blob::fromString("kek"));
    EXPECT_TRUE(fs::exists("tmp_dfs_dotdot/a/2.txt"));
    EXPECT_FALSE(fs::exists("tmp_dfs_dotdot/2.txt"));
}

UNIT_TEST(NativeFileSystem, DisplayPathOfRoot) {
    // The root displays as the root directory itself, with no trailing separator.
    NativeFileSystem fs(fs::cwd());

    EXPECT_EQ(fs.displayPath("") + "/1.txt", fs.displayPath("1.txt"));
}

UNIT_TEST(NativeFileSystem, Rename) {
    // Renaming a file should create the missing directories, and replace a file that's already there.
    ScopedTestFolder dir("tmp_native_rename");
    NativeFileSystem fs("tmp_native_rename");
    fs.write("1.txt", Blob::view("old"));
    fs.rename("1.txt", "a/b.txt");
    EXPECT_FALSE(fs.exists("1.txt"));
    EXPECT_EQ(fs.read("a/b.txt").str(), "old");

    fs.write("2.txt", Blob::view("new"));
    fs.rename("2.txt", "a/b.txt");
    EXPECT_FALSE(fs.exists("2.txt"));
    EXPECT_EQ(fs.read("a/b.txt").str(), "new");
}

UNIT_TEST(NativeFileSystem, RenameErrors) {
    // A rename that fails should leave everything as it was.
    ScopedTestFolder dir("tmp_native_rename_errors");
    NativeFileSystem fs("tmp_native_rename_errors");
    fs.write("1.txt", Blob::view("new"));
    fs.write("2.txt", Blob::view("old"));
    fs.write("dir/3.txt", Blob());

    EXPECT_ANY_THROW(fs.rename("4.txt", "new/4.txt")); // Missing file.
    EXPECT_FALSE(fs.exists("new"));
    EXPECT_ANY_THROW(fs.rename("dir", "dir2"));
    EXPECT_ANY_THROW(fs.rename("1.txt", "dir"));

    std::filesystem::permissions("tmp_native_rename_errors/2.txt", std::filesystem::perms::owner_write, std::filesystem::perm_options::remove);
    EXPECT_ANY_THROW(fs.rename("1.txt", "2.txt")); // Write-protected.
    std::filesystem::permissions("tmp_native_rename_errors/2.txt", std::filesystem::perms::owner_write, std::filesystem::perm_options::add); // Windows can't remove the folder otherwise.

    EXPECT_EQ(fs.read("1.txt").str(), "new");
    EXPECT_EQ(fs.read("2.txt").str(), "old");
    EXPECT_TRUE(fs.exists("dir/3.txt"));
}
