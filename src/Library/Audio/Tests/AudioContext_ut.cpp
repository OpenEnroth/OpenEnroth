#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Audio/OpenAL/Tests/OpenALLoopback.h"
#include "Library/Pcm/PcmData.h"

class AudioTester {
 public:
    AudioTester(AudioContext &context, std::function<void(int)> advance) : context(context), advance(advance) {}

    std::unique_ptr<AudioSource> createSource(int lengthMs) {
        std::unique_ptr<AudioSource> result = context.createSource();
        result->enqueueBuffer(createBuffer(lengthMs));
        return result;
    }

    std::shared_ptr<AudioBuffer> createBuffer(int lengthMs, PcmChannels channels = PCM_MONO) {
        int frequency = OpenALLoopback::FREQUENCY; // Same as the output, OpenAL's resampler rounds the buffer length.
        PcmData pcm = PcmData::uninitialized(PCM_16BIT, channels, frequency, lengthMs * frequency / 1000);
        std::ranges::fill(pcm.data(), 0);
        return context.createBuffer(pcm);
    }

    AudioContext &context;
    std::function<void(int)> advance; // Lets the sources play for this many milliseconds.
};

static void testAllBackends(std::function<void(AudioTester &)> test) {
    {
        SCOPED_TRACE("NullAudioContext");
        int64_t clockMs = 1000;
        NullAudioContext context([&] { return clockMs; });
        AudioTester tester(context, [&](int ms) { clockMs += ms; });
        test(tester);
    }

    {
        SCOPED_TRACE("OpenALContext");
        OpenALLoopback loopback;
        AudioTester tester(loopback.context(), [&](int ms) { loopback.render(ms); });
        test(tester);
    }
}

UNIT_TEST(AudioContext, Parameters) {
    // A source and a listener should start out with the documented defaults, and give back what was set.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.context.createSource();
        EXPECT_EQ(source->position(), Vec3f());
        EXPECT_FALSE(source->isRelative());
        EXPECT_FALSE(source->isLooping());
        EXPECT_EQ(source->volume(), 1);
        EXPECT_EQ(source->attenuation(), AudioAttenuation());
        source->setPosition(Vec3f(1, 2, 3));
        source->setRelative(true);
        source->setLooping(true);
        source->setAttenuation({.referenceDistance = 300, .maxDistance = 60000, .rolloffFactor = 1.5f});
        source->setVolume(0.5f);
        EXPECT_EQ(source->position(), Vec3f(1, 2, 3));
        EXPECT_TRUE(source->isRelative());
        EXPECT_TRUE(source->isLooping());
        EXPECT_EQ(source->attenuation(), (AudioAttenuation {.referenceDistance = 300, .maxDistance = 60000, .rolloffFactor = 1.5f}));
        EXPECT_EQ(source->volume(), 0.5f);
        source->setVolume(2);
        EXPECT_EQ(source->volume(), 1);

        EXPECT_EQ(tester.context.listenerPosition(), Vec3f());
        EXPECT_EQ(tester.context.listenerForward(), Vec3f(0, 0, -1));
        EXPECT_EQ(tester.context.listenerUp(), Vec3f(0, 1, 0));
        tester.context.setListenerPosition(Vec3f(1, 2, 3));
        tester.context.setListenerOrientation(Vec3f(1, 0, 0), Vec3f(0, 0, 1));
        EXPECT_EQ(tester.context.listenerPosition(), Vec3f(1, 2, 3));
        EXPECT_EQ(tester.context.listenerForward(), Vec3f(1, 0, 0));
        EXPECT_EQ(tester.context.listenerUp(), Vec3f(0, 0, 1));
    });
}

UNIT_TEST(AudioContext, StopsAtEnd) {
    // A source should play for exactly the length of its buffer, and then stop.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(500);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
        EXPECT_EQ(source->queuedBufferCount(), 1);

        source->play();
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(499);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        EXPECT_EQ(source->queuedBufferCount(), 1);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
        EXPECT_EQ(source->queuedBufferCount(), 0);
    });
}

