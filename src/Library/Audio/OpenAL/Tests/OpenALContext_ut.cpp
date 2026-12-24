#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Pcm/PcmData.h"

#include "OpenALLoopback.h"

static constexpr int DITHER = 1; // OpenAL Soft dithers 16-bit output, silence included.

struct Loudness {
    int left = 0;
    int right = 0;
};

class OpenALContextTest : public testing::Test {
 protected:
    std::unique_ptr<AudioSource> createSource(PcmChannels channels = PCM_MONO) {
        // Queues a second of a loud square wave.
        PcmData pcm = PcmData::uninitialized(PCM_16BIT, channels, OpenALLoopback::FREQUENCY, OpenALLoopback::FREQUENCY);
        std::span<int16_t> samples(reinterpret_cast<int16_t *>(pcm.data().data()), pcm.data().size() / sizeof(int16_t));
        for (size_t i = 0; i < samples.size(); i++)
            samples[i] = i / 100 % 2 ? 10'000 : -10'000;

        std::unique_ptr<AudioSource> result = _loopback.context().createSource();
        result->enqueueBuffer(_loopback.context().createBuffer(pcm));
        return result;
    }

    Loudness renderLoudness() {
        _loopback.render(50); // Volume and position changes fade in.
        std::vector<int16_t> samples = _loopback.render(50);
        Loudness result;
        for (size_t i = 0; i < samples.size(); i += 2) {
            result.left = std::max(result.left, std::abs(samples[i]));
            result.right = std::max(result.right, std::abs(samples[i + 1]));
        }
        return result;
    }

    OpenALLoopback _loopback;
};

UNIT_TEST_FIXTURE(OpenALContextTest, Volume) {
    // A source should play at the volume that was set, and be silent at zero volume and while paused.
    std::unique_ptr<AudioSource> source = createSource(PCM_STEREO);
    source->play();
    int fullVolume = renderLoudness().left;
    EXPECT_GT(fullVolume, 1000);

    source->setVolume(0.5f);
    EXPECT_NEAR(renderLoudness().left, fullVolume / 2, 100);

    source->setVolume(0);
    EXPECT_LE(renderLoudness().left, DITHER);

    source->setVolume(1);
    source->pause();
    EXPECT_LE(renderLoudness().left, DITHER);
}

UNIT_TEST_FIXTURE(OpenALContextTest, Attenuation) {
    // A mono source should get quieter with distance as its attenuation says, and no quieter past the max distance. A
    // stereo source should play at full volume from anywhere.
    std::unique_ptr<AudioSource> source = createSource();
    source->setAttenuation({.referenceDistance = 300, .maxDistance = 600, .rolloffFactor = 2});
    source->play();
    source->setPosition(Vec3f(0, 0, -300));
    int fullVolume = renderLoudness().left;
    EXPECT_GT(fullVolume, 1000);

    source->setPosition(Vec3f(0, 0, -450));
    EXPECT_NEAR(renderLoudness().left, fullVolume / 2, 100); // 300 / (300 + 2 * 150)
    source->setPosition(Vec3f(0, 0, -600));
    EXPECT_NEAR(renderLoudness().left, fullVolume / 3, 100); // 300 / (300 + 2 * 300)
    source->setPosition(Vec3f(0, 0, -6000));
    EXPECT_NEAR(renderLoudness().left, fullVolume / 3, 100);

    source = createSource(PCM_STEREO);
    source->play();
    int nearVolume = renderLoudness().left;
    source->setPosition(Vec3f(0, 0, -6000));
    EXPECT_NEAR(renderLoudness().left, nearVolume, DITHER);
}

UNIT_TEST_FIXTURE(OpenALContextTest, Listener) {
    // A source should play on the side of the listener it's on, and in the middle when it's placed on the listener.
    AudioContext &context = _loopback.context();
    std::unique_ptr<AudioSource> source = createSource();
    source->setPosition(Vec3f(1000, 0, 0));
    source->setAttenuation({.referenceDistance = 5000});
    source->play();

    context.setListenerPosition(Vec3f(1000, -1000, 0)); // The source is to the north.
    context.setListenerOrientation(Vec3f(-1, 0, 0), Vec3f(0, 0, 1)); // Looking west.
    Loudness loudness = renderLoudness();
    EXPECT_GT(loudness.right, 2 * loudness.left);

    context.setListenerOrientation(Vec3f(1, 0, 0), Vec3f(0, 0, 1)); // Looking east.
    loudness = renderLoudness();
    EXPECT_GT(loudness.left, 2 * loudness.right);

    source->setPosition(Vec3f());
    source->setRelative(true);
    loudness = renderLoudness();
    EXPECT_NEAR(loudness.left, loudness.right, 10);
}
