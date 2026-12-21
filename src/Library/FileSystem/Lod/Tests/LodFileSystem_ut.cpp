#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/FileSystem/Lod/LodFileSystem.h"
#include "Library/Lod/LodWriter.h"

#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Exception.h"

static Blob makeLodBlob(std::initializer_list<std::pair<std::string, std::string>> entries) {
    LodInfo info;
    info.version = LOD_VERSION_MM7;
    info.rootName = "icons";

    Blob lod;
    BlobOutputStream stream(&lod, "test.lod");
    LodWriter writer(&stream, info);
    for (const auto &[name, contents] : entries)
        writer.write(name, Blob::fromString(contents));
    writer.close();
    stream.close();
    return lod;
}

UNIT_TEST(LodFileSystem, Ls) {
    // The archive's entries should be listed as files in the root directory, and listing an entry or a missing path
    // should throw.
    LodFileSystem fs(makeLodBlob({{"a.fnt", "first"}, {"b.fnt", "second"}}));
    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({DirectoryEntry("a.fnt", FILE_REGULAR), DirectoryEntry("b.fnt", FILE_REGULAR)}));
    EXPECT_THAT([&] { (void) fs.ls("a.fnt"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("is not a directory")));
    EXPECT_THAT([&] { (void) fs.ls("c.fnt"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
}

UNIT_TEST(LodFileSystem, StatExists) {
    // An entry should exist and stat as a file of unknown size, and a missing one shouldn't.
    LodFileSystem fs(makeLodBlob({{"a.fnt", "first"}}));
    EXPECT_TRUE(fs.exists("a.fnt"));
    EXPECT_EQ(fs.stat("a.fnt"), FileStat(FILE_REGULAR, -1));
    EXPECT_FALSE(fs.exists("c.fnt"));
    EXPECT_EQ(fs.stat("c.fnt"), FileStat());
}

UNIT_TEST(LodFileSystem, Read) {
    // An entry should read as stored, and reading a missing one should throw.
    LodFileSystem fs(makeLodBlob({{"a.fnt", "first"}, {"b.fnt", "second"}}));
    EXPECT_EQ(fs.read("b.fnt").str(), "second");
    EXPECT_EQ(fs.openForReading("b.fnt")->readAll(), "second");
    EXPECT_THAT([&] { (void) fs.read("c.fnt"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
}

UNIT_TEST(LodFileSystem, DisplayPath) {
    // An entry's display path should be the one its blob carries, the archive's path and the entry's name.
    LodFileSystem fs(makeLodBlob({{"a.fnt", "first"}}));
    EXPECT_EQ(fs.displayPath("a.fnt"), "test.lod/a.fnt");
    EXPECT_EQ(fs.read("a.fnt").displayPath(), "test.lod/a.fnt");
}

UNIT_TEST(LodFileSystem, BadNames) {
    // Entries whose names aren't file names should still be listed, but no path should read them.
    LodFileSystem fs(makeLodBlob({{"..", "dots"}, {"a/b", "slash"}, {"a\\b", "backslash"}, {"c.fnt", "good"}}));
    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({DirectoryEntry("..", FILE_REGULAR), DirectoryEntry("a/b", FILE_REGULAR),
                                                      DirectoryEntry("a\\b", FILE_REGULAR), DirectoryEntry("c.fnt", FILE_REGULAR)}));
    EXPECT_FALSE(fs.exists("a/b"));
    EXPECT_FALSE(fs.exists("a"));
    EXPECT_THAT([&] { (void) fs.read("a/b"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
    EXPECT_THAT([&] { (void) fs.read("a\\b"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
    EXPECT_THAT([&] { (void) fs.read(".."); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("is a directory")));
}

UNIT_TEST(LodFileSystem, IsFileName) {
    // Only a name that `read` reads back as itself should be a file name.
    EXPECT_TRUE(LodFileSystem::isFileName("c.fnt"));
    for (std::string_view name : {"", ".", "..", "a/b", "a\\b", "x\\", "../x"})
        EXPECT_FALSE(LodFileSystem::isFileName(name)) << name;
}

UNIT_TEST(LodFileSystem, ReadMaybeThroughArchive) {
    // `readMaybeThroughArchive` should read a plain file as it is, and an entry when the path goes on into an archive.
    ScopedTestFolder dir("tmp_lodfs");
    Blob lod = makeLodBlob({{"a.fnt", "first"}});
    ScopedTestFile file("tmp_lodfs/test.lod", lod.str());
    EXPECT_EQ(LodFileSystem::readMaybeThroughArchive("tmp_lodfs/test.lod").str(), lod.str());
    EXPECT_EQ(LodFileSystem::readMaybeThroughArchive("tmp_lodfs/test.lod/a.fnt").str(), "first");
}

UNIT_TEST(LodFileSystem, ReadMaybeThroughArchiveErrors) {
    // `readMaybeThroughArchive` should throw naming the path for a missing entry, a directory or a missing archive.
    ScopedTestFolder dir("tmp_lodfs");
    ScopedTestFile file("tmp_lodfs/test.lod", makeLodBlob({{"a.fnt", "first"}}).str());
    EXPECT_THAT([] { (void) LodFileSystem::readMaybeThroughArchive("tmp_lodfs/test.lod/b.fnt"); }, // The message names the archive by its absolute path.
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("test.lod/b.fnt'"), testing::HasSubstr("doesn't exist"))));
    EXPECT_THAT([] { (void) LodFileSystem::readMaybeThroughArchive("tmp_lodfs"); },
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("'tmp_lodfs'"), testing::HasSubstr("is not a file"))));
    EXPECT_THAT([] { (void) LodFileSystem::readMaybeThroughArchive("tmp_lodfs/missing.lod/a.fnt"); },
                testing::ThrowsMessage<Exception>(testing::AllOf(testing::HasSubstr("'tmp_lodfs/missing.lod/a.fnt'"), testing::HasSubstr("doesn't exist"))));
}

UNIT_TEST(LodFileSystem, NotAnArchive) {
    // Data that isn't a LOD, VID or SND archive should be rejected.
    EXPECT_THAT([] { LodFileSystem fs(Blob::fromString("garbage")); }, testing::ThrowsMessage<Exception>(testing::HasSubstr("is not a LOD, VID or SND archive")));
}
