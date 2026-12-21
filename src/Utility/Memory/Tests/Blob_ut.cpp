#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/System/Fs.h"

static_assert(std::is_nothrow_move_constructible_v<Blob>);
static_assert(std::is_nothrow_move_assignable_v<Blob>);

UNIT_TEST(Blob, DisplayPathCopyShare) {
    Blob blob = Blob::fromString("123").withDisplayPath("1.bin");

    EXPECT_EQ(blob.displayPath(), "1.bin");
    EXPECT_EQ(Blob::copy(blob).displayPath(), "1.bin");
    EXPECT_EQ(Blob::share(blob).displayPath(), "1.bin");
}

UNIT_TEST(Blob, DisplayPathFromStream) {
    Path fileName = Path("1.bin");
    ScopedTestFile tmp(fileName, "123");

    FileInputStream in(fileName);
    std::string displayPath = Blob::read(&in, 2).displayPath();
    // On Windows the OS spells the cwd with backslashes, and joins add "/".
    EXPECT_EQ(PathView(displayPath).normalized(), (fs::cwd() / fileName).normalized());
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
