#include "OpenALSource.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <utility>
#include <vector>

#include "OpenALBuffer.h"
#include "OpenALEnumTranslation.h"
#include "OpenALErrors.h"
#include "OpenALSharedState.h"

OpenALSource::OpenALSource(OpenALSharedState *state, ALuint id) : _state(state), _id(id) {
    assert(state);
    assert(id != 0);

    _state->registerSource(this);
}

OpenALSource::~OpenALSource() {
    _state->assertCurrent();
    alDeleteSources(1, &_id);
    checkOpenALError("alDeleteSources");
    _state->unregisterSource(this);
}

Vec3f OpenALSource::position() const {
    _state->assertCurrent();

    Vec3f result;
    alGetSource3f(_id, AL_POSITION, &result.x, &result.y, &result.z);
    checkOpenALError("alGetSource3f");
    return result;
}

void OpenALSource::setPosition(Vec3f position) {
    _state->assertCurrent();

    alSource3f(_id, AL_POSITION, position.x, position.y, position.z);
    checkOpenALError("alSource3f");
}

bool OpenALSource::isRelative() const {
    return intParameter(AL_SOURCE_RELATIVE) == AL_TRUE;
}

void OpenALSource::setRelative(bool relative) {
    setIntParameter(AL_SOURCE_RELATIVE, relative ? AL_TRUE : AL_FALSE);
}

AudioAttenuation OpenALSource::attenuation() const {
    AudioAttenuation result;
    result.referenceDistance = floatParameter(AL_REFERENCE_DISTANCE);
    result.maxDistance = floatParameter(AL_MAX_DISTANCE);
    result.rolloffFactor = floatParameter(AL_ROLLOFF_FACTOR);
    return result;
}

void OpenALSource::setAttenuation(const AudioAttenuation &attenuation) {
    setFloatParameter(AL_REFERENCE_DISTANCE, attenuation.referenceDistance);
    setFloatParameter(AL_MAX_DISTANCE, attenuation.maxDistance);
    setFloatParameter(AL_ROLLOFF_FACTOR, attenuation.rolloffFactor);
}

bool OpenALSource::isLooping() const {
    return intParameter(AL_LOOPING) == AL_TRUE;
}

void OpenALSource::setLooping(bool looping) {
    setIntParameter(AL_LOOPING, looping ? AL_TRUE : AL_FALSE);
}

float OpenALSource::volume() const {
    return floatParameter(AL_GAIN);
}

void OpenALSource::setVolume(float volume) {
    setFloatParameter(AL_GAIN, std::clamp(volume, 0.0f, 1.0f));
}

AudioState OpenALSource::state() const {
    return translateOpenALSourceState(intParameter(AL_SOURCE_STATE));
}

void OpenALSource::setState(AudioState state) {
    _state->assertCurrent();

    switch (state) {
    default:
        assert(false);
        [[fallthrough]];
    case AUDIO_STOPPED:
        alSourceStop(_id);
        checkOpenALError("alSourceStop");
        break;
    case AUDIO_PAUSED:
        alSourcePause(_id);
        checkOpenALError("alSourcePause");
        break;
    case AUDIO_PLAYING:
        if (this->state() == AUDIO_PLAYING)
            break; // alSourcePlay would start the source over.
        dropPlayedBuffers(0);
        alSourcePlay(_id);
        checkOpenALError("alSourcePlay");
        break;
    }
}

void OpenALSource::enqueueBuffer(std::shared_ptr<AudioBuffer> buffer) {
    assert(dynamic_cast<OpenALBuffer *>(buffer.get()));

    dropPlayedBuffers(0); // OpenAL checks the format of the new buffer against the ones that have played too.

    ALuint id = static_cast<OpenALBuffer *>(buffer.get())->id();
    alSourceQueueBuffers(_id, 1, &id);
    if (!checkOpenALError("alSourceQueueBuffers"))
        return;
    _buffers.push_back(std::static_pointer_cast<OpenALBuffer>(std::move(buffer)));

    dropPlayedBuffers(1); // OpenAL's mixer thread can stop the source right before the new buffer gets on the queue.
}

void OpenALSource::clearBuffers() {
    stop();
    setIntParameter(AL_BUFFER, 0); // Detaches the whole queue.
    _buffers.clear();
}

int OpenALSource::queuedBufferCount() const {
    return intParameter(AL_BUFFERS_QUEUED) - intParameter(AL_BUFFERS_PROCESSED);
}

void OpenALSource::dropPlayedBuffers(int unplayedBufferCount) {
    bool stopped = intParameter(AL_SOURCE_STATE) == AL_STOPPED;

    int count = std::min(intParameter(AL_BUFFERS_PROCESSED), static_cast<int>(_buffers.size()) - unplayedBufferCount);
    if (count > 0) {
        std::vector<ALuint> ids(count);
        alSourceUnqueueBuffers(_id, count, ids.data());
        if (checkOpenALError("alSourceUnqueueBuffers"))
            _buffers.erase(_buffers.begin(), _buffers.begin() + count);
    }

    if (stopped) {
        alSourceRewind(_id); // A source in AL_STOPPED counts everything on its queue as processed, one in AL_INITIAL doesn't.
        checkOpenALError("alSourceRewind");
    }
}

ALint OpenALSource::intParameter(ALenum parameter) const {
    _state->assertCurrent();

    ALint result = 0;
    alGetSourcei(_id, parameter, &result);
    checkOpenALError("alGetSourcei");
    return result;
}

void OpenALSource::setIntParameter(ALenum parameter, ALint value) {
    _state->assertCurrent();

    alSourcei(_id, parameter, value);
    checkOpenALError("alSourcei");
}

float OpenALSource::floatParameter(ALenum parameter) const {
    _state->assertCurrent();

    float result = 0;
    alGetSourcef(_id, parameter, &result);
    checkOpenALError("alGetSourcef");
    return result;
}

void OpenALSource::setFloatParameter(ALenum parameter, float value) {
    _state->assertCurrent();

    alSourcef(_id, parameter, value);
    checkOpenALError("alSourcef");
}
