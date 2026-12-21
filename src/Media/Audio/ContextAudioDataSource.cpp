#include "ContextAudioDataSource.h"

#include <cassert>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Logger/Logger.h"
#include "Library/Pcm/PcmData.h"

static std::optional<PcmChannels> pcmChannels(size_t channelCount) {
    switch (channelCount) {
    case 1: return PCM_MONO;
    case 2: return PCM_STEREO;
    case 4: return PCM_4CH;
    case 6: return PCM_51CH;
    case 7: return PCM_61CH;
    case 8: return PCM_71CH;
    default: return std::nullopt;
    }
}

ContextAudioDataSource::ContextAudioDataSource(AudioContext *context, PAudioDataSource baseDataSource) :
    _context(context), _baseDataSource(std::move(baseDataSource)) {
    assert(_context);
    assert(_baseDataSource);
}

ContextAudioDataSource::~ContextAudioDataSource() {
    _baseDataSource->Close();
}

bool ContextAudioDataSource::Open() {
    if (_buffer)
        return true;

    if (!_baseDataSource->Open())
        return false;

    int frequency = _baseDataSource->GetSampleRate();
    size_t channelCount = _baseDataSource->GetChannelCount();
    std::vector<Blob> decoded;
    size_t size = 0;
    while (Blob buffer = _baseDataSource->GetNextBuffer()) {
        size += buffer.size();
        decoded.push_back(std::move(buffer));
    }
    _baseDataSource->Close();

    if (size == 0 || frequency <= 0)
        return false;

    std::optional<PcmChannels> channels = pcmChannels(channelCount);
    if (!channels) {
        MM_WARNING("Unsupported number of audio channels: {}", channelCount);
        return false;
    }

    size_t frameSize = sizeof(int16_t) * channelCount;
    assert(size % frameSize == 0);
    PcmData pcm = PcmData::uninitialized(PCM_16BIT, *channels, frequency, size / frameSize);
    uint8_t *data = pcm.data().data();
    for (const Blob &buffer : decoded) {
        memcpy(data, buffer.data(), buffer.size());
        data += buffer.size();
    }

    _buffer = _context->createBuffer(pcm);
    return _buffer != nullptr;
}

void ContextAudioDataSource::Close() {
    _baseDataSource->Close();
}

size_t ContextAudioDataSource::GetSampleRate() {
    return _baseDataSource->GetSampleRate();
}

size_t ContextAudioDataSource::GetChannelCount() {
    return _baseDataSource->GetChannelCount();
}

Blob ContextAudioDataSource::GetNextBuffer() {
    return _baseDataSource->GetNextBuffer();
}

float ContextAudioDataSource::GetDuration() {
    return _baseDataSource->GetDuration();
}
