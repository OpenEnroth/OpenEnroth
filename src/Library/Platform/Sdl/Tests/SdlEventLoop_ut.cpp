#include <SDL3/SDL.h>

#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Platform/Interface/PlatformEventHandler.h"
#include "Library/Platform/Sdl/SdlEventLoop.h"
#include "Library/Platform/Sdl/SdlPlatformSharedState.h"
#include "Library/Platform/Sdl/SdlWindow.h"

class RecordingEventHandler : public PlatformEventHandler {
 public:
    std::vector<PlatformEventType> mouseEvents;
    std::vector<bool> doubleClicks; // One per press.
    std::vector<Pointi> wheelDeltas;

 protected:
    virtual void mouseMoveEvent(const PlatformMouseEvent *event) override {
        mouseEvents.push_back(event->type);
    }

    virtual void mousePressEvent(const PlatformMouseEvent *event) override {
        mouseEvents.push_back(event->type);
        doubleClicks.push_back(event->isDoubleClick);
    }

    virtual void mouseReleaseEvent(const PlatformMouseEvent *event) override {
        mouseEvents.push_back(event->type);
    }

    virtual void wheelEvent(const PlatformWheelEvent *event) override {
        wheelDeltas.push_back(event->angleDelta);
    }
};

class SdlEventLoopTest : public testing::Test {
 protected:
    virtual void SetUp() override {
        ASSERT_TRUE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE)); // Needs no display.
        ASSERT_TRUE(SDL_Init(SDL_INIT_VIDEO)) << SDL_GetError();

        SDL_Window *window = SDL_CreateWindow("", 640, 480, 0);
        ASSERT_NE(window, nullptr) << SDL_GetError();
        _window = std::make_unique<SdlWindow>(&_state, window, SDL_GetWindowID(window));
        _state.registerWindow(_window.get());
        _eventLoop = std::make_unique<SdlEventLoop>(&_state);
    }

    virtual void TearDown() override {
        _eventLoop.reset();
        _window.reset();
        SDL_Quit(); // Resets the hints too.
    }

    void pushButton(SDL_EventType type, int clicks) {
        SDL_Event event = {};
        event.type = type;
        event.button.windowID = _window->id();
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = clicks;
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    void pushMotion() {
        SDL_Event event = {};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = _window->id();
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    void pushFinger(SDL_EventType type) {
        SDL_Event event = {};
        event.type = type;
        event.tfinger.windowID = _window->id();
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    void pushWheel(float x, float y) {
        SDL_Event event = {};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID = _window->id();
        event.wheel.x = x;
        event.wheel.y = y;
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    SdlPlatformSharedState _state;
    std::unique_ptr<SdlWindow> _window;
    std::unique_ptr<SdlEventLoop> _eventLoop;
    RecordingEventHandler _handler;
};

UNIT_TEST_FIXTURE(SdlEventLoopTest, TouchIsOneClick) {
    // A touch should press and release the mouse button once, though SDL sends it as both mouse and finger events.
    pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, 1);
    pushFinger(SDL_EVENT_FINGER_DOWN);
    pushMotion();
    pushFinger(SDL_EVENT_FINGER_MOTION);
    pushButton(SDL_EVENT_MOUSE_BUTTON_UP, 1);
    pushFinger(SDL_EVENT_FINGER_UP);
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.mouseEvents, std::vector({EVENT_MOUSE_BUTTON_PRESS, EVENT_MOUSE_MOVE, EVENT_MOUSE_BUTTON_RELEASE}));
}

UNIT_TEST_FIXTURE(SdlEventLoopTest, EverySecondClickIsDouble) {
    // Clicks should be counted from 1, and every second one should be a double click.
    for (int clicks : {1, 2, 3, 4}) {
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, clicks);
        pushButton(SDL_EVENT_MOUSE_BUTTON_UP, clicks);
    }
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.doubleClicks, std::vector({false, true, false, true}));
}

UNIT_TEST_FIXTURE(SdlEventLoopTest, WheelDeltaIsInEighthsOfDegree) {
    // A wheel notch should be 120 eighths of a degree, and a fraction of a notch shouldn't be lost.
    pushWheel(0, 1);
    pushWheel(-1, 0);
    pushWheel(0, 0.25f);
    pushWheel(0, -0.33f);
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.wheelDeltas, std::vector({Pointi(0, 120), Pointi(-120, 0), Pointi(0, 30), Pointi(0, -40)}));
}
