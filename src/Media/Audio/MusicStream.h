#pragma once

#include <memory>

#include "Media/AudioDataSource.h"

#include "Utility/Memory/Blob.h"

class AudioContext;
class AudioSource;

/**
 * Music track that plays over and over. It's decoded a few seconds ahead of what's playing, in `update()`.
 */
class MusicStream {
 public:
    MusicStream(AudioContext *context, std::unique_ptr<AudioSource> source, PAudioDataSource dataSource);
    ~MusicStream();

    /**
     * @param context                   Context to play the track through, must outlive the stream.
     * @param data                      Contents of the track's audio file.
     * @return                          New paused stream, or `nullptr` on error.
     */
    static std::unique_ptr<MusicStream> create(AudioContext *context, Blob data);

    void play();
    void pause();
    void setVolume(float volume);

    /**
     * Decodes more of the track if it's playing. When the decoded part runs out, music is silent until the next call.
     */
    void update();

 private:
    [[nodiscard]] PcmData decodeNext();

 private:
    AudioContext *_context = nullptr;
    std::unique_ptr<AudioSource> _source;
    PAudioDataSource _dataSource;
    bool _playing = false;
};
