#pragma once

#include <array>
#include <cstdint>

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

inline constexpr int mp3FrameSamples = 1152;

// Channel mode bits in the last byte of an mp3 frame header.
inline constexpr uint8_t mp3Stereo = 0x00;
inline constexpr uint8_t mp3Mono = 0xC0;

inline std::array<uint8_t, 417> silentMp3Frame(uint8_t channelMode) {
    // MPEG-1 Layer III at 128 kbps and 44100 Hz, 1152 samples. The side info and main data of silence are all zeros.
    return {0xFF, 0xFB, 0x90, channelMode};
}

inline Blob silentMp3(int frames, int brokenFrame = -1) {
    Blob result;
    BlobOutputStream stream(&result);
    for (int i = 0; i < frames; i++) {
        std::array<uint8_t, 417> frame = silentMp3Frame(mp3Mono);
        if (i == brokenFrame) {
            // Sets the first granule's big_values to 511, the most a valid frame has is 288.
            frame[7] = 0x03;
            frame[8] = 0xFE;
        }
        serialize(frame, &stream);
    }
    stream.close();
    return result;
}
