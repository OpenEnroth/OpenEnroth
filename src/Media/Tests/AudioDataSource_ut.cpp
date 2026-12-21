#include <array>
#include <bit>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"
#include "Media/Audio/ContextAudioDataSource.h"
#include "Media/Audio/ContextAudioSample.h"
#include "Media/Audio/OpenALAudioDataSource.h"

#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Binary/BinarySerialization.h"
#include "Library/Image/Png.h"

#include "Utility/Streams/BlobOutputStream.h"

static constexpr size_t decodedMonoMp3FrameSize = 1152 * 2; // 16-bit samples.
static constexpr size_t decodedStereoMp3FrameSize = 1152 * 2 * 2;

// Channel mode bits in the last byte of an mp3 frame header.
static constexpr uint8_t mp3Stereo = 0x00;
static constexpr uint8_t mp3Mono = 0xC0;

static Blob id3TagWithCoverArt() {
    // ID3v2.3 tag holding one APIC frame with a 1x1 PNG.
    Blob picture = png::encode(RgbaImage::solid(Color(), 1, 1));
    std::string_view pictureHeader("\0image/png\0\x03\0", 13); // Text encoding, MIME type, front cover, empty description.
    uint32_t pictureSize = pictureHeader.size() + picture.size();
    uint32_t tagSize = 10 + pictureSize; // The APIC frame with its 10-byte header.

    Blob result;
    BlobOutputStream stream(&result);
    stream.write(std::string_view("ID3\x03\x00\x00", 6)); // Version 2.3, no flags.
    for (int shift : {21, 14, 7, 0})
        serialize(uint8_t((tagSize >> shift) & 0x7F), &stream);
    stream.write("APIC");
    serialize(std::byteswap(pictureSize), &stream);
    serialize(uint16_t(0), &stream); // Frame flags.
    stream.write(pictureHeader);
    stream.write(picture);
    stream.close();
    return result;
}

static std::array<uint8_t, 417> silentMp3Frame(uint8_t channelMode) {
    // MPEG-1 Layer III at 128 kbps and 44100 Hz, 1152 samples. The side info and main data of silence are all zeros.
    return {0xFF, 0xFB, 0x90, channelMode};
}

static Blob silentMp3(int frames, int brokenFrame = -1) {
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

static Blob silentStereoMp3(int frames, int monoFrame = -1) {
    Blob result;
    BlobOutputStream stream(&result);
    for (int i = 0; i < frames; i++)
        serialize(silentMp3Frame(i == monoFrame ? mp3Mono : mp3Stereo), &stream);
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
    EXPECT_EQ(decodedSize(Blob::concat(id3TagWithCoverArt(), silentMp3(20))), 20 * decodedMonoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, BrokenMp3Frame) {
    // A broken mp3 frame should be skipped, and the frames after it should still play.
    EXPECT_EQ(decodedSize(silentMp3(20, 10)), 19 * decodedMonoMp3FrameSize);
}

UNIT_TEST(AudioBufferDataSource, ChannelCountChange) {
    // A mono frame in a stereo mp3 should be skipped, and the stereo frames around it should still play.
    EXPECT_EQ(decodedSize(silentStereoMp3(20)), 20 * decodedStereoMp3FrameSize);
    EXPECT_EQ(decodedSize(silentStereoMp3(20, 10)), 19 * decodedStereoMp3FrameSize);
}

UNIT_TEST(OpenALAudioDataSource, Unopenable) {
    // A sound effect FFmpeg can't open should fail to open.
    EXPECT_FALSE(PlatformDataSourceInitialize(CreateAudioBufferDataSource(Blob::fromString("not a sound")))->Open());
}

UNIT_TEST(OpenALAudioDataSource, NoAudio) {
    // A sound effect that decodes to no audio should fail to open.
    Blob mp3 = Blob::concat(silentMp3(1, 0), silentMp3(1, 0)); // FFmpeg's mp3 demuxer won't open without a second frame to sync on.
    ASSERT_TRUE(CreateAudioBufferDataSource(Blob::share(mp3))->Open());
    EXPECT_FALSE(PlatformDataSourceInitialize(CreateAudioBufferDataSource(std::move(mp3)))->Open());
}

UNIT_TEST(ContextAudioDataSource, Unopenable) {
    // A sound effect FFmpeg can't open should fail to open.
    NullAudioContext context([] { return 0; });
    EXPECT_FALSE(ContextAudioDataSource(&context, CreateAudioBufferDataSource(Blob::fromString("not a sound"))).Open());
}

UNIT_TEST(ContextAudioDataSource, NoAudio) {
    // A sound effect that decodes to no audio should fail to open.
    NullAudioContext context([] { return 0; });
    Blob mp3 = Blob::concat(silentMp3(1, 0), silentMp3(1, 0)); // FFmpeg's mp3 demuxer won't open without a second frame to sync on.
    ASSERT_TRUE(CreateAudioBufferDataSource(Blob::share(mp3))->Open());
    EXPECT_FALSE(ContextAudioDataSource(&context, CreateAudioBufferDataSource(std::move(mp3))).Open());
}

UNIT_TEST(ContextAudioDataSource, DecodedLength) {
    // A sound effect should play for as long as the audio that decodes, without the frame the decoder drops.
    int64_t clockMs = 0;
    NullAudioContext context([&] { return clockMs; });
    ContextAudioSample sample(&context);
    ASSERT_TRUE(sample.Open(std::make_shared<ContextAudioDataSource>(&context, CreateAudioBufferDataSource(silentMp3(20, 10)))));
    ASSERT_TRUE(sample.Play());

    clockMs = 496; // 19 frames of 1152 samples at 44100 Hz take 496.3 ms.
    EXPECT_FALSE(sample.IsStopped());
    clockMs = 497;
    EXPECT_TRUE(sample.IsStopped());
}
