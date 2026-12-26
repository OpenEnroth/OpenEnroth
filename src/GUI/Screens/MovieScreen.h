#pragma once

#include <functional>
#include <memory>
#include <string_view>

#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/FullScreenImageWidget.h"
#include "GUI/Widgets/MovieSkipWidget.h"

#include "Library/Signals/Signal.h"

#include "Screen.h"
#include "ScreenDeleter.h"

class IMovie;

/**
 * Movie that fills the interface until it's over, or until a key or a mouse button skips it. The game's clock, the
 * music and the looping sounds stop for it.
 */
class MovieScreen : public Screen {
 public:
    /**
     * @param movie                     Movie to show, see `MPlayer::loadFullScreenMovie()`.
     */
    explicit MovieScreen(std::unique_ptr<IMovie> movie);
    virtual ~MovieScreen() override;

    virtual void close() override;

    /**
     * @return                          Signal emitted once, when the movie is over or skipped. The screen doesn't close
     *                                  itself.
     */
    [[nodiscard]] SignalView<> &finished() {
        return _finished;
    }

 private:
    void finish();

 private:
    std::unique_ptr<IMovie> _movie;
    FullScreenImageWidget _picture;
    MovieSkipWidget _skip;
    GuiTimer _frameTimer{page()};
    bool _wasGamePaused = false;
    Signal<> _finished;
};

/**
 * @param name                          Name of the movie, without an extension.
 * @return                              Screen that plays the movie, or null when there's no such movie or the config
 *                                      turns movies off.
 */
[[nodiscard]] ScreenPtr<MovieScreen> openMovie(std::string_view name);

/**
 * Plays a movie over the running game, which waits for it, see `pMovieWindow`. The music and the looping sounds go on
 * afterwards, except in a house, which has its own.
 *
 * @param name                          Name of the movie, without an extension.
 * @param whenOver                      Called when the movie is over or skipped and its screen is closed.
 * @return                              Whether the movie plays. If not, `whenOver` isn't called.
 */
bool playMovie(std::string_view name, std::function<void()> whenOver = {});
