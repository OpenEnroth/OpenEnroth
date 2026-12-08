#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"
#include "Media/Audio/OpenALAudioDataSource.h"
#include "Media/Tests/ImaAdpcmWav.h"

UNIT_TEST(OpenALAudioDataSource, Unopenable) {
    // A sound effect FFmpeg can't open should fail to open.
    EXPECT_FALSE(PlatformDataSourceInitialize(CreateAudioBufferDataSource(Blob::fromString(std::string("not a sound"))))->Open());
}

UNIT_TEST(OpenALAudioDataSource, NoAudio) {
    // A sound effect that decodes to no audio should fail to open.
    EXPECT_FALSE(PlatformDataSourceInitialize(CreateAudioBufferDataSource(silentImaAdpcmWav(0)))->Open());
}
