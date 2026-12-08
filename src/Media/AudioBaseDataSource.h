#pragma once

#include <queue>
#include <deque>
#include <memory>

#include "AudioDataSource.h"

struct AVFormatContext;
struct AVCodecContext;
struct SwrContext;

class AudioBaseDataSource : public IAudioDataSource {
 public:
    AudioBaseDataSource();
    virtual ~AudioBaseDataSource() { Close(); }

    virtual bool Open() override;
    virtual void Close() override;

    virtual size_t GetSampleRate() override;
    virtual size_t GetChannelCount() override;
    virtual Blob GetNextBuffer() override;

    virtual float GetDuration() override;

 private:
    /**
     * Reads the next packet and queues the audio it decodes to. A packet from another stream, or one the decoder
     * rejects, queues nothing.
     *
     * @return                          Whether a packet was read, `false` at the end of the stream.
     */
    bool decodeNextPacket();

 protected:
    AVFormatContext *pFormatContext = nullptr;
    int iStreamIndex = 0;
    AVCodecContext *pCodecContext = nullptr;
    SwrContext *pConverter = nullptr;
    bool bOpened = false;
    std::queue<Blob> queue;

    float _savedDuration = 0;
};
