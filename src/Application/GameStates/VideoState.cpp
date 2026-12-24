#include "VideoState.h"

#include <Application/GameConfig.h>
#include <Engine/Engine.h>

VideoState::VideoState(VideoState::Type type, std::string_view videoFileName) : _type(type), _videoFileName(videoFileName) {
}

VideoState::~VideoState() = default;

FsmAction VideoState::enter() {
    if ((engine->config->debug.NoIntro.value() && _type == Type::VIDEO_INTRO) ||
        (engine->config->debug.NoLogo.value() && _type == Type::VIDEO_LOGO))
        return FsmAction::transition("videoEnd");

    _window = openMovie(_videoFileName);
    if (!_window)
        return FsmAction::transition("videoEnd");
    _window->finished().connect(this, [this] { requestTransition("videoEnd"); });
    return FsmAction::none();
}

FsmAction VideoState::update() {
    return FsmAction::none();
}

void VideoState::exit() {
    _window.reset();
}
