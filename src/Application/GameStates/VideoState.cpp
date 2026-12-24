#include "VideoState.h"

#include <Engine/Engine.h>
#include <Engine/EngineGlobals.h>
#include <Engine/Timer.h>
#include <Engine/Graphics/Image.h>
#include <Engine/Graphics/Renderer/Renderer.h>
#include <Media/Audio/AudioPlayer.h>
#include <Media/MediaPlayer.h>

#include <GUI/UI/UIPainting.h>

#include <memory>

/**
 * Window of a movie, which fills the interface's area.
 */
class MovieWindow : public GUIWindow {
 public:
    /**
     * @param movie                     Movie to show, which has to outlive the window.
     */
    explicit MovieWindow(const IMovie *movie) : GUIWindow(WINDOW_MOVIE, {0, 0}, render->GetRenderDimensions()), _movie(movie) {}

    virtual void paint(Renderer *renderer) override {
        if (GraphicsImage *frame = _movie->frame())
            render->DrawPainting(frame, placePainting(render->uiTransform(), frame->size()).rect);
    }

 private:
    const IMovie *_movie = nullptr;
};

VideoState::VideoState(VideoState::Type type, std::string_view videoFileName) : _type(type), _videoFileName(videoFileName) {
}

VideoState::~VideoState() = default;

FsmAction VideoState::enter() {
    _skipVideo = false;
    _previousScreenType = current_screen_type;

    if (engine->config->debug.NoVideo.value() ||
        (engine->config->debug.NoIntro.value() && _type == Type::VIDEO_INTRO) ||
        (engine->config->debug.NoLogo.value() && _type == Type::VIDEO_LOGO)) {
        return FsmAction::transition("videoEnd");
    }

    _movie = pMediaPlayer->loadFullScreenMovie(_videoFileName.c_str());
    if (!_movie)
        return FsmAction::transition("videoEnd");

    // Stop the game timer and audio before playing a video
    gameTimer->setPaused(true);
    pAudioPlayer->pauseLooping();
    pAudioPlayer->MusicPause();

    // Also hide the mouse cursor
    platform->setCursorShown(false);

    // Wish we could get rid of this type of screen states
    current_screen_type = SCREEN_VIDEO;

    // Actually, calling Play() does not play something but just setup some internal flags.
    _movie->Play();
    _window = std::make_unique<MovieWindow>(_movie.get());
    return FsmAction::none();
}

FsmAction VideoState::update() {
    if (!_movie || _skipVideo)
        return FsmAction::transition("videoEnd");

    bool isOver = _movie->decodeFrame();
    if (isOver)
        return FsmAction::transition("videoEnd");

    return FsmAction::none();
}

void VideoState::exit() {
    _window.reset();
    _movie.reset();
    // restore the screen type that was set before the video started
    current_screen_type = _previousScreenType;
    platform->setCursorShown(true);
}

bool VideoState::mousePressEvent(const PlatformMouseEvent *event) {
    // We skip the video if we press any mouse button
    _skipVideo = true;
    return true;
}

bool VideoState::keyPressEvent(const PlatformKeyEvent *event) {
    // We skip the video if we press any key button
    if (!event->isAutoRepeat) {
        _skipVideo = true;
        return true;
    }
    return false;
}
