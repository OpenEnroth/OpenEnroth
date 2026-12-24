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

    virtual PcmData GetNextBuffer() override;

    virtual float GetDuration() override;

 private:
    bool decodeNextPacket();

 protected:
    AVFormatContext *pFormatContext = nullptr;
    int iStreamIndex = 0;
    AVCodecContext *pCodecContext = nullptr;
    SwrContext *pConverter = nullptr;
    bool bOpened = false;
    std::queue<PcmData> queue;

    float _savedDuration = 0;

 private:
    PcmChannels _channels = PCM_STEREO;
    int _frequency = 0;
};
