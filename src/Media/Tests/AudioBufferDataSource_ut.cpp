#include <array>
#include <bit>
#include <cstdint>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"
#include "Media/Tests/ImaAdpcmWav.h"

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Streams/BlobOutputStream.h"

// Decoded sizes, the output is 16-bit.
constexpr size_t monoMp3FrameSize = 1152 * 2;
constexpr size_t stereoMp3FrameSize = 1152 * 2 * 2;
constexpr size_t adpcmBlockSize = 505 * 2;

static void writeId3TagWithCoverArt(OutputStream *stream) {
    // ID3v2.3 tag holding one APIC frame with a 1x1 PNG.
    static const std::array<uint8_t, 67> png = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41,
        0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49,
        0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    std::string_view pictureHeader("\0image/png\0\x03\0", 13); // Text encoding, MIME type, front cover, empty description.
    uint32_t pictureSize = pictureHeader.size() + png.size();
    uint32_t tagSize = 10 + pictureSize; // The APIC frame with its 10-byte header.

    stream->write(std::string_view("ID3\x03\x00\x00", 6)); // Version 2.3, no flags.
    for (int shift : {21, 14, 7, 0})
        serialize(uint8_t((tagSize >> shift) & 0x7F), stream);
    stream->write("APIC");
    serialize(std::byteswap(pictureSize), stream);
    serialize(uint16_t(0), stream); // Frame flags.
    stream->write(pictureHeader);
    stream->write(png.data(), png.size());
}

static void writeSilentMp3(OutputStream *stream, int frames, int brokenFrame = -1) {
    // MPEG-1 Layer III, 44100 Hz mono at 128 kbps, 417 bytes and 1152 samples per frame.
    for (int i = 0; i < frames; i++) {
        std::array<uint8_t, 417> frame = {0xFF, 0xFB, 0x90, 0xC0};
        if (i == brokenFrame) {
            // Sets the first granule's big_values to 511, the most a valid frame has is 288.
            frame[7] = 0x03;
            frame[8] = 0xFE;
        }
        stream->write(frame.data(), frame.size());
    }
}

static Blob silentMp3(int frames, int brokenFrame = -1) {
    Blob result;
    BlobOutputStream stream(&result);
    writeSilentMp3(&stream, frames, brokenFrame);
    stream.close();
    return result;
}

static Blob silentStereoMp3(int frames, int monoFrame = -1) {
    // The silent side info is all zeros either way, so stereo frames differ from mono ones only in the channel mode.
    Blob result;
    BlobOutputStream stream(&result);
    for (int i = 0; i < frames; i++) {
        std::array<uint8_t, 417> frame = {0xFF, 0xFB, 0x90, static_cast<uint8_t>(i == monoFrame ? 0xC0 : 0x00)};
        stream.write(frame.data(), frame.size());
    }
    stream.close();
    return result;
}

static Blob silentMp3WithCoverArt(int frames) {
    Blob result;
    BlobOutputStream stream(&result);
    writeId3TagWithCoverArt(&stream);
    writeSilentMp3(&stream, frames);
    stream.close();
    return result;
}

static size_t decodedSize(Blob data) {
    PAudioDataSource source = CreateAudioBufferDataSource(std::move(data));
    if (!source->Open())
        return 0;
    size_t result = 0;
    while (Blob buffer = source->GetNextBuffer())
        result += buffer.size();
    return result;
}

UNIT_TEST(AudioBufferDataSource, Mp3WithCoverArt) {
    // An mp3 with a cover picture should play like the same mp3 without one.
    EXPECT_EQ(decodedSize(silentMp3(20)), 20 * monoMp3FrameSize);
    EXPECT_EQ(decodedSize(silentMp3WithCoverArt(20)), 20 * monoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, BrokenMp3Frame) {
    // A broken mp3 frame should be skipped, and the frames after it should still play.
    EXPECT_EQ(decodedSize(silentMp3(20, 10)), 19 * monoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, BrokenAdpcmBlock) {
    // A broken ADPCM block that doesn't start its packet should not leak, and the blocks before it should play.
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(48)), 48 * adpcmBlockSize);
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(48, 47)), 47 * adpcmBlockSize); // FFmpeg reads several blocks per packet.
}

UNIT_TEST(AudioBufferDataSource, ChannelCountChange) {
    // A mono frame in a stereo mp3 should be skipped, and the stereo frames around it should still play.
    EXPECT_EQ(decodedSize(silentStereoMp3(20)), 20 * stereoMp3FrameSize);
    EXPECT_EQ(decodedSize(silentStereoMp3(20, 10)), 19 * stereoMp3FrameSize);
}
