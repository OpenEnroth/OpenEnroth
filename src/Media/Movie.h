#pragma once

#include <string>
#include <memory>

#include "Utility/Memory/Blob.h"

class GraphicsImage;

class IMovie {
 public:
    IMovie() {}
    virtual ~IMovie() {}

    virtual unsigned int GetWidth() const = 0;
    virtual unsigned int GetHeight() const = 0;

    virtual void Play() = 0;
    virtual bool Stop() = 0;
    virtual bool IsPlaying() const = 0;
    virtual Blob GetFrame() = 0;
    virtual std::string GetFormat() = 0;
    virtual void PlayBink() = 0;

    virtual bool prepare() = 0;

    /**
     * Decodes the next frame of a movie that `prepare()` prepared, once it's due.
     *
     * @return                          Whether the movie is over.
     */
    virtual bool decodeFrame() = 0;

    /**
     * @return                          Frame that `decodeFrame()` decoded last, or null before the first one.
     */
    [[nodiscard]] virtual GraphicsImage *frame() const = 0;
};
typedef std::shared_ptr<IMovie> PMovie;
