#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Image.h"

UNIT_TEST(Image, MoveConstructToConst) {
    // Constructing an image of const pixels from an image should take over its pixels without copying them.
    RgbaImage image = RgbaImage::solid(Color(1, 2, 3, 4), 2, 3);
    const Color *pixels = image.pixels().data();

    Image<const Color> constImage = std::move(image);
    EXPECT_EQ(constImage.size(), Sizei(2, 3));
    EXPECT_EQ(constImage.pixels().data(), pixels);
    EXPECT_EQ(constImage[Pointi(1, 2)], Color(1, 2, 3, 4));
    EXPECT_FALSE(image); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(image.size(), Sizei(0, 0)); // NOLINT(bugprone-use-after-move)
}

UNIT_TEST(Image, MoveAssignToConst) {
    // Move-assigning an image over an image of const pixels should replace its pixels and leave the source empty.
    Image<const Color> constImage = RgbaImage::solid(Color(1, 2, 3, 4), 2, 3);
    RgbaImage image = RgbaImage::solid(Color(5, 6, 7, 8), 1, 1);
    const Color *pixels = image.pixels().data();

    constImage = std::move(image);
    EXPECT_EQ(constImage.size(), Sizei(1, 1));
    EXPECT_EQ(constImage.pixels().data(), pixels);
    EXPECT_EQ(constImage[Pointi(0, 0)], Color(5, 6, 7, 8));
    EXPECT_FALSE(image); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(image.size(), Sizei(0, 0)); // NOLINT(bugprone-use-after-move)
}
