#include <cstdint>
#include <string>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"

static void appendLittleEndian(std::string *data, uint32_t value, int size) {
    for (int i = 0; i < size; i++)
        data->push_back(static_cast<char>(value >> (8 * i)));
}

static void appendBigEndian(std::string *data, uint32_t value, int size) {
    for (int i = size - 1; i >= 0; i--)
        data->push_back(static_cast<char>(value >> (8 * i)));
}

static std::string silentMp3(int frames, int brokenFrame = -1) {
    // MPEG-1 Layer III, 44100 Hz mono at 128 kbps, 417 bytes and 1152 samples per frame.
    std::string result;
    for (int i = 0; i < frames; i++) {
        std::string frame = std::string("\xFF\xFB\x90\xC0", 4) + std::string(413, '\0');
        if (i == brokenFrame) {
            frame[7] = '\x03'; // These two set the first granule's big_values to 511, the most a valid frame has is 288.
            frame[8] = '\xFE';
        }
        result += frame;
    }
    return result;
}

static std::string id3TagWithCoverArt() {
    // ID3v2.3 tag holding one APIC frame with a 1x1 PNG.
    static const unsigned char png[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41,
        0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49,
        0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    std::string picture = std::string("\0image/png\0\x03\0", 13) + std::string(reinterpret_cast<const char *>(png), sizeof(png));
    std::string frame = "APIC";
    appendBigEndian(&frame, picture.size(), 4);
    frame += std::string(2, '\0');
    frame += picture;

    std::string result = std::string("ID3\x03\x00\x00", 6);
    for (int shift : {21, 14, 7, 0})
        result.push_back(static_cast<char>((frame.size() >> shift) & 0x7F));
    return result + frame;
}

static std::string silentImaAdpcmWav(int blocks, int brokenBlock = -1) {
    // IMA ADPCM, 22050 Hz mono, 256-byte blocks of 505 samples each.
    std::string data;
    for (int i = 0; i < blocks; i++) {
        std::string block(256, '\0');
        if (i == brokenBlock)
            block[2] = static_cast<char>(200); // Step index, the most a valid block has is 88.
        data += block;
    }

    std::string format;
    appendLittleEndian(&format, 0x11, 2); // WAVE_FORMAT_IMA_ADPCM.
    appendLittleEndian(&format, 1, 2);
    appendLittleEndian(&format, 22050, 4);
    appendLittleEndian(&format, 22050 * 256 / 505, 4);
    appendLittleEndian(&format, 256, 2);
    appendLittleEndian(&format, 4, 2);
    appendLittleEndian(&format, 2, 2);
    appendLittleEndian(&format, 505, 2);

    std::string result = "RIFF";
    appendLittleEndian(&result, 4 + 8 + format.size() + 8 + data.size(), 4);
    result += "WAVEfmt ";
    appendLittleEndian(&result, format.size(), 4);
    result += format;
    result += "data";
    appendLittleEndian(&result, data.size(), 4);
    return result + data;
}

static size_t decodedSize(std::string data) {
    PAudioDataSource source = CreateAudioBufferDataSource(Blob::fromString(std::move(data)));
    if (!source->Open())
        return 0;
    size_t result = 0;
    while (Blob buffer = source->GetNextBuffer())
        result += buffer.size();
    return result;
}

UNIT_TEST(AudioBufferDataSource, Mp3WithCoverArt) {
    // An mp3 with a cover picture should play like the same mp3 without one.
    EXPECT_EQ(decodedSize(silentMp3(20)), 20 * 2304);
    EXPECT_EQ(decodedSize(id3TagWithCoverArt() + silentMp3(20)), 20 * 2304);
}

UNIT_TEST(AudioBufferDataSource, BrokenMp3Frame) {
    // A broken mp3 frame should be skipped, and the frames after it should still play.
    EXPECT_EQ(decodedSize(silentMp3(20, 10)), 19 * 2304);
}

UNIT_TEST(AudioBufferDataSource, BrokenAdpcmBlock) {
    // A broken ADPCM block in the middle of a packet should not leak, and the packets after it should still play.
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(48)), 48 * 1010);
    EXPECT_EQ(decodedSize(silentImaAdpcmWav(48, 21)), 45 * 1010); // FFmpeg reads four blocks per packet, the rest of the broken one's packet is lost.
}
