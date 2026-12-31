#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/FileSystem/Memory/MemoryFileSystem.h"
#include "Library/FileSystem/Sub/SubFileSystem.h"

static void expectNotAccessible(const std::function<void()> &call, std::string_view path) {
    EXPECT_THAT(call, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("not accessible"))) << path;
}

UNIT_TEST(FileSystem, PublicApiNormalizes) {
    // The PathView overloads normalize their path, so the spellings in each loop name one file.
    MemoryFileSystem fs("ram");
    fs.write("foo/bar", Blob::fromString("lol"));

    for (std::string_view path : {"foo/bar", "foo//bar//", "foo\\bar", "./foo/./bar", "foo/../foo/bar", "a/../foo/bar", "../foo/bar"}) {
        EXPECT_TRUE(fs.exists(path)) << path;
        EXPECT_EQ(fs.stat(path), FileStat(FILE_REGULAR, 3)) << path;
        EXPECT_EQ(fs.read(path).str(), "lol") << path;
        EXPECT_EQ(fs.openForReading(path)->readAll(), "lol") << path;
        EXPECT_EQ(fs.displayPath(path), fs.displayPath("foo/bar")) << path;
    }

    for (std::string_view path : {"w/x", "w\\x", "./w/./x", "w/../w/x"}) {
        fs.write(path, Blob::fromString(std::string(path)));
        EXPECT_EQ(fs.read("w/x").str(), path) << path;
        fs.openForWriting(path)->write("kek");
        EXPECT_EQ(fs.read("w/x").str(), "kek") << path;
        EXPECT_TRUE(fs.remove(path)) << path;
        EXPECT_FALSE(fs.exists("w/x")) << path;
    }

    std::vector<DirectoryEntry> entries;
    fs.ls("./foo/.", &entries);
    EXPECT_EQ(entries, std::vector<DirectoryEntry>({{"bar", FILE_REGULAR}}));
    EXPECT_EQ(fs.ls("foo/../foo/"), entries);
}

UNIT_TEST(FileSystem, InaccessiblePathsAreRefused) {
    // Every method but displayPath refuses a path with a root, or on Windows one with a segment starting with a drive.
    MemoryFileSystem fs("ram");
    fs.write("foo", Blob::fromString("lol"));

    std::vector<std::string_view> paths = {"/", "/foo"};
#ifdef _WINDOWS
    for (std::string_view path : {"C:/foo", "a/c:foo"})
        paths.push_back(path);
#endif

    for (std::string_view path : paths) {
        EXPECT_FALSE(fs.exists(path)) << path;
        EXPECT_EQ(fs.stat(path), FileStat()) << path;
        expectNotAccessible([&] { (void) fs.read(path); }, path);
        expectNotAccessible([&] { fs.write(path, Blob()); }, path);
        expectNotAccessible([&] { fs.rename(path, "bar"); }, path);
        expectNotAccessible([&] { fs.rename("foo", path); }, path);
        expectNotAccessible([&] { (void) fs.ls(path); }, path);
        expectNotAccessible([&] { (void) fs.remove(path); }, path);
        expectNotAccessible([&] { (void) fs.openForReading(path); }, path);
        expectNotAccessible([&] { (void) fs.openForWriting(path); }, path);
        EXPECT_EQ(fs.displayPath(path), path);
    }
}

UNIT_TEST(FileSystem, ErrorAboutRootNamesRoot) {
    // An error about the root names it the way displayPath does.
    MemoryFileSystem fs("ram");
    SubFileSystem sub("a", &fs);

    EXPECT_THAT([&] { (void) sub.read(""); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr(sub.displayPath(""))));
}

UNIT_TEST(FileSystem, DisplayPathOfInaccessiblePath) {
    // An inaccessible path displays as itself in normal form.
    MemoryFileSystem fs("ram");
    SubFileSystem sub("a", &fs);

    EXPECT_EQ(sub.displayPath("/x"), "/x");
    EXPECT_EQ(sub.displayPath("/a/../x"), "/x");
}

UNIT_TEST(FileSystem, ErrorAboutInaccessiblePathNamesRoot) {
    // An error about an inaccessible path shows the path itself and the file system it isn't accessible in.
    MemoryFileSystem fs("ram");
    SubFileSystem sub("a", &fs);

    EXPECT_THAT([&] { (void) sub.read("/x"); }, testing::ThrowsMessage<FileSystemException>(testing::AllOf(testing::HasSubstr("'/x'"), testing::HasSubstr("'ram://a'"))));
}
