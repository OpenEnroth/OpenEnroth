#include <cstdint>
#include <memory>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Audio/Null/NullAudioContext.h"
#include "Library/Audio/Null/NullAudioSharedState.h"
#include "Library/Audio/Null/NullAudioSource.h"

#include "Media/Audio/MusicStream.h"
#include "Media/AudioBufferDataSource.h"

#include "Mp3TestData.h"

class LostAudioSource : public NullAudioSource {
 public:
    // OpenAL sources behave like this once the audio device is gone.
    using NullAudioSource::NullAudioSource;

    virtual AudioState state() const override {
        return AUDIO_STOPPED;
    }

    virtual int queuedBufferCount() const override {
        return 0;
    }

    virtual void enqueueBuffer(std::shared_ptr<AudioBuffer> buffer) override {
        enqueueCount++;
        NullAudioSource::enqueueBuffer(std::move(buffer));
    }

    int enqueueCount = 0;
};

class MusicStreamTest : public testing::Test {
 protected:
    MusicStreamTest() {
        PAudioDataSource track = CreateAudioBufferDataSource(silentMp3(20)); // About half a second long.
        track->Open();
        std::unique_ptr<AudioSource> source = _context.createSource();
        _source = source.get();
        _stream = std::make_unique<MusicStream>(&_context, std::move(source), std::move(track));
    }

    int64_t _clockMs = 0;
    NullAudioContext _context = NullAudioContext([this] { return _clockMs; });
    AudioSource *_source = nullptr;
    std::unique_ptr<MusicStream> _stream;
};

UNIT_TEST_FIXTURE(MusicStreamTest, Loops) {
    // Music should go on past the end of its track, and through a few seconds without an update.
    _stream->play();
    for (int i = 0; i < 10; i++) {
        _clockMs += 5000;
        EXPECT_EQ(_source->state(), AUDIO_PLAYING);
        _stream->update();
    }
}

UNIT_TEST_FIXTURE(MusicStreamTest, RunsDry) {
    // Music that ran out of decoded audio should start again with the next update.
    _stream->play();
    _clockMs += 60'000;
    EXPECT_EQ(_source->state(), AUDIO_STOPPED);
    _stream->update();
    EXPECT_EQ(_source->state(), AUDIO_PLAYING);
}

UNIT_TEST_FIXTURE(MusicStreamTest, Pause) {
    // Music should start out silent, and updates shouldn't start it or resume it after a pause.
    _stream->update();
    EXPECT_EQ(_source->state(), AUDIO_STOPPED);
    _stream->play();
    EXPECT_EQ(_source->state(), AUDIO_PLAYING);
    _stream->pause();
    _stream->update();
    EXPECT_EQ(_source->state(), AUDIO_PAUSED);
    _stream->play();
    EXPECT_EQ(_source->state(), AUDIO_PLAYING);
}

UNIT_TEST_FIXTURE(MusicStreamTest, LostDevice) {
    // Music should give up once the audio device is gone, and not decode the track over and over with nobody to hear it.
    NullAudioSharedState state([] { return 0; });
    std::unique_ptr<LostAudioSource> source = std::make_unique<LostAudioSource>(&state);
    LostAudioSource *lostSource = source.get();
    PAudioDataSource track = CreateAudioBufferDataSource(silentMp3(20));
    track->Open();
    MusicStream stream(&_context, std::move(source), std::move(track));
    stream.play();
    int enqueueCount = lostSource->enqueueCount;
    stream.update();
    EXPECT_EQ(lostSource->enqueueCount, enqueueCount);
}
