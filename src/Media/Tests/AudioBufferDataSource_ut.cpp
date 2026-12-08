#include <array>
#include <bit>
#include <cstdint>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"
#include "Media/Tests/ImaAdpcmWav.h"

#include "Library/Binary/BinarySerialization.h"
#include "Library/Image/Png.h"

#include "Utility/Streams/BlobOutputStream.h"

static constexpr size_t decodedMonoMp3FrameSize = 1152 * 2; // 16-bit samples.
static constexpr size_t decodedStereoMp3FrameSize = 1152 * 2 * 2;
static constexpr size_t decodedAdpcmBlockSize = imaAdpcmSamplesPerBlock * 2;

// Channel mode bits in the last byte of an mp3 frame header.
static constexpr uint8_t mp3Stereo = 0x00;
static constexpr uint8_t mp3Mono = 0xC0;

static void writeId3TagWithCoverArt(OutputStream *stream) {
    // ID3v2.3 tag holding one APIC frame with a 1x1 PNG.
    Blob picture = png::encode(RgbaImage::solid(Color(), 1, 1));
    std::string_view pictureHeader("\0image/png\0\x03\0", 13); // Text encoding, MIME type, front cover, empty description.
    uint32_t pictureSize = pictureHeader.size() + picture.size();
    uint32_t tagSize = 10 + pictureSize; // The APIC frame with its 10-byte header.

    stream->write(std::string_view("ID3\x03\x00\x00", 6)); // Version 2.3, no flags.
    for (int shift : {21, 14, 7, 0})
        serialize(uint8_t((tagSize >> shift) & 0x7F), stream);
    stream->write("APIC");
    serialize(std::byteswap(pictureSize), stream);
    serialize(uint16_t(0), stream); // Frame flags.
    stream->write(pictureHeader);
    stream->write(picture);
}

static std::array<uint8_t, 417> silentMp3Frame(uint8_t channelMode) {
    // MPEG-1 Layer III at 128 kbps and 44100 Hz, 1152 samples. The side info and main data of silence are all zeros.
    return {0xFF, 0xFB, 0x90, channelMode};
}

static void writeSilentMp3(OutputStream *stream, int frames, int brokenFrame = -1) {
    for (int i = 0; i < frames; i++) {
        std::array<uint8_t, 417> frame = silentMp3Frame(mp3Mono);
        if (i == brokenFrame) {
            // Sets the first granule's big_values to 511, the most a valid frame has is 288.
            frame[7] = 0x03;
            frame[8] = 0xFE;
        }
        serialize(frame, stream);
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
    Blob result;
    BlobOutputStream stream(&result);
    for (int i = 0; i < frames; i++)
        serialize(silentMp3Frame(i == monoFrame ? mp3Mono : mp3Stereo), &stream);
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
    EXPECT_EQ(decodedSize(silentMp3(20)), 20 * decodedMonoMp3FrameSize);
    EXPECT_EQ(decodedSize(silentMp3WithCoverArt(20)), 20 * decodedMonoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, BrokenMp3Frame) {
    // A broken mp3 frame should be skipped, and the frames after it should still play.
    EXPECT_EQ(decodedSize(silentMp3(20, 10)), 19 * decodedMonoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, BrokenAdpcmBlock) {
    // A broken ADPCM block that doesn't start its packet should not leak, and the blocks after it should still play.
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(32)), 32 * decodedAdpcmBlockSize);
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(32, 15)), 31 * decodedAdpcmBlockSize); // FFmpeg reads a power of two blocks per packet, so block 15 ends one.
}

UNIT_TEST(AudioBufferDataSource, ChannelCountChange) {
    // A mono frame in a stereo mp3 should be skipped, and the stereo frames around it should still play.
    EXPECT_EQ(decodedSize(silentStereoMp3(20)), 20 * decodedStereoMp3FrameSize);
    EXPECT_EQ(decodedSize(silentStereoMp3(20, 10)), 19 * decodedStereoMp3FrameSize);
}
