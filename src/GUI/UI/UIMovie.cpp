#include "UIMovie.h"

#include <cassert>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIPainting.h"
#include "GUI/Widgets/Gui.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"
#include "Media/Movie.h"

bool MovieScreen::SkipArea::keyPressEvent(const PlatformKeyEvent *event) {
    if (!event->isAutoRepeat)
        _screen->finish();
    return true;
}

bool MovieScreen::SkipArea::mousePressEvent(const PlatformMouseEvent *event) {
    _screen->finish();
    return true;
}

MovieScreen::MovieScreen(std::unique_ptr<IMovie> movie) :
    _movie(std::move(movie)) {
    setShowsCursor(false);
    showAsRootPage();
    page()->addChild(&_skipArea, 0, 0);
    _skipArea.setFocus();

    _wasGamePaused = gameTimer->isPaused();
    gameTimer->setPaused(true);
    pAudioPlayer->pauseLooping();
    pAudioPlayer->MusicPause();
    setScreenType(SCREEN_VIDEO);

    _movie->Play();
    _frameTimer.timeout().connect(this, [this] {
        if (_movie->decodeFrame())
            finish();
    });
    _frameTimer.start(0_ticks, 0_ticks); // Every frame.
}

MovieScreen::~MovieScreen() = default;

void MovieScreen::close() {
    Screen::close();
    gameTimer->setPaused(_wasGamePaused);
}

void MovieScreen::paint(Renderer *renderer) {
    if (GraphicsImage *frame = _movie->frame())
        renderer->DrawPainting(frame, placePainting(page()->rect(), frame->size()).rect);
}

void MovieScreen::finish() {
    page()->setEnabled(false);
    _frameTimer.stop();
    _finished.emit();
}

ScreenPtr<MovieScreen> openMovie(std::string_view name) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_PLAY_MOVIE, std::string(name));
    if (engine->config->debug.NoVideo.value())
        return nullptr;
    std::unique_ptr<IMovie> movie = pMediaPlayer->loadFullScreenMovie(name);
    return movie ? std::make_unique<MovieScreen>(std::move(movie)) : nullptr;
}

bool playMovie(std::string_view name, std::function<void()> whenOver) {
    assert(!pMovieWindow);
    pMovieWindow = openMovie(name);
    if (!pMovieWindow)
        return false;

    pMovieWindow->finished().connect(pMovieWindow.get(), [whenOver = std::move(whenOver)] {
        pMovieWindow = nullptr;
        if (!window_SpeakInHouse) {
            pAudioPlayer->MusicResume();
            pAudioPlayer->resumeSounds();
        }
        if (whenOver)
            whenOver();
    });
    return true;
}
