#pragma once

#include <array>
#include <cstdint>

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

constexpr int imaAdpcmBlockSize = 256;
constexpr int imaAdpcmSamplesPerBlock = 505;

struct ImaAdpcmWavFormat {
    uint16_t formatTag = 0x11; // WAVE_FORMAT_IMA_ADPCM.
    uint16_t channels = 1;
    uint32_t sampleRate = 22050;
    uint32_t bytesPerSecond = 22050 * imaAdpcmBlockSize / imaAdpcmSamplesPerBlock;
    uint16_t blockSize = imaAdpcmBlockSize;
    uint16_t bitsPerSample = 4;
    uint16_t extraSize = 2;
    uint16_t samplesPerBlock = imaAdpcmSamplesPerBlock;
};
static_assert(sizeof(ImaAdpcmWavFormat) == 20);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ImaAdpcmWavFormat)

inline Blob silentImaAdpcmWav(int blocks, int brokenBlock = -1) {
    // Mono IMA ADPCM WAV of silent blocks.
    ImaAdpcmWavFormat format;
    uint32_t dataSize = blocks * imaAdpcmBlockSize;

    Blob result;
    BlobOutputStream stream(&result);
    stream.write("RIFF");
    serialize(uint32_t(4 + 8 + sizeof(format) + 8 + dataSize), &stream);
    stream.write("WAVEfmt ");
    serialize(uint32_t(sizeof(format)), &stream);
    serialize(format, &stream);
    stream.write("data");
    serialize(dataSize, &stream);
    for (int i = 0; i < blocks; i++) {
        std::array<uint8_t, imaAdpcmBlockSize> block = {};
        if (i == brokenBlock)
            block[2] = 200; // Step index, the most a valid block has is 88.
        serialize(block, &stream);
    }
    stream.close();
    return result;
}
