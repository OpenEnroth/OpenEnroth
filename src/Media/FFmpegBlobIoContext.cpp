#include "FFmpegBlobIoContext.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h> // NOLINT: not a C system header.
#include <libavformat/avio.h> // NOLINT: not a C system header.
#include <libavutil/mem.h> // NOLINT: not a C system header.
}

int ffRead(void *opaque, uint8_t *buf, int size) {
    FFmpegBlobIoContext *ctx = static_cast<FFmpegBlobIoContext *>(opaque);
    size_t bytes = ctx->_stream.read(buf, static_cast<size_t>(size));
    if (bytes == 0)
        return AVERROR_EOF;
    return bytes;
}

int64_t ffSeek(void *opaque, int64_t offset, int whence) {
    FFmpegBlobIoContext *ctx = static_cast<FFmpegBlobIoContext *>(opaque);

    if (whence & AVSEEK_SIZE)
        return ctx->_blob.size();

    int64_t pos = ctx->_stream.position();
    int64_t size = ctx->_blob.size();

    whence &= ~AVSEEK_FORCE;
    switch (whence) {
    case SEEK_SET:
        pos = std::clamp<int64_t>(offset, 0, size);
        break;
    case SEEK_CUR:
        pos = std::clamp<int64_t>(pos + offset, 0, size);
        break;
    case SEEK_END:
        pos = std::clamp<int64_t>(size + offset, 0, size);
        break;
    default:
        assert(false);
        return AVERROR(EIO);
    }

    // Reopen stream and skip to the new position.
    ctx->_stream.close();
    ctx->_stream.open(ctx->_blob);
    return ctx->_stream.skip(pos);
}

FFmpegBlobIoContext::~FFmpegBlobIoContext() {
    destroyAvioContext();
}

void FFmpegBlobIoContext::reset(Blob blob) {
    destroyAvioContext();
    _blob = std::move(blob);
    _stream.open(_blob);
    createAvioContext();
}

void FFmpegBlobIoContext::createAvioContext() {
    // avio_alloc_context docs suggest a cache-page-sized buffer. Buffer size doesn't really matter for us anyway
    // as we're reading from an in-memory blob.
    constexpr int bufferSize = 4096;
    unsigned char *buffer = static_cast<unsigned char *>(av_malloc(bufferSize));
    _ctx = avio_alloc_context(buffer, bufferSize, 0, this, &ffRead, nullptr, &ffSeek);
}

void FFmpegBlobIoContext::destroyAvioContext() {
    if (!_ctx)
        return;

    av_free(_ctx->buffer);
    avio_context_free(&_ctx);
    _stream.close();
}
