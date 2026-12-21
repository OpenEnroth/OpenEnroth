#include <vector>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Embedded/EmbeddedFileSystem.h"
#include "Library/FileSystem/Interface/FileSystemException.h"

CMRC_DECLARE(testrc);

UNIT_TEST(EmbeddedFileSystem, StatExists) {
    EmbeddedFileSystem fs(cmrc::testrc::get_filesystem(), "testrc");

    EXPECT_TRUE(fs.exists("Tests"));
    EXPECT_EQ(fs.stat("Tests"), FileStat(FILE_DIRECTORY, -1));

    EXPECT_TRUE(fs.exists("Tests/EmbeddedFileSystem_ut.cpp"));
    EXPECT_EQ(fs.stat("Tests/EmbeddedFileSystem_ut.cpp").type, FILE_REGULAR);

    EXPECT_FALSE(fs.exists("DoesntExist"));
    EXPECT_EQ(fs.stat("DoesntExist"), FileStat(FILE_INVALID, 0));
}

UNIT_TEST(EmbeddedFileSystem, Ls) {
    EmbeddedFileSystem fs(cmrc::testrc::get_filesystem(), "testrc");

    EXPECT_EQ(fs.ls(""), std::vector<DirectoryEntry>({{"Tests", FILE_DIRECTORY}}));
    EXPECT_EQ(fs.ls("Tests"), std::vector<DirectoryEntry>({{"EmbeddedFileSystem_ut.cpp", FILE_REGULAR}}));

    EXPECT_THAT([&] { (void) fs.ls("DoesntExist"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
    EXPECT_THAT([&] { (void) fs.ls("Tests/EmbeddedFileSystem_ut.cpp"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("is not a directory")));
}

UNIT_TEST(EmbeddedFileSystem, Read) {
    EmbeddedFileSystem fs(cmrc::testrc::get_filesystem(), "testrc");

    const char *needle = "123456789012345678901234567890";

    Blob data = fs.read("Tests/EmbeddedFileSystem_ut.cpp");
    EXPECT_CONTAINS(data.str(), needle);

    std::unique_ptr<InputStream> input = fs.openForReading("Tests/EmbeddedFileSystem_ut.cpp");
    EXPECT_CONTAINS(input->readAll(), needle);

    EXPECT_THAT([&] { (void) fs.read("DoesntExist"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
    EXPECT_THAT([&] { (void) fs.openForReading("DoesntExist"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("doesn't exist")));
    EXPECT_THAT([&] { (void) fs.read("Tests"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("is a directory")));
    EXPECT_THAT([&] { (void) fs.openForReading("Tests"); }, testing::ThrowsMessage<FileSystemException>(testing::HasSubstr("is a directory")));
}

UNIT_TEST(EmbeddedFileSystem, DisplayPath) {
    EmbeddedFileSystem fs(cmrc::testrc::get_filesystem(), "testrc");

    Blob data = fs.read("Tests/EmbeddedFileSystem_ut.cpp");
    EXPECT_EQ(data.displayPath(), "testrc://Tests/EmbeddedFileSystem_ut.cpp");

    std::unique_ptr<InputStream> input = fs.openForReading("Tests/EmbeddedFileSystem_ut.cpp");
    EXPECT_EQ(input->displayPath(), "testrc://Tests/EmbeddedFileSystem_ut.cpp");
}
