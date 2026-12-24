#include "MusicStream.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Logger/Logger.h"

#include "Media/AudioBufferDataSource.h"

static constexpr int DECODE_AHEAD_BUFFERS = 400; // An mp3 frame is 26 ms at 44100 Hz, so that's about 10 seconds.

MusicStream::MusicStream(AudioContext *context, std::unique_ptr<AudioSource> source, PAudioDataSource dataSource) :
    _context(context), _source(std::move(source)), _dataSource(std::move(dataSource)) {
    assert(_context);
    assert(_source);
    assert(_dataSource);

    _source->setRelative(true);
}

MusicStream::~MusicStream() = default;

std::unique_ptr<MusicStream> MusicStream::create(AudioContext *context, Blob data) {
    PAudioDataSource dataSource = CreateAudioBufferDataSource(std::move(data));
    if (!dataSource->Open())
        return nullptr;

    std::unique_ptr<AudioSource> source = context->createSource();
    if (!source)
        return nullptr;

    return std::make_unique<MusicStream>(context, std::move(source), std::move(dataSource));
}

void MusicStream::play() {
    _playing = true;
    update();
}

void MusicStream::pause() {
    _playing = false;
    _source->pause();
}

void MusicStream::setVolume(float volume) {
    _source->setVolume(volume);
}

void MusicStream::update() {
    if (!_playing)
        return;

    int queuedBufferCount = _source->queuedBufferCount(); // Once the audio device is gone, new buffers count as played too.
    for (int i = queuedBufferCount; i < DECODE_AHEAD_BUFFERS; i++) {
        std::shared_ptr<AudioBuffer> buffer = _context->createBuffer(decodeNext());
        if (!buffer) {
            _playing = false;
            break;
        }
        _source->enqueueBuffer(std::move(buffer));
    }

    _source->play();
    if (_source->state() != AUDIO_PLAYING) {
        MM_WARNING("Music stopped, either the audio device is gone or the track doesn't decode.");
        _playing = false;
    }
}

PcmData MusicStream::decodeNext() {
    if (PcmData result = _dataSource->GetNextBuffer())
        return result;

    _dataSource->Close();
    if (!_dataSource->Open())
        return {};
    return _dataSource->GetNextBuffer();
}
