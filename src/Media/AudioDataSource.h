#pragma once

#include <memory>

#include "Library/Pcm/PcmData.h"

class IAudioDataSource {
 public:
    IAudioDataSource() {}
    virtual ~IAudioDataSource() {}

    virtual bool Open() = 0;
    virtual void Close() = 0;

    /**
     * @return                          Next chunk of decoded audio, or an empty `PcmData` at the end. All chunks have the
     *                                  same bitness, channels and frequency.
     */
    virtual PcmData GetNextBuffer() = 0;
    virtual float GetDuration() = 0;
};
typedef std::shared_ptr<IAudioDataSource> PAudioDataSource;
