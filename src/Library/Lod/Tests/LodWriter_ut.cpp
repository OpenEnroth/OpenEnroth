#include <string>
#include <vector>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Lod/LodReader.h"
#include "Library/Lod/LodWriter.h"

#include "Utility/Streams/BlobOutputStream.h"

UNIT_TEST(LodWriter, TestWrite) {
    LodInfo info;
    info.version = LOD_VERSION_MM7;
    info.description = "Some LOD";
    info.rootName = "data";

    std::string file1 = "123";
    std::string file2 = "a";
    std::string file3 = "";
    std::string file4 = std::string(1'000'000, '0');

    Blob lod;
    BlobOutputStream stream(&lod, "some.lod");

    LodWriter writer(&stream, info);
    writer.write("1", Blob::view(file1));
    writer.write("2", Blob::view(file2));
    writer.write("3", Blob::view(file3));
    writer.write("4", Blob::view(file4));
    writer.close();
    stream.close();

    LodReader reader(std::move(lod));
    EXPECT_EQ(reader.ls(), (std::vector<std::string>{"1", "2", "3", "4"}));
    EXPECT_EQ(reader.info().rootName, info.rootName);
    EXPECT_EQ(reader.info().description, info.description);
    EXPECT_EQ(reader.info().version, info.version);
    EXPECT_TRUE(reader.exists("1"));
    EXPECT_TRUE(reader.exists("2"));
    EXPECT_TRUE(reader.exists("3"));
    EXPECT_TRUE(reader.exists("4"));
    EXPECT_EQ(reader.read("1").str(), file1);
    EXPECT_EQ(reader.read("2").str(), file2);
    EXPECT_EQ(reader.read("3").str(), file3);
    EXPECT_EQ(reader.read("4").str(), file4);
}

UNIT_TEST(LodWriter, Mm8LongNames) {
    // MM8 LOD entry names should keep all their characters, not just the first 16. EnglishD.lod has 23 groups of
    // names that match in their first 16 characters.
    LodInfo info;
    info.version = LOD_VERSION_MM8;
    info.rootName = "language";

    Blob lod;
    BlobOutputStream stream(&lod, "englishd.lod");

    LodWriter writer(&stream, info);
    writer.write("bedraggled peasant death.wav", Blob::fromString("death"));
    writer.write("bedraggled peasant wince.wav", Blob::fromString("wince"));
    writer.close();
    stream.close();

    LodReader reader(std::move(lod));
    EXPECT_EQ(reader.ls(), (std::vector<std::string>{"bedraggled peasant death.wav", "bedraggled peasant wince.wav"}));
    EXPECT_EQ(reader.read("bedraggled peasant death.wav").str(), "death");
    EXPECT_EQ(reader.read("bedraggled peasant wince.wav").str(), "wince");
}
