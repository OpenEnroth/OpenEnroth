#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Pcx.h"

UNIT_TEST(Pcx, DecodeSize) {
    // decodeSize() reads the same size from the header that decode() produces.
    for (Sizei size : {Sizei(1, 1), Sizei(3, 2), Sizei(17, 64), Sizei(630, 10)}) { // 630 is ten full runs of 63 bytes, the best compression that PCX allows.
        Blob data = pcx::encode(RgbaImage::solid(Color(10, 20, 30), size));
        EXPECT_EQ(pcx::decodeSize(data), size);
        EXPECT_EQ(pcx::decode(data).size(), size);
    }
}
