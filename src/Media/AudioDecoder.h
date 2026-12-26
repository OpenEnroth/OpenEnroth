#pragma once

#include <memory>
#include <queue>

#include "Library/Pcm/PcmData.h"

#include "Utility/Memory/Blob.h"

#include "FFmpegBlobIoContext.h"

struct AVCodecContext;
struct AVFormatContext;
struct SwrContext;

/**
 * Decodes an audio file that's in memory, in any format that FFmpeg reads.
 */
class AudioDecoder {
 public:
    ~AudioDecoder();

    /**
     * @param data                      Contents of an audio file.
     * @return                          New decoder, or `nullptr` if FFmpeg can't open `data` or it has no audio stream
     *                                  of a kind that we can decode.
     */
    static std::unique_ptr<AudioDecoder> create(Blob data);

    /**
     * @return                          Next chunk of decoded audio, or an empty `PcmData` at the end. All chunks have
     *                                  the same bitness, channels and frequency.
     */
    PcmData decodeNext();

    /**
     * @return                          All the audio that's left, or an empty `PcmData` if there is none.
     */
    PcmData decodeAll();

    /**
     * Goes back to the start of the audio. If that fails, there is nothing more to decode.
     */
    void rewind();

    /**
     * @return                          Duration in seconds, as FFmpeg estimates it from the file. The decoded audio can
     *                                  be shorter.
     */
    [[nodiscard]] float duration() const;

 private:
    explicit AudioDecoder(Blob data);

    bool open();
    void close();
    bool decodeNextPacket();

 private:
    Blob _data;
    FFmpegBlobIoContext _ioContext;
    AVFormatContext *_formatContext = nullptr;
    AVCodecContext *_codecContext = nullptr;
    SwrContext *_converter = nullptr;
    int _streamIndex = -1;
    PcmChannels _channels = PCM_STEREO;
    int _frequency = 0;
    float _duration = 0;
    std::queue<PcmData> _queue;
};
