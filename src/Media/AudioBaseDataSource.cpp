#include "AudioBaseDataSource.h"

#include <utility>
#include <memory>

extern "C" {
#include <libavcodec/avcodec.h> // NOLINT: not a C system header.
#include <libavformat/avformat.h> // NOLINT: not a C system header.
#include <libswresample/swresample.h> // NOLINT: not a C system header.
}

#include "Library/Logger/Logger.h"

#include "Utility/ScopeGuard.h"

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

    bOpened = false;
}

size_t AudioBaseDataSource::GetSampleRate() {
    if (pCodecContext == nullptr)
        return 0;

    return pCodecContext->sample_rate;
}

size_t AudioBaseDataSource::GetChannelCount() {
    if (pCodecContext == nullptr)
        return 0;

    return pCodecContext->ch_layout.nb_channels;
}

Blob AudioBaseDataSource::GetNextBuffer() {
    while (queue.empty() && decodeNextPacket()) {}

    if (queue.empty())
        return Blob();

    Blob result = std::move(queue.front());
    queue.pop();
    return result;
}

bool AudioBaseDataSource::decodeNextPacket() {
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    MM_AT_SCOPE_EXIT(av_frame_free(&frame); av_packet_free(&packet));

    if (av_read_frame(pFormatContext, packet) < 0)
        return false;

    if (packet->stream_index != iStreamIndex)
        return true; // E.g. an mp3's cover picture.

    if (avcodec_send_packet(pCodecContext, packet) < 0) {
        avcodec_flush_buffers(pCodecContext);
        return true;
    }

    while (true) {
        int status = avcodec_receive_frame(pCodecContext, frame);
        if (status == AVERROR(EAGAIN) || status == AVERROR_EOF)
            break;
        if (status < 0) {
            avcodec_flush_buffers(pCodecContext); // Drops the rest of the broken packet.
            break;
        }

        size_t tmp_size = frame->nb_samples * pCodecContext->ch_layout.nb_channels * 2;
        std::unique_ptr<void, FreeDeleter> tmp_buf(malloc(tmp_size));
        uint8_t *dst_channels[8] = { static_cast<uint8_t *>(tmp_buf.get()) };
        int got_samples = swr_convert(
            pConverter, dst_channels, frame->nb_samples,
            (const uint8_t **)frame->data, frame->nb_samples);

        if (got_samples > 0)
            queue.push(Blob::fromMalloc(std::move(tmp_buf), tmp_size));
    }

    return true;
}

float AudioBaseDataSource::GetDuration() {
    return _savedDuration;
}
