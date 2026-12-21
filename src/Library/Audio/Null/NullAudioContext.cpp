#include "NullAudioContext.h"

#include <memory>
#include <utility>

#include "Library/Pcm/PcmData.h"

#include "NullAudioBuffer.h"
#include "NullAudioSharedState.h"
#include "NullAudioSource.h"

NullAudioContext::NullAudioContext(std::function<int64_t()> clock) : _state(std::make_unique<NullAudioSharedState>(std::move(clock))) {}

NullAudioContext::~NullAudioContext() = default;

Vec3f NullAudioContext::listenerPosition() const {
    return _listenerPosition;
}

void NullAudioContext::setListenerPosition(Vec3f position) {
    _listenerPosition = position;
}

Vec3f NullAudioContext::listenerForward() const {
    return _listenerForward;
}

Vec3f NullAudioContext::listenerUp() const {
    return _listenerUp;
}

void NullAudioContext::setListenerOrientation(Vec3f forward, Vec3f up) {
    _listenerForward = forward;
    _listenerUp = up;
}

std::shared_ptr<AudioBuffer> NullAudioContext::createBuffer(const PcmData &pcm) {
    if (!pcm)
        return nullptr;
    return std::make_shared<NullAudioBuffer>(_state.get(), pcm.samples(), pcm.frequency());
}

std::unique_ptr<AudioSource> NullAudioContext::createSource() {
    return std::make_unique<NullAudioSource>(_state.get());
}
