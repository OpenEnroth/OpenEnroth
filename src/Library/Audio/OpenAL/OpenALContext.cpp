#include "OpenALContext.h"

#include <al.h> // NOLINT: not a C system header.
#include <alext.h> // For ALC_HRTF_SOFT. NOLINT: not a C system header.

#include <array>
#include <cassert>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "Library/Logger/Logger.h"
#include "Library/Pcm/PcmData.h"

#include "OpenALBuffer.h"
#include "OpenALEnumTranslation.h"
#include "OpenALErrors.h"
#include "OpenALSharedState.h"
#include "OpenALSource.h"

static std::array<Vec3f, 2> listenerOrientation() {
    std::array<ALfloat, 6> result = {};
    alGetListenerfv(AL_ORIENTATION, result.data());
    checkOpenALError("alGetListenerfv");
    return {Vec3f(result[0], result[1], result[2]), Vec3f(result[3], result[4], result[5])};
}

static void logOpenALDevices() {
    const ALCchar *names = alcGetString(nullptr, ALC_ALL_DEVICES_SPECIFIER); // Zero-terminated strings, then an empty one.
    if (!names)
        return;

    for (const ALCchar *name = names; *name; name += strlen(name) + 1)
        MM_INFO("OpenAL: device found \"{}\"", name);
}

OpenALContext::OpenALContext(std::unique_ptr<OpenALSharedState> state) : _state(std::move(state)) {
    assert(_state);
}

OpenALContext::~OpenALContext() = default;

std::unique_ptr<OpenALContext> OpenALContext::create(std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device,
                                                     std::span<const ALCint> attributes) {
    assert(device);
    assert(!attributes.empty() && attributes.back() == 0);
    assert(alcGetCurrentContext() == nullptr);

    std::unique_ptr<ALCcontext, OpenALContextDeleter> context(alcCreateContext(device.get(), attributes.data()));
    if (!context) {
        checkOpenALDeviceError(device.get(), "alcCreateContext");
        return nullptr;
    }

    if (alcMakeContextCurrent(context.get()) != ALC_TRUE) {
        checkOpenALDeviceError(nullptr, "alcMakeContextCurrent");
        return nullptr;
    }

    return std::make_unique<OpenALContext>(std::make_unique<OpenALSharedState>(std::move(device), std::move(context)));
}

Vec3f OpenALContext::listenerPosition() const {
    _state->assertCurrent();

    Vec3f result;
    alGetListener3f(AL_POSITION, &result.x, &result.y, &result.z);
    checkOpenALError("alGetListener3f");
    return result;
}

void OpenALContext::setListenerPosition(Vec3f position) {
    _state->assertCurrent();

    alListener3f(AL_POSITION, position.x, position.y, position.z);
    checkOpenALError("alListener3f");
}

Vec3f OpenALContext::listenerForward() const {
    _state->assertCurrent();
    return listenerOrientation()[0];
}

Vec3f OpenALContext::listenerUp() const {
    _state->assertCurrent();
    return listenerOrientation()[1];
}

void OpenALContext::setListenerOrientation(Vec3f forward, Vec3f up) {
    _state->assertCurrent();

    std::array<ALfloat, 6> orientation = {forward.x, forward.y, forward.z, up.x, up.y, up.z};
    alListenerfv(AL_ORIENTATION, orientation.data());
    checkOpenALError("alListenerfv");
}

std::shared_ptr<AudioBuffer> OpenALContext::createBuffer(const PcmData &pcm) {
    _state->assertCurrent();

    if (!pcm)
        return nullptr;

    ALuint id = 0;
    alGenBuffers(1, &id);
    if (!checkOpenALError("alGenBuffers"))
        return nullptr;

    std::shared_ptr<AudioBuffer> result = std::make_shared<OpenALBuffer>(_state.get(), id);
    alBufferData(id, translatePcmFormat(pcm.bitness(), pcm.channels()), pcm.data().data(), pcm.data().size(), pcm.frequency());
    if (!checkOpenALError("alBufferData"))
        return nullptr;
    return result;
}

std::unique_ptr<AudioSource> OpenALContext::createSource() {
    _state->assertCurrent();

    ALuint id = 0;
    alGenSources(1, &id);
    if (!checkOpenALError("alGenSources"))
        return nullptr;
    return std::make_unique<OpenALSource>(_state.get(), id);
}

std::unique_ptr<AudioContext> AudioContext::createStandardContext(const AudioContextOptions &options) {
    logOpenALDevices();

    std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device(alcOpenDevice(nullptr));
    if (!device) {
        checkOpenALDeviceError(nullptr, "alcOpenDevice");
        return nullptr;
    }

    std::vector<ALCint> attributes = {ALC_MONO_SOURCES, 512, ALC_STEREO_SOURCES, 512};
    if (options.disableHrtf)
        attributes.insert(attributes.end(), {ALC_HRTF_SOFT, ALC_FALSE});
    attributes.push_back(0);
    return OpenALContext::create(std::move(device), attributes);
}
