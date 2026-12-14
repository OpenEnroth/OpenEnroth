#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Image.h"

UNIT_TEST(Image, MoveAssignToConst) {
    // Move-assigning an image into an image of const pixels should hand over its pixels without copying them.
    RgbaImage image = RgbaImage::solid(Color(1, 2, 3, 4), 2, 3);
    const Color *pixels = image.pixels().data();

    Image<const Color> constImage;
    constImage = std::move(image);
    EXPECT_EQ(constImage.size(), Sizei(2, 3));
    EXPECT_EQ(constImage.pixels().data(), pixels);
    EXPECT_EQ(constImage[Pointi(1, 2)], Color(1, 2, 3, 4));
}
