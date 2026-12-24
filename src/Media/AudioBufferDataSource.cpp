#include "AudioBufferDataSource.h"

#include <memory>
#include <utility>
#include <vector>

extern "C" {
#include <libavformat/avformat.h> // NOLINT: not a C system header.
}

#include "Library/Logger/Logger.h"

AudioBufferDataSource::AudioBufferDataSource(Blob buffer) : _blob(std::move(buffer)) {}

bool AudioBufferDataSource::Open() {
    if (bOpened)
        return true;

    pFormatContext = avformat_alloc_context();
    if (pFormatContext == nullptr)
        return false;

    // We need to keep the blob alive because every open builds a fresh AVIOContext from it. A context that went
    // through avformat_open_input keeps state from that call, and with some mp3s that state makes the next open
    // read freed memory.
    _ioContext.reset(Blob::share(_blob));

    pFormatContext->pb = _ioContext.avioContext();

    // Open audio file
    if (avformat_open_input(&pFormatContext, _blob.displayPath().c_str(), nullptr, nullptr) < 0) {
        MM_WARNING("ffmpeg: Unable to open input buffer");
        return false;
    }

    // Dump information about buffer onto standard error
    av_dump_format(pFormatContext, 0, nullptr, 0);

    return AudioBaseDataSource::Open();
}

PAudioDataSource CreateAudioBufferDataSource(Blob buffer) {
    return std::make_shared<AudioBufferDataSource>(std::move(buffer));
}

PcmData decodeAudio(IAudioDataSource *source) {
    if (!source->Open())
        return {};

    std::vector<PcmData> chunks;
    while (PcmData chunk = source->GetNextBuffer())
        chunks.push_back(std::move(chunk));
    source->Close();
    return PcmData::concat(chunks);
}
