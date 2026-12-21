#pragma once

#include <memory>

#include "Media/AudioDataSource.h"

class AudioBuffer;
class AudioContext;

/**
 * Sound effect data source that decodes the whole sound into an `AudioContext` buffer on the first `Open()` call,
 * and keeps the buffer for the calls after it.
 */
class ContextAudioDataSource : public IAudioDataSource {
 public:
    ContextAudioDataSource(AudioContext *context, PAudioDataSource baseDataSource);
    virtual ~ContextAudioDataSource() override;

    virtual bool Open() override;
    virtual void Close() override;

    virtual size_t GetSampleRate() override;
    virtual size_t GetChannelCount() override;
    virtual Blob GetNextBuffer() override;
    virtual float GetDuration() override;

    /**
     * @return                          Buffer with the decoded sound, or `nullptr` if `Open()` hasn't succeeded yet.
     */
    [[nodiscard]] const std::shared_ptr<AudioBuffer> &buffer() const {
        return _buffer;
    }

 private:
    AudioContext *_context = nullptr;
    PAudioDataSource _baseDataSource;
    std::shared_ptr<AudioBuffer> _buffer;
};
