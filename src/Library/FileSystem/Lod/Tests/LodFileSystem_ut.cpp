#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Lod/LodFileSystem.h"
#include "Library/Lod/LodWriter.h"

#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Exception.h"

static Blob testLod() {
    LodInfo info;
    info.version = LOD_VERSION_MM7;
    info.rootName = "icons";

    Blob lod;
    BlobOutputStream stream(&lod, "test.lod");
    LodWriter writer(&stream, info);
    writer.write("a.fnt", Blob::fromString("first"));
    writer.write("b.fnt", Blob::fromString("second"));
    writer.close();
    stream.close();
    return lod;
}

UNIT_TEST(LodFileSystem, Entries) {
    // The archive's entries should show up as files in the root directory, read as stored.
    LodFileSystem fs(testLod());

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

UNIT_TEST(LodFileSystem, NotAnArchive) {
    // Data that isn't a LOD, VID or SND archive should be rejected.
    EXPECT_THROW(LodFileSystem(Blob::fromString("garbage")), Exception);
}
