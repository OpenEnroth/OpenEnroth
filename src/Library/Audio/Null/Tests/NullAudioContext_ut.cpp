#include <cstdint>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Pcm/PcmData.h"

class NullAudioContextTest : public testing::Test {
 protected:
    std::unique_ptr<AudioSource> createSource(int samples, int frequency) {
        std::unique_ptr<AudioSource> result = _context.createSource();
        result->enqueueBuffer(_context.createBuffer(PcmData::uninitialized(PCM_16BIT, PCM_MONO, frequency, samples)));
        return result;
    }

    int64_t _clockMs = 1000;
    NullAudioContext _context = NullAudioContext([this] { return _clockMs; });
};

UNIT_TEST_FIXTURE(NullAudioContextTest, StopsAtFractionalEnd) {
    // A source with a buffer that doesn't end on a millisecond boundary should play until the clock passes its end.
    std::unique_ptr<AudioSource> source = createSource(1000, 3000); // 333.33 ms.
    source->play();
    _clockMs += 333;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, ClockGoesBack) {
    // A clock that goes back should leave a playing source where it is, and the source should go on once the clock
    // moves forward again.
    std::unique_ptr<AudioSource> source = createSource(500, 1000);
    source->play();
    _clockMs += 200;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs = 0;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 299;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}
