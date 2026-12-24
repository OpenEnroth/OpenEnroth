#include "AudioBaseDataSource.h"

#include <memory>
#include <optional>
#include <utility>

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

AudioBaseDataSource::AudioBaseDataSource() {
    pFormatContext = nullptr;
    iStreamIndex = -1;
    pCodecContext = nullptr;
    pConverter = nullptr;
    bOpened = false;

    _savedDuration = 0.0f;
}

bool AudioBaseDataSource::Open() {
    // Retrieve stream information
    if (avformat_find_stream_info(pFormatContext, nullptr) < 0) {
        Close();
        MM_WARNING("ffmpeg: Unable to find stream info");
        return false;
    }

#if LIBAVFORMAT_VERSION_MAJOR >= 59
    const AVCodec *codec = nullptr;
#else
    AVCodec *codec = nullptr;
#endif
    iStreamIndex = av_find_best_stream(pFormatContext, AVMEDIA_TYPE_AUDIO, -1,
                                       -1, &codec, 0);
    if (iStreamIndex < 0) {
        Close();
        MM_WARNING("ffmpeg: Unable to find audio stream");
        return false;
    }

    AVStream *stream = pFormatContext->streams[iStreamIndex];
    pCodecContext = avcodec_alloc_context3(codec);
    if (pCodecContext == nullptr) {
        Close();
        return false;
    }

    if (avcodec_parameters_to_context(pCodecContext, stream->codecpar) < 0) {
        Close();
        return false;
    }
    if (avcodec_open2(pCodecContext, codec, nullptr) < 0) {
        Close();
        return false;
    }

    std::optional<PcmChannels> channels = pcmChannels(pCodecContext->ch_layout.nb_channels);
    if (!channels) {
        MM_WARNING("Unsupported number of audio channels: {}", pCodecContext->ch_layout.nb_channels);
        Close();
        return false;
    }
    _channels = *channels;
    _frequency = pCodecContext->sample_rate;

    int status = swr_alloc_set_opts2(
        &pConverter,
        &pCodecContext->ch_layout,
        AV_SAMPLE_FMT_S16, pCodecContext->sample_rate,
        &pCodecContext->ch_layout,
        pCodecContext->sample_fmt, pCodecContext->sample_rate, 0, nullptr);
    if (status < 0) {
        Close();
        MM_WARNING("ffmpeg: Failed to set converter options");
        return false;
    }
    if (swr_init(pConverter) < 0) {
        Close();
        MM_WARNING("ffmpeg: Failed to create converter");
        return false;
    }

    bOpened = true;
    _savedDuration = static_cast<float>(pFormatContext->duration) / AV_TIME_BASE;

    return true;
}

void AudioBaseDataSource::Close() {
    if (pConverter != nullptr) {
        swr_free(&pConverter);
        pConverter = nullptr;
    }

    if (pCodecContext) {
        avcodec_free_context(&pCodecContext);
        pCodecContext = nullptr;
    }

    iStreamIndex = -1;

    if (pFormatContext != nullptr) {
        avformat_close_input(&pFormatContext);
        pFormatContext = nullptr;
    }

    queue = {};
    bOpened = false;
}

PcmData AudioBaseDataSource::GetNextBuffer() {
    while (queue.empty() && decodeNextPacket()) {}

    if (queue.empty())
        return {};

    PcmData result = std::move(queue.front());
    queue.pop();
    return result;
}

float AudioBaseDataSource::GetDuration() {
    return _savedDuration;
}

bool AudioBaseDataSource::decodeNextPacket() {
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    MM_AT_SCOPE_EXIT(av_frame_free(&frame); av_packet_free(&packet));

    if (av_read_frame(pFormatContext, packet) < 0)
        return false;

    if (packet->stream_index != iStreamIndex)
        return true; // E.g. an mp3's cover picture.

    if (avcodec_send_packet(pCodecContext, packet) < 0)
        return true;

    while (true) {
        int status = avcodec_receive_frame(pCodecContext, frame);
        if (status < 0)
            break;
        if (frame->ch_layout.nb_channels != std::to_underlying(_channels))
            continue; // The converter only takes the channel count it was built for, and an mp3 can switch mid-stream.

        PcmData buffer = PcmData::uninitialized(PCM_16BIT, _channels, _frequency, frame->nb_samples);
        uint8_t *outputPlanes[8] = { buffer.data().data() };
        int convertedSamples = swr_convert(
            pConverter, outputPlanes, frame->nb_samples,
            (const uint8_t **)frame->extended_data, frame->nb_samples);

        if (convertedSamples > 0)
            queue.push(std::move(buffer));
    }

    return true;
}
