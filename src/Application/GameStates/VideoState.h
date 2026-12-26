#pragma once

#include <Library/Fsm/FsmState.h>
#include <GUI/Screens/MovieScreen.h>
#include <GUI/Screens/ScreenDeleter.h>

#include <string>

/**
 * Plays a movie, or passes on at once when the config turns it off or there's no such movie.
 */
class VideoState : public FsmState {
 public:
    enum class Type {
        VIDEO_LOGO, // Turned off by `debug.no_logo`.
        VIDEO_INTRO, // Turned off by `debug.no_intro`.
        VIDEO_STORY // Turned off only by `debug.no_video`, like all of them.
    };
    using enum Type;

    explicit VideoState(Type type, std::string_view videoFileName);
    virtual ~VideoState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    Type _type;
    std::string _videoFileName;
    ScreenPtr<MovieScreen> _screen;
};
