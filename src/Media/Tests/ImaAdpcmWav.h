#pragma once

#include <array>
#include <cstdint>

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

constexpr int imaAdpcmBlockSize = 256;
constexpr int imaAdpcmSamplesPerBlock = 505;

inline Blob silentImaAdpcmWav(int blocks, int brokenBlock = -1) {
    // Mono 22050 Hz IMA ADPCM WAV of silent blocks.
    uint32_t dataSize = blocks * imaAdpcmBlockSize;

    Blob result;
    BlobOutputStream stream(&result);
    stream.write("RIFF");
    serialize(uint32_t(4 + 8 + 20 + 8 + dataSize), &stream);
    stream.write("WAVEfmt ");
    serialize(uint32_t(20), &stream);
    // Format tag, channels, sample rate, bytes per second, block size, bits per sample, extra size, samples per block.
    serialize(uint16_t(0x11), &stream);
    serialize(uint16_t(1), &stream);
    serialize(uint32_t(22050), &stream);
    serialize(uint32_t(22050 * imaAdpcmBlockSize / imaAdpcmSamplesPerBlock), &stream);
    serialize(uint16_t(imaAdpcmBlockSize), &stream);
    serialize(uint16_t(4), &stream);
    serialize(uint16_t(2), &stream);
    serialize(uint16_t(imaAdpcmSamplesPerBlock), &stream);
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
