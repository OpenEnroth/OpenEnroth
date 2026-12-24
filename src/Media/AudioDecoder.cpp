#include "AudioDecoder.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h> // NOLINT: not a C system header.
#include <libavformat/avformat.h> // NOLINT: not a C system header.
#include <libswresample/swresample.h> // NOLINT: not a C system header.
}

#include "Library/Logger/Logger.h"

#include "Utility/ScopeGuard.h"

static std::optional<PcmChannels> pcmChannels(int channelCount) {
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

AudioDecoder::AudioDecoder(Blob data) : _data(std::move(data)) {}

AudioDecoder::~AudioDecoder() {
    close();
}

std::unique_ptr<AudioDecoder> AudioDecoder::create(Blob data) {
    std::unique_ptr<AudioDecoder> result(new AudioDecoder(std::move(data)));
    if (!result->open())
        return nullptr;
    return result;
}

PcmData AudioDecoder::decodeNext() {
    while (_queue.empty() && decodeNextPacket()) {}

    if (_queue.empty())
        return {};

    PcmData result = std::move(_queue.front());
    _queue.pop();
    return result;
}

PcmData AudioDecoder::decodeAll() {
    std::vector<PcmData> chunks;
    while (PcmData chunk = decodeNext())
        chunks.push_back(std::move(chunk));
    return PcmData::concat(chunks);
}

void AudioDecoder::rewind() {
    close();
    if (!open())
        close();
}

float AudioDecoder::duration() const {
    return _duration;
}

bool AudioDecoder::open() {
    // Every open needs a fresh AVIOContext. A context that went through avformat_open_input keeps state from that call,
    // and with some mp3s that state makes the next open read freed memory.
    _ioContext.reset(Blob::share(_data));

    _formatContext = avformat_alloc_context();
    if (!_formatContext)
        return false;
    _formatContext->pb = _ioContext.avioContext();

    if (avformat_open_input(&_formatContext, _data.displayPath().c_str(), nullptr, nullptr) < 0) {
        MM_WARNING("ffmpeg: Unable to open input buffer");
        return false;
    }

    av_dump_format(_formatContext, 0, nullptr, 0); // Goes to FFmpeg's log.

    if (avformat_find_stream_info(_formatContext, nullptr) < 0) {
        MM_WARNING("ffmpeg: Unable to find stream info");
        return false;
    }

#if LIBAVFORMAT_VERSION_MAJOR >= 59
    const AVCodec *codec = nullptr;
#else
    AVCodec *codec = nullptr;
#endif
    _streamIndex = av_find_best_stream(_formatContext, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
    if (_streamIndex < 0) {
        MM_WARNING("ffmpeg: Unable to find audio stream");
        return false;
    }

    _codecContext = avcodec_alloc_context3(codec);
    if (!_codecContext)
        return false;
    if (avcodec_parameters_to_context(_codecContext, _formatContext->streams[_streamIndex]->codecpar) < 0)
        return false;
    if (avcodec_open2(_codecContext, codec, nullptr) < 0)
        return false;

    std::optional<PcmChannels> channels = pcmChannels(_codecContext->ch_layout.nb_channels);
    if (!channels) {
        MM_WARNING("Unsupported number of audio channels: {}", _codecContext->ch_layout.nb_channels);
        return false;
    }
    _channels = *channels;
    _frequency = _codecContext->sample_rate;

    int status = swr_alloc_set_opts2(
        &_converter,
        &_codecContext->ch_layout, AV_SAMPLE_FMT_S16, _codecContext->sample_rate,
        &_codecContext->ch_layout, _codecContext->sample_fmt, _codecContext->sample_rate,
        0, nullptr);
    if (status < 0) {
        MM_WARNING("ffmpeg: Failed to set converter options");
        return false;
    }
    if (swr_init(_converter) < 0) {
        MM_WARNING("ffmpeg: Failed to create converter");
        return false;
    }

    _duration = static_cast<float>(_formatContext->duration) / AV_TIME_BASE;
    return true;
}

void AudioDecoder::close() {
    swr_free(&_converter);
    avcodec_free_context(&_codecContext);
    avformat_close_input(&_formatContext);
    _queue = {};
}

bool AudioDecoder::decodeNextPacket() {
    if (!_formatContext)
        return false;

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    MM_AT_SCOPE_EXIT(av_frame_free(&frame); av_packet_free(&packet));

    if (av_read_frame(_formatContext, packet) < 0)
        return false;

    if (packet->stream_index != _streamIndex)
        return true; // E.g. an mp3's cover picture.

    if (avcodec_send_packet(_codecContext, packet) < 0)
        return true;

    while (avcodec_receive_frame(_codecContext, frame) >= 0) {
        if (frame->ch_layout.nb_channels != std::to_underlying(_channels))
            continue; // The converter only takes the channel count it was built for, and an mp3 can switch mid-stream.

        PcmData buffer = PcmData::uninitialized(PCM_16BIT, _channels, _frequency, frame->nb_samples);
        uint8_t *outputPlanes[8] = { buffer.data().data() };
        int convertedSamples = swr_convert(
            _converter, outputPlanes, frame->nb_samples,
            (const uint8_t **)frame->extended_data, frame->nb_samples);

        if (convertedSamples > 0)
            _queue.push(std::move(buffer));
    }

    return true;
}
