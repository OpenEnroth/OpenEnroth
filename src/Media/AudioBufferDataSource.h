#pragma once

#include <memory>

#include "AudioBaseDataSource.h"
#include "FFmpegBlobIoContext.h"

class AudioBufferDataSource : public AudioBaseDataSource {
 public:
    explicit AudioBufferDataSource(Blob buffer);
    virtual ~AudioBufferDataSource() = default;

    virtual bool Open() override;

 private:
    Blob _blob;
    FFmpegBlobIoContext _ioContext;
};

PAudioDataSource CreateAudioBufferDataSource(Blob buffer);

/**
 * @param source                        Closed audio data source.
 * @return                              All the audio that decodes from `source`, or an empty `PcmData` if it doesn't open
 *                                      or there is none.
 */
PcmData decodeAudio(IAudioDataSource *source);
