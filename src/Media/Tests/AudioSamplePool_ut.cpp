#include <algorithm>
#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Pcm/PcmData.h"

#include "Media/Audio/AudioSamplePool.h"

class CountingAudioContext : public NullAudioContext {
 public:
    CountingAudioContext() : NullAudioContext([] { return 0; }) {}

    virtual std::unique_ptr<AudioSource> createSource() override {
        sourceCount++;
        return NullAudioContext::createSource();
    }

    int sourceCount = 0;
};

class AudioSamplePoolTest : public testing::Test {
 protected:
    AudioSamplePoolTest() {
        PcmData pcm = PcmData::uninitialized(PCM_16BIT, PCM_MONO, 44100, 44100);
        std::ranges::fill(pcm.data(), 0);
        _sample = {_context.createBuffer(pcm), 1.0f};
    }

    CountingAudioContext _context;
    AudioSample _sample;
    AudioSamplePool _pool = AudioSamplePool(&_context, false);
};

UNIT_TEST_FIXTURE(AudioSamplePoolTest, Skip) {
    // A sound that's already playing should be skipped, and get no source. A moving door asks for its sound every frame.
    EXPECT_EQ(_pool.playUniquePid(_sample, Pid(OBJECT_Door, 1)), SOUND_PLAYBACK_SUCCEEDED);
    EXPECT_EQ(_pool.playUniquePid(_sample, Pid(OBJECT_Door, 1)), SOUND_PLAYBACK_SKIPPED);
    EXPECT_EQ(_pool.playUniqueSoundId(_sample, SOUND_error), SOUND_PLAYBACK_SUCCEEDED);
    EXPECT_EQ(_pool.playUniqueSoundId(_sample, SOUND_error), SOUND_PLAYBACK_SKIPPED);
    EXPECT_EQ(_context.sourceCount, 2);
}

UNIT_TEST_FIXTURE(AudioSamplePoolTest, IsPlaying) {
    // A sound should be found by its `Pid` however it was played.
    _pool.playNew(_sample, Pid(OBJECT_Decoration, 1));
    _pool.playUniqueSoundId(_sample, SOUND_error, Pid(OBJECT_Actor, 1));
    _pool.playUniquePid(_sample, Pid(OBJECT_Door, 1));
    EXPECT_TRUE(_pool.isPlaying(Pid(OBJECT_Decoration, 1)));
    EXPECT_TRUE(_pool.isPlaying(Pid(OBJECT_Actor, 1)));
    EXPECT_TRUE(_pool.isPlaying(Pid(OBJECT_Door, 1)));
    EXPECT_FALSE(_pool.isPlaying(Pid(OBJECT_Actor, 2)));
}
