#include "MusicStream.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Logger/Logger.h"

#include "Media/AudioDecoder.h"

static constexpr int DECODE_AHEAD_BUFFERS = 400; // An mp3 frame is 26 ms at 44100 Hz, so that's about 10 seconds.

MusicStream::MusicStream(AudioContext *context, std::unique_ptr<AudioSource> source, std::unique_ptr<AudioDecoder> decoder) :
    _context(context), _source(std::move(source)), _decoder(std::move(decoder)) {
    assert(_context);
    assert(_source);
    assert(_decoder);

    _source->setRelative(true);
}

MusicStream::~MusicStream() = default;

std::unique_ptr<MusicStream> MusicStream::create(AudioContext *context, Blob data) {
    std::unique_ptr<AudioDecoder> decoder = AudioDecoder::create(std::move(data));
    if (!decoder)
        return nullptr;

    std::unique_ptr<AudioSource> source = context->createSource();
    if (!source)
        return nullptr;

    return std::make_unique<MusicStream>(context, std::move(source), std::move(decoder));
}

void MusicStream::play() {
    _shouldPlay = true;
    update();
}

void MusicStream::pause() {
    _shouldPlay = false;
    _source->pause();
}

void MusicStream::setVolume(float volume) {
    _source->setVolume(volume);
}

bool MusicStream::isPlaying() const {
    return _source->state() == AUDIO_PLAYING;
}

void MusicStream::update() {
    if (!_shouldPlay)
        return;

    int queuedBufferCount = _source->queuedBufferCount(); // Without an audio device, new buffers don't have to raise it.
    for (int i = queuedBufferCount; i < DECODE_AHEAD_BUFFERS; i++) {
        std::shared_ptr<AudioBuffer> buffer = _context->createBuffer(decodeNext());
        if (!buffer) {
            _shouldPlay = false;
            break;
        }
        _source->enqueueBuffer(std::move(buffer));
    }

    _source->play();
    if (!isPlaying()) {
        MM_WARNING("Music stopped, either the audio device is gone or the track doesn't decode.");
        _shouldPlay = false;
    }
}

PcmData MusicStream::decodeNext() {
    if (PcmData result = _decoder->decodeNext())
        return result;

    _decoder->rewind();
    return _decoder->decodeNext();
}
