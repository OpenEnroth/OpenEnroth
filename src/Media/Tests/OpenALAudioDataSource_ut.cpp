#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Media/AudioBufferDataSource.h"
#include "Media/Audio/OpenALAudioDataSource.h"

UNIT_TEST(OpenALAudioDataSource, Unopenable) {
    // A sound effect FFmpeg can't open should fail to open.
    EXPECT_FALSE(PlatformDataSourceInitialize(CreateAudioBufferDataSource(Blob::fromString(std::string("not a sound"))))->Open());
}
