#include <cstdint>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Pcm/PcmData.h"

class NullAudioContextTest : public testing::Test {
 protected:
    std::unique_ptr<AudioSource> createSource(int lengthMs) {
        // At 1000 Hz, one sample is one millisecond long.
        std::unique_ptr<AudioSource> result = _context.createSource();
        result->enqueueBuffer(createBuffer(lengthMs, 1000));
        return result;
    }

    std::shared_ptr<AudioBuffer> createBuffer(int samples, int frequency) {
        return _context.createBuffer(PcmData::uninitialized(PCM_16BIT, PCM_MONO, frequency, samples));
    }

    int64_t _clockMs = 1000;
    NullAudioContext _context = NullAudioContext([this] { return _clockMs; });
};

UNIT_TEST_FIXTURE(NullAudioContextTest, StopsAtEnd) {
    // A source should play for exactly the length of its buffer, and then stop.
    std::unique_ptr<AudioSource> source = createSource(500);
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
    EXPECT_EQ(source->queuedBufferCount(), 1);

    source->play();
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 499;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    EXPECT_EQ(source->queuedBufferCount(), 1);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
    EXPECT_EQ(source->queuedBufferCount(), 0);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, StopsAtFractionalEnd) {
    // A source with a buffer that doesn't end on a millisecond boundary should play until the clock passes its end.
    std::unique_ptr<AudioSource> source = _context.createSource();
    source->enqueueBuffer(createBuffer(1000, 3000)); // 333.33 ms.
    source->play();
    _clockMs += 333;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, Looping) {
    // A looping source should keep playing, and should play out its current loop once looping is turned off.
    std::unique_ptr<AudioSource> source = createSource(500);
    source->setLooping(true);
    source->play();
    _clockMs += 10'200;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    EXPECT_EQ(source->queuedBufferCount(), 1);

    source->setLooping(false);
    _clockMs += 299;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, Pause) {
    // A paused source should hold its position, and should play the rest of its buffer once resumed.
    std::unique_ptr<AudioSource> source = createSource(500);
    source->play();
    _clockMs += 200;
    source->pause();
    _clockMs += 1000;
    EXPECT_EQ(source->state(), AUDIO_PAUSED);

    source->play();
    _clockMs += 299;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);

    source->pause();
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, PlayRewinds) {
    // Playing a stopped source should start it over, and playing a playing source should change nothing.
    std::unique_ptr<AudioSource> source = createSource(500);
    source->play();
    _clockMs += 300;
    source->play();
    _clockMs += 200;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);

    source->play();
    _clockMs += 499;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    source->stop();
    EXPECT_EQ(source->state(), AUDIO_STOPPED);

    source->play();
    _clockMs += 499;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, ClockGoesBack) {
    // A clock that goes back should leave a playing source where it is, and the source should go on once the clock
    // moves forward again.
    std::unique_ptr<AudioSource> source = createSource(500);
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

UNIT_TEST_FIXTURE(NullAudioContextTest, EmptyQueue) {
    // Empty PCM data should make no buffer, and a source with nothing queued should stay stopped.
    EXPECT_EQ(_context.createBuffer(PcmData()), nullptr);

    std::unique_ptr<AudioSource> source = _context.createSource();
    source->play();
    EXPECT_EQ(source->state(), AUDIO_STOPPED);

    source = createSource(500);
    source->play();
    source->clearBuffers();
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
    EXPECT_EQ(source->queuedBufferCount(), 0);
    source->play();
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}

UNIT_TEST_FIXTURE(NullAudioContextTest, BufferQueue) {
    // A source should play its buffers back to back, and enqueueing should drop the ones that have played.
    std::unique_ptr<AudioSource> source = createSource(300);
    source->enqueueBuffer(createBuffer(200, 1000));
    EXPECT_EQ(source->queuedBufferCount(), 2);

    source->play();
    _clockMs += 300;
    EXPECT_EQ(source->queuedBufferCount(), 1);
    source->enqueueBuffer(createBuffer(100, 1000));
    EXPECT_EQ(source->queuedBufferCount(), 2);
    _clockMs += 299;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);

    source->enqueueBuffer(createBuffer(100, 1000));
    EXPECT_EQ(source->queuedBufferCount(), 1);
    source->play();
    _clockMs += 99;
    EXPECT_EQ(source->state(), AUDIO_PLAYING);
    _clockMs += 1;
    EXPECT_EQ(source->state(), AUDIO_STOPPED);
}
