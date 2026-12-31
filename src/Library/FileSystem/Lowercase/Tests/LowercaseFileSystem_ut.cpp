#include <vector>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/FileSystem/Lowercase/LowercaseFileSystem.h"
#include "Library/FileSystem/Memory/MemoryFileSystem.h"
#include "Library/FileSystem/Native/NativeFileSystem.h"

UNIT_TEST(LowercaseFileSystem, Empty) {
    MemoryFileSystem fs0("");
    LowercaseFileSystem fs(&fs0);

    EXPECT_TRUE(fs.ls("").empty());
    EXPECT_TRUE(fs.exists(""));
    EXPECT_EQ(fs.stat(""), FileStat(FILE_DIRECTORY, -1));
}

UNIT_TEST(LowercaseFileSystem, ExistsStatUppercase) {
    MemoryFileSystem fs0("");
    fs0.write("A.bin", Blob());

    LowercaseFileSystem fs(&fs0);
    EXPECT_FALSE(fs.exists("A.bin"));
    EXPECT_EQ(fs.stat("A.bin"), FileStat());
}

UNIT_TEST(LowercaseFileSystem, KeepEmptyFolders) {
    ScopedTestFolder tmp("tmp_dir");

    NativeFileSystem fs0("tmp_dir");
    fs0.write("a/b/c.bin", Blob());
    fs0.write("a/c/b.bin", Blob());

    // Check that LowercaseFileSystem keeps empty folders in this case.
    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.remove("a/b/c.bin"));
    EXPECT_TRUE(fs.remove("a/c/b.bin"));
    EXPECT_TRUE(fs0.exists("a/b"));
    EXPECT_TRUE(fs0.exists("a/c"));
    EXPECT_TRUE(fs.exists("a/b"));
    EXPECT_TRUE(fs.exists("a/c"));

    // Same check, just for a new LowercaseFileSystem for which we didn't call remove.
    LowercaseFileSystem fss(&fs0);
    EXPECT_TRUE(fss.exists("a/b"));
    EXPECT_TRUE(fss.exists("a/c"));
}

UNIT_TEST(LowercaseFileSystem, DropEmptyFolders) {
    MemoryFileSystem fs0("");
    fs0.write("a/b/c.bin", Blob());
    fs0.write("a/c/b.bin", Blob());

    // Check that LowercaseFileSystem drops empty folders in this case.
    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.remove("a/b/c.bin"));
    EXPECT_TRUE(fs.remove("a/c/b.bin"));
    EXPECT_FALSE(fs0.exists("a/b"));
    EXPECT_FALSE(fs0.exists("a/c"));
    EXPECT_FALSE(fs0.exists("a"));
    EXPECT_FALSE(fs.exists("a/b"));
    EXPECT_FALSE(fs.exists("a/c"));
    EXPECT_FALSE(fs.exists("a"));
}

UNIT_TEST(LowercaseFileSystem, Conflict) {
    MemoryFileSystem fs0("");
    fs0.write("A.bin", Blob());
    fs0.write("a.bin", Blob());

    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.exists("a.bin"));
    EXPECT_EQ(fs.stat("a.bin"), FileStat(FILE_REGULAR, -1));
    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({{"a.bin", FILE_REGULAR}}));

    EXPECT_ANY_THROW((void) fs.read("a.bin"));
    EXPECT_ANY_THROW(fs.write("a.bin", Blob()));
    EXPECT_ANY_THROW((void) fs.openForReading("a.bin"));
    EXPECT_ANY_THROW((void) fs.openForWriting("a.bin"));
    EXPECT_ANY_THROW((void) fs.remove("a.bin"));

    EXPECT_TRUE(fs0.exists("A.bin"));
    EXPECT_TRUE(fs0.exists("a.bin"));
}

