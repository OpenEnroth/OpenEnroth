#include <array>
#include <bit>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"

#include "Library/Binary/BinarySerialization.h"
#include "Library/Image/Png.h"

#include "Utility/Streams/BlobOutputStream.h"

#include "Mp3TestData.h"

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

static Blob silentStereoMp3(int frames, int monoFrame = -1) {
    Blob result;
    BlobOutputStream stream(&result);
    for (int i = 0; i < frames; i++)
        serialize(silentMp3Frame(i == monoFrame ? mp3Mono : mp3Stereo), &stream);
    stream.close();
    return result;
}

static PcmData decode(Blob data) {
    return decodeAudio(CreateAudioBufferDataSource(std::move(data)).get());
}

UNIT_TEST(AudioBufferDataSource, Mp3WithCoverArt) {
    // An mp3 with a cover picture should play like the same mp3 without one.
    EXPECT_EQ(decode(silentMp3(20)).samples(), 20 * mp3FrameSamples);
    EXPECT_EQ(decode(Blob::concat(id3TagWithCoverArt(), silentMp3(20))).samples(), 20 * mp3FrameSamples);
}

UNIT_TEST(AudioBufferDataSource, BrokenMp3Frame) {
    // A broken mp3 frame should be skipped, and the frames after it should still play.
    EXPECT_EQ(decode(silentMp3(20, 10)).samples(), 19 * mp3FrameSamples);
}

UNIT_TEST(AudioBufferDataSource, ChannelCountChange) {
    // A mono frame in a stereo mp3 should be skipped, and the stereo frames around it should still play.
    for (int monoFrame : {-1, 10}) {
        SCOPED_TRACE(monoFrame);
        PcmData pcm = decode(silentStereoMp3(20, monoFrame));
        EXPECT_EQ(pcm.channels(), PCM_STEREO);
        EXPECT_EQ(pcm.frequency(), 44100);
        EXPECT_EQ(pcm.samples(), (monoFrame == -1 ? 20 : 19) * mp3FrameSamples);
    }
}

UNIT_TEST(AudioBufferDataSource, Unopenable) {
    // A sound FFmpeg can't open should decode to nothing.
    EXPECT_FALSE(decode(Blob::fromString("not a sound")));
}

UNIT_TEST(AudioBufferDataSource, NoAudio) {
    // A sound that opens but has no frame that decodes should decode to nothing.
    Blob mp3 = Blob::concat(silentMp3(1, 0), silentMp3(1, 0)); // FFmpeg's mp3 demuxer won't open without a second frame to sync on.
    ASSERT_TRUE(CreateAudioBufferDataSource(Blob::share(mp3))->Open());
    EXPECT_FALSE(decode(std::move(mp3)));
}
