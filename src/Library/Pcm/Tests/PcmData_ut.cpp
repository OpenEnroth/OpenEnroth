#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Pcm/PcmData.h"

static PcmData stereoPcm(std::initializer_list<uint8_t> bytes) {
    PcmData result = PcmData::uninitialized(PCM_8BIT, PCM_STEREO, 44100, bytes.size() / 2);
    std::ranges::copy(bytes, result.data().begin());
    return result;
}

UNIT_TEST(PcmData, Concat) {
    // Joined chunks should keep their contents, order and format.
    std::vector<PcmData> chunks;
    chunks.push_back(stereoPcm({1, 2, 3, 4}));
    chunks.push_back(stereoPcm({5, 6}));
    PcmData pcm = PcmData::concat(chunks);
    EXPECT_EQ(std::vector<uint8_t>(pcm.data().begin(), pcm.data().end()), std::vector<uint8_t>({1, 2, 3, 4, 5, 6}));
    EXPECT_EQ(pcm.samples(), 3);
    EXPECT_EQ(pcm.bitness(), PCM_8BIT);
    EXPECT_EQ(pcm.channels(), PCM_STEREO);
    EXPECT_EQ(pcm.frequency(), 44100);

    EXPECT_FALSE(PcmData::concat({}));
}