UNIT_TEST(LowercaseFileSystem, ConflictFolders) {
    MemoryFileSystem fs0("");
    fs0.write("a/1", Blob());
    fs0.write("A/1", Blob());

    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.exists("a"));
    EXPECT_EQ(fs.stat("a"), FileStat(FILE_REGULAR, -1));
    EXPECT_FALSE(fs.exists("a/1"));
    EXPECT_EQ(fs.stat("a/1"), FileStat());
    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({{"a", FILE_REGULAR}}));
}

UNIT_TEST(LowercaseFileSystem, Lowercase) {
    MemoryFileSystem fs0("");
    fs0.write("A.bin", Blob::fromString("123"));
    fs0.write("a/B/C/1.bin", Blob::fromString("321"));
    fs0.write("a/C/C/1.bin", Blob::fromString("111"));

    LowercaseFileSystem fs(&fs0);
    EXPECT_EQ(fs.read("a.bin").str(), "123");
    EXPECT_EQ(fs.read("a/b/c/1.bin").str(), "321");
    EXPECT_EQ(fs.read("a/c/c/1.bin").str(), "111");
}

UNIT_TEST(LowercaseFileSystem, Shenanigans) {
    MemoryFileSystem fs0("");
    fs0.write("A/A/A.bin", Blob::fromString("123"));

    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.exists("a/a/a.bin"));

    fs0.clear();
    EXPECT_EQ(fs.stat("a/a/a.bin"), FileStat()); // stat() should call base->stat().
    EXPECT_EQ(fs.ls("a/a"), std::vector<DirectoryEntry>({{"a.bin", FILE_REGULAR}}));

    // Check that we don't blow up in spectacular ways. Throwing is OK.
    EXPECT_ANY_THROW((void) fs.read("a/a/a.bin"));
    EXPECT_ANY_THROW((void) fs.openForReading("a/a/a.bin"));
}

UNIT_TEST(LowercaseFileSystem, Write) {
    MemoryFileSystem fs0("");
    fs0.write("B/B.bin", Blob::fromString("B"));

    LowercaseFileSystem fs(&fs0);
    fs.write("a/a.bin", Blob::fromString("a"));
    fs.write("b/b.bin", Blob::fromString("bbb"));

    EXPECT_TRUE(fs.exists("a/a.bin"));
    EXPECT_TRUE(fs.exists("b/b.bin"));
    EXPECT_EQ(fs.ls("a"), std::vector<DirectoryEntry>({{"a.bin", FILE_REGULAR}}));
    EXPECT_EQ(fs.ls("b"), std::vector<DirectoryEntry>({{"b.bin", FILE_REGULAR}}));

    EXPECT_EQ(fs0.read("a/a.bin").str(), "a");
    EXPECT_EQ(fs0.read("B/B.bin").str(), "bbb");
}

UNIT_TEST(LowercaseFileSystem, PruneRemove) {
    MemoryFileSystem fs0("");
    fs0.write("a/a", Blob());

    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.remove("a/a"));

    EXPECT_FALSE(fs.exists("a"));
    EXPECT_TRUE(fs.ls("").empty());
    EXPECT_FALSE(fs0.exists("a")); // Because memory fs doesn't support empty dirs either.
}

UNIT_TEST(LowercaseFileSystem, WriteUppercase) {
    MemoryFileSystem fs0("");
    LowercaseFileSystem fs(&fs0);

    EXPECT_ANY_THROW(fs.write("A", Blob()));
    EXPECT_ANY_THROW((void) fs.openForWriting("A"));
}

UNIT_TEST(LowercaseFileSystem, RemoveRepeatedly) {
    MemoryFileSystem fs0("");
    fs0.write("A", Blob::fromString("A"));

    LowercaseFileSystem fs(&fs0);
    EXPECT_TRUE(fs.remove("a"));
    EXPECT_FALSE(fs.remove("a"));
    EXPECT_FALSE(fs.remove("a"));

    EXPECT_FALSE(fs.exists("a"));
    EXPECT_TRUE(fs.ls("").empty());
    EXPECT_FALSE(fs0.exists("A"));
    EXPECT_TRUE(fs0.ls("").empty());
}