UNIT_TEST(AudioContext, Looping) {
    // A looping source should keep playing, and should play out its current loop once looping is turned off.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(500);
        source->setLooping(true);
        source->play();
        tester.advance(10'200);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        EXPECT_EQ(source->queuedBufferCount(), 1);

        source->setLooping(false);
        tester.advance(299);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, Pause) {
    // A paused source should hold its position, and should play the rest of its buffer once resumed. Pausing a stopped
    // one should do nothing.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(500);
        source->pause();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source->play();
        tester.advance(200);
        source->pause();
        tester.advance(1000);
        EXPECT_EQ(source->state(), AUDIO_PAUSED);
        EXPECT_EQ(source->queuedBufferCount(), 1);

        source->play();
        tester.advance(299);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source->pause();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, PlayAgain) {
    // Playing a playing source should change nothing, and so should playing one that has nothing left to play. A
    // looping source that was stopped should start over.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(500);
        source->play();
        tester.advance(300);
        source->play();
        tester.advance(200);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source->play();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source = tester.createSource(500);
        source->play();
        tester.advance(300);
        source->stop();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
        source->play();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source = tester.createSource(500);
        source->setLooping(true);
        source->play();
        tester.advance(300);
        source->stop();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
        source->play();
        source->setLooping(false);
        tester.advance(499);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, EmptyQueue) {
    // Empty PCM data should make no buffer, and a source with nothing queued should stay stopped.
    testAllBackends([](AudioTester &tester) {
        EXPECT_EQ(tester.context.createBuffer(PcmData()), nullptr);

        std::unique_ptr<AudioSource> source = tester.context.createSource();
        source->play();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);

        source = tester.createSource(500);
        source->play();
        tester.advance(100);
        source->clearBuffers();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
        EXPECT_EQ(source->queuedBufferCount(), 0);
        source->play();
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, BufferQueue) {
    // A source should play its buffers back to back, and one queued while it plays should follow them.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(300);
        source->enqueueBuffer(tester.createBuffer(200));
        EXPECT_EQ(source->queuedBufferCount(), 2);

        source->play();
        tester.advance(300);
        EXPECT_EQ(source->queuedBufferCount(), 1);
        source->enqueueBuffer(tester.createBuffer(100));
        EXPECT_EQ(source->queuedBufferCount(), 2);
        tester.advance(299);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, EnqueueWhileStopped) {
    // Buffers queued on a source that ran out or was stopped should all play, and the ones from before shouldn't.
    testAllBackends([](AudioTester &tester) {
        for (int playMs : {100, 300}) {
            SCOPED_TRACE(playMs);
            std::unique_ptr<AudioSource> source = tester.createSource(300);
            source->play();
            tester.advance(playMs);
            source->stop();
            EXPECT_EQ(source->queuedBufferCount(), 0);

            source->enqueueBuffer(tester.createBuffer(100));
            source->enqueueBuffer(tester.createBuffer(200));
            EXPECT_EQ(source->queuedBufferCount(), 2);
            source->play();
            tester.advance(299);
            EXPECT_EQ(source->state(), AUDIO_PLAYING);
            tester.advance(1);
            EXPECT_EQ(source->state(), AUDIO_STOPPED);
        }
    });
}

UNIT_TEST(AudioContext, AnotherFormat) {
    // A source that ran out should play a buffer of another format.
    testAllBackends([](AudioTester &tester) {
        std::unique_ptr<AudioSource> source = tester.createSource(300);
        source->play();
        tester.advance(300);

        source->enqueueBuffer(tester.createBuffer(200, PCM_STEREO));
        EXPECT_EQ(source->queuedBufferCount(), 1);
        source->play();
        tester.advance(199);
        EXPECT_EQ(source->state(), AUDIO_PLAYING);
        tester.advance(1);
        EXPECT_EQ(source->state(), AUDIO_STOPPED);
    });
}

UNIT_TEST(AudioContext, DropsBuffers) {
    // A source should let go of a buffer once the buffer has played and another one is queued, or the queue is cleared.
    testAllBackends([](AudioTester &tester) {
        std::shared_ptr<AudioBuffer> buffer = tester.createBuffer(100);
        std::unique_ptr<AudioSource> source = tester.context.createSource();
        source->enqueueBuffer(buffer);
        source->play();
        EXPECT_EQ(buffer.use_count(), 2);
        tester.advance(100);
        source->enqueueBuffer(tester.createBuffer(100));
        EXPECT_EQ(buffer.use_count(), 1);

        source->enqueueBuffer(buffer);
        source->play();
        source->clearBuffers();
        EXPECT_EQ(buffer.use_count(), 1);
    });
}
