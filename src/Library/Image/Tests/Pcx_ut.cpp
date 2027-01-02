#include <cstdint>
#include <cstring>
#include <string>
#include <tuple>

#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Pcx.h"

UNIT_TEST(Pcx, DecodeSize) {
    // decodeSize() reads the same size from the header that decode() produces.
    for (Sizei size : {Sizei(1, 1), Sizei(3, 2), Sizei(17, 64), Sizei(630, 10)}) { // The last one compresses as well as PCX can.
        Blob data = pcx::encode(RgbaImage::solid(Color(10, 20, 30), size));
        EXPECT_EQ(pcx::decodeSize(data), size);
        EXPECT_EQ(pcx::decode(data).size(), size);
    }
}

UNIT_TEST(Pcx, BrokenHeader) {
    // Decoding an image with broken sizes in its header should throw.
    for (auto [compression, ymin, ymax, bytesPerRow] : {std::tuple(1, 0, 9, -1),            // Negative bytes per row.
                                                        std::tuple(1, 9, 0, 20),            // Negative height.
                                                        std::tuple(0, 0, -1, 20),           // Zero height.
                                                        std::tuple(1, -32768, 32767, 20)}) { // More rows than there's data for.
        std::string data(pcx::encode(RgbaImage::solid(Color(10, 20, 30), Sizei(20, 10))).str());
        auto writeField = [&](size_t offset, int16_t value) { std::memcpy(data.data() + offset, &value, sizeof(value)); };
        data[2] = compression;
        writeField(6, ymin);
        writeField(10, ymax);
        writeField(66, bytesPerRow);
        EXPECT_THROW_MESSAGE((void) pcx::decode(Blob::fromString(data)), "PCX header corrupted");
    }
}