UNIT_TEST(LowercaseFileSystem, DisplayPath) {
    MemoryFileSystem fs0("ram");
    fs0.write("A/A", Blob::fromString("A"));

    LowercaseFileSystem fs(&fs0);

    Blob blob = fs.read("a/a");
    EXPECT_EQ(blob.displayPath(), "ram://A/A");
    blob = {};

    std::unique_ptr<InputStream> input = fs.openForReading("a/a");
    EXPECT_EQ(input->displayPath(), "ram://A/A");
    input->close();

    std::unique_ptr<OutputStream> output = fs.openForWriting("a/a");
    EXPECT_EQ(output->displayPath(), "ram://A/A");
    output->close();

    EXPECT_EQ(fs.displayPath("a/b/c"), "ram://A/b/c");
    EXPECT_EQ(fs.displayPath(""), "ram://");
}

UNIT_TEST(LowercaseFileSystem, RemoveDeep) {
    MemoryFileSystem fs0("ram");
    fs0.write("A/B/0", Blob::fromString("0"));
    fs0.write("A/B/1", Blob::fromString("1"));

    LowercaseFileSystem fs(&fs0);

    EXPECT_TRUE(fs.remove("a/b/0"));
    EXPECT_FALSE(fs.exists("a/b/0"));
    EXPECT_FALSE(fs0.exists("A/B/0"));
    EXPECT_TRUE(fs.exists("a/b/1"));
    EXPECT_TRUE(fs0.exists("A/B/1"));
    EXPECT_EQ(fs.ls("a/b"), std::vector<DirectoryEntry>({{"1", FILE_REGULAR}}));
    EXPECT_EQ(fs0.ls("A/B"), std::vector<DirectoryEntry>({{"1", FILE_REGULAR}}));
}

UNIT_TEST(LowercaseFileSystem, Rename) {
    // Renaming should update the cache for both paths, and keep the case of a file that's replaced.
    MemoryFileSystem fs0("");
    fs0.write("A/1", Blob::fromString("one"));
    fs0.write("A/2", Blob::fromString("two"));
    fs0.write("B/B", Blob::fromString("bbb"));

    LowercaseFileSystem fs(&fs0);
    fs.rename("a/1", "a/3"); // The folder isn't empty after this, so it stays in the cache.
    EXPECT_FALSE(fs.exists("a/1"));
    EXPECT_EQ(fs.read("a/3").str(), "one");

    fs.rename("a/3", "b/b");
    EXPECT_EQ(fs.read("b/b").str(), "one");
    EXPECT_EQ(fs0.read("B/B").str(), "one");

    fs.rename("a/2", "c/d"); // The last file in the folder.
    EXPECT_FALSE(fs.exists("a"));
    EXPECT_EQ(fs.read("c/d").str(), "two");

    EXPECT_ANY_THROW(fs.rename("c/d", "C/E")); // Not a lowercase path.
    EXPECT_EQ(fs.read("c/d").str(), "two");
}

UNIT_TEST(LowercaseFileSystem, DirectoryRemovedFromBase) {
    // Calls under a directory removed from the base after its parent was listed should treat the directory as empty.
    MemoryFileSystem base("ram");
    LowercaseFileSystem fs(&base);
    auto removeAfterListing = [&] {
        base.write("A/b", Blob::fromString("b"));
        fs.refresh();
        EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({{"a", FILE_DIRECTORY}}));
        base.remove("A");
    };

    removeAfterListing();
    EXPECT_FALSE(fs.exists("a/b"));
    removeAfterListing();
    EXPECT_EQ(fs.stat("a/b"), FileStat());
    removeAfterListing();
    EXPECT_EQ(fs.displayPath("a/b"), "ram://A/b");
    removeAfterListing();
    EXPECT_THAT([&] { (void) fs.read("a/b"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("'ram://A/b'")));
    removeAfterListing();
    EXPECT_TRUE(fs.ls("a").empty());
}
