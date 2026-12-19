#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Lod/LodFileSystem.h"
#include "Library/Lod/LodWriter.h"

#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Exception.h"

static Blob testLod(std::initializer_list<std::pair<std::string, std::string>> entries) {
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

UNIT_TEST(LodFileSystem, Entries) {
    // The archive's entries should show up as files in the root directory, read as stored.
    LodFileSystem fs(testLod({{"a.fnt", "first"}, {"b.fnt", "second"}}));

    std::vector<DirectoryEntry> entries = fs.ls("");
    ASSERT_EQ(entries.size(), 2);
    EXPECT_EQ(entries[0], DirectoryEntry("a.fnt", FILE_REGULAR));
    EXPECT_EQ(entries[1], DirectoryEntry("b.fnt", FILE_REGULAR));

    EXPECT_EQ(fs.read("b.fnt").str(), "second");
    EXPECT_EQ(fs.stat("a.fnt"), FileStat(FILE_REGULAR, 5));
    EXPECT_EQ(fs.stat(""), FileStat(FILE_DIRECTORY, 0));
    EXPECT_FALSE(fs.exists("c.fnt"));
    EXPECT_FALSE(fs.exists("a.fnt/b.fnt"));
    EXPECT_ANY_THROW((void) fs.read("c.fnt"));
}

UNIT_TEST(LodFileSystem, BadNames) {
    // Entries whose names aren't file names should be left out, since paths can't name them.
    LodFileSystem fs(testLod({{"..", "dots"}, {"a/b", "slash"}, {"a\\b", "backslash"}, {"c.fnt", "good"}}));
    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({DirectoryEntry("c.fnt", FILE_REGULAR)}));
    EXPECT_FALSE(fs.exists("a/b"));
    EXPECT_FALSE(fs.exists("a"));
}

UNIT_TEST(LodFileSystem, NotAnArchive) {
    // Data that isn't a LOD, VID or SND archive should be rejected.
    EXPECT_THROW(LodFileSystem(Blob::fromString("garbage")), Exception);
}
