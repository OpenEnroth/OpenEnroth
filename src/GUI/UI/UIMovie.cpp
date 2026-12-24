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

#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIPainting.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"
#include "Media/Movie.h"

bool MovieWindow::SkipArea::keyPressEvent(const PlatformKeyEvent *event) {
    if (!event->isAutoRepeat)
        _window->finish();
    return true;
}

bool MovieWindow::SkipArea::mousePressEvent(const PlatformMouseEvent *event) {
    _window->finish();
    return true;
}

MovieWindow::MovieWindow(std::unique_ptr<IMovie> movie) :
    GUIWindow(WINDOW_MOVIE, {0, 0}, render->GetRenderDimensions()), _movie(std::move(movie)) {
    showAsRootPage();
    page()->addChild(&_skipArea, 0, 0);
    _skipArea.setFocus();

    _wasGamePaused = gameTimer->isPaused();
    gameTimer->setPaused(true);
    pAudioPlayer->pauseLooping();
    pAudioPlayer->MusicPause();
    _previousScreenType = current_screen_type;
    current_screen_type = SCREEN_VIDEO;

    _movie->Play();
    _frameTimer.timeout().connect(this, [this] {
        if (_movie->decodeFrame())
            finish();
    });
    _frameTimer.start(0_ticks, 0_ticks); // Every frame.
}

MovieWindow::~MovieWindow() {
    if (current_screen_type == SCREEN_VIDEO) // A handler that opened the window can go on and close the screen under it.
        current_screen_type = _previousScreenType;
    gameTimer->setPaused(_wasGamePaused);
}

void MovieWindow::paint(Renderer *renderer) {
    if (GraphicsImage *frame = _movie->frame())
        renderer->DrawPainting(frame, placePainting(gui()->uiTransform(), frame->size()).rect);
}

void MovieWindow::finish() {
    page()->setEnabled(false);
    _frameTimer.stop();
    _finished.emit();
}

WindowPtr<MovieWindow> openMovie(std::string_view name) {
    if (engine->callObserver)
        engine->callObserver->notify(CALL_PLAY_MOVIE, std::string(name));
    if (engine->config->debug.NoVideo.value())
        return nullptr;
    std::unique_ptr<IMovie> movie = pMediaPlayer->loadFullScreenMovie(name);
    return movie ? std::make_unique<MovieWindow>(std::move(movie)) : nullptr;
}

bool playMovie(std::string_view name, std::function<void()> whenOver) {
    assert(!pMovieWindow);
    pMovieWindow = openMovie(name);
    if (!pMovieWindow)
        return false;

    pMovieWindow->finished().connect(pMovieWindow.get(), [whenOver = std::move(whenOver)] {
        gui()->post([whenOver] {
            pMovieWindow = nullptr;
            if (!window_SpeakInHouse) {
                pAudioPlayer->MusicResume();
                pAudioPlayer->resumeSounds();
            }
            if (whenOver)
                whenOver();
        });
    });
    return true;
}
