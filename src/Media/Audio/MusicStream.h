#pragma once

#include <memory>

#include "Library/Pcm/PcmData.h"

#include "Utility/Memory/Blob.h"

class AudioContext;
class AudioDecoder;
class AudioSource;

/**
 * Music track that plays over and over. It's decoded a few seconds ahead of what's playing, in `update()`.
 */
class MusicStream {
 public:
    /**
     * @param context                   Context that `source` belongs to, must outlive the stream.
     * @param source                    Source to play the track with, with an empty queue.
     * @param decoder                   Decoder of the track.
     */
    MusicStream(AudioContext *context, std::unique_ptr<AudioSource> source, std::unique_ptr<AudioDecoder> decoder);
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
    [[nodiscard]] bool isPlaying() const;

    /**
     * Decodes more of the track if it's playing. When the decoded part runs out, music is silent until the next call.
     * If the source doesn't start or the track stops decoding, the stream gives up until the next `play()`.
     */
    void update();

 private:
    [[nodiscard]] PcmData decodeNext();

 private:
    AudioContext *_context = nullptr;
    std::unique_ptr<AudioSource> _source;
    std::unique_ptr<AudioDecoder> _decoder;
    bool _shouldPlay = false;
};
