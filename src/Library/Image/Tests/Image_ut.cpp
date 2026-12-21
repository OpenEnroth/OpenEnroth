#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Image.h"

UNIT_TEST(Image, MovedFrom) {
    // A moved-from image should be empty with a size of 0, and the image it moved into should hold its pixels.
    auto make = [] { return RgbaImage::solid(Color(1, 2, 3), 2, 3); };

    RgbaImage image = make();
    RgbaImage constructed = std::move(image);
    EXPECT_EQ(image, RgbaImage()); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(constructed, make());

    RgbaImage assigned;
    assigned = std::move(constructed);
    EXPECT_EQ(constructed, RgbaImage()); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(assigned, make());
}
