#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/System/Fs.h"

static_assert(std::is_nothrow_move_constructible_v<Blob>);
static_assert(std::is_nothrow_move_assignable_v<Blob>);

UNIT_TEST(Blob, FromFile) {
    Path fileName = Path("abcdefghijklmnopqrstuvwxyz.tmp");
    std::string fileContents = "abcd";

    ScopedTestFileSlot tmp(fileName);

    Blob blob;
    EXPECT_THROW(blob = Blob::fromFile(fileName), std::runtime_error);

    FileOutputStream output(fileName);
    output.write(fileContents);
    output.close();

    blob = Blob::fromFile(fileName);
    EXPECT_EQ(blob.str(), fileContents);
}

UNIT_TEST(Blob, FromEmptyFile) {
    Path fileName = Path("1.txt");
    ScopedTestFile tmp(fileName, "");

    Blob blob = Blob::fromFile(fileName); // Shouldn't throw.
    EXPECT_EQ(blob.size(), 0);
    EXPECT_TRUE(!blob);
}

UNIT_TEST(Blob, FromFileNonAscii) {
    // Non-ASCII file names have to open through both Blob and FileInputStream.
    Path fileName = Path("\xd0\xbb\xd0\xbe\xd0\xbb.tmp");
    ScopedTestFile tmp(fileName, "lol");

    EXPECT_EQ(Blob::fromFile(fileName).str(), "lol");
    EXPECT_EQ(FileInputStream(fileName).readAll(), "lol");
}

UNIT_TEST(Blob, SharedFromFile) {
    Path fileName = Path("abcdefghijklmnopqrstuvwxyz1.tmp");
    std::string fileContents = "0123456789";

    ScopedTestFile tmp(fileName, fileContents);

    Blob blob = Blob::fromFile(fileName);
    EXPECT_EQ(blob.str(), fileContents);

    Blob subBlob = blob.subBlob(5, 5);
    EXPECT_EQ(subBlob.str(), "56789");

    blob = Blob(); // Release original blob.
    EXPECT_EQ(subBlob.str(), "56789");
}

UNIT_TEST(Blob, DisplayPathCopyShare) {
    Blob blob = Blob::fromString("123").withDisplayPath("1.bin");

    EXPECT_EQ(blob.displayPath(), "1.bin");
    EXPECT_EQ(Blob::copy(blob).displayPath(), "1.bin");
    EXPECT_EQ(Blob::share(blob).displayPath(), "1.bin");
}

UNIT_TEST(Blob, DisplayPathFromFile) {
    Path fileName = Path("1.bin");
    ScopedTestFile tmp(fileName, "123");

    std::string displayPath = Blob::fromFile(fileName).displayPath();
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(displayPath).normalized(), (fs::cwd() / fileName).normalized());
}

UNIT_TEST(Blob, DisplayPathFromEmptyFile) {
    Path fileName = Path("1.txt");
    ScopedTestFile tmp(fileName, "");

    std::string displayPath = Blob::fromFile(fileName).displayPath();
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(displayPath).normalized(), (fs::cwd() / fileName).normalized());
}

UNIT_TEST(Blob, DisplayPathFromStream) {
    Path fileName = Path("1.bin");
    ScopedTestFile tmp(fileName, "123");

    FileInputStream in(fileName);
    std::string displayPath = Blob::read(&in, 2).displayPath();
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(displayPath).normalized(), (fs::cwd() / fileName).normalized());
}

UNIT_TEST(Blob, ExceptionMessages) {
    Path fileName = Path("lknjdfgsbiuherqbhvdfnjkkvsdhjkweqguy.txt");

    EXPECT_FALSE(fs::exists(fileName));
    EXPECT_THROW_MESSAGE((void) Blob::fromFile(fileName), fileName.str());
}

UNIT_TEST(Blob, MoveAssignmentFreesOldData) {
    // Move-assigning over a blob should free its old data right away, not hand it to the moved-from blob.
    std::string data = "hello";
    std::shared_ptr<void> state = std::make_shared<int>(0);
    std::weak_ptr<void> watch = state;
    Blob blob = Blob::custom(data.data(), data.size(), std::move(state));
    Blob other = Blob::fromString("world");
    ASSERT_FALSE(watch.expired());

    blob = std::move(other);
    EXPECT_TRUE(watch.expired());
    EXPECT_EQ(blob.str(), "world");
}
