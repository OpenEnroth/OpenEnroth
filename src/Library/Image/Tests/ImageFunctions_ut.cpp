#include "Testing/Unit/UnitTest.h"

#include "Library/Image/ImageFunctions.h"

UNIT_TEST(ImageFunctions, BlurredThumbnailSolid) {
    // A solid image should stay solid and opaque, shrunk by the factor with the remainder left out.
    RgbaImage thumbnail = blurredThumbnail(RgbaImage::solid(Color(10, 200, 30, 0), 18, 9), 4);
    EXPECT_EQ(thumbnail, RgbaImage::solid(Color(10, 200, 30), 4, 2));
}

UNIT_TEST(ImageFunctions, BlurredThumbnailSpreads) {
    // A bright pixel in the middle of a black image should spread evenly to its neighbors.
    RgbaImage image = RgbaImage::solid(Color(0, 0, 0), 9, 9);
    image[4][4] = Color(255, 255, 255);
    RgbaImage thumbnail = blurredThumbnail(image, 1);
    EXPECT_GT(thumbnail[4][4].r, thumbnail[4][3].r);
    EXPECT_GT(thumbnail[4][3].r, 0);
    EXPECT_EQ(thumbnail[4][3], thumbnail[4][5]);
    EXPECT_EQ(thumbnail[4][3], thumbnail[3][4]);
    EXPECT_EQ(thumbnail[0][0], Color(0, 0, 0));
}

UNIT_TEST(ImageFunctions, BlurredThumbnailTooSmall) {
    // An image smaller than the factor should give an empty thumbnail.
    EXPECT_FALSE(blurredThumbnail(RgbaImage::solid(Color(1, 2, 3), 3, 8), 4));
}
