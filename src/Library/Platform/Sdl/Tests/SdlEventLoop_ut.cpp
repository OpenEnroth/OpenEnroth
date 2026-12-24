#include <SDL3/SDL.h>

#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Platform/Interface/PlatformEventHandler.h"
#include "Library/Platform/Sdl/SdlEventLoop.h"
#include "Library/Platform/Sdl/SdlPlatformSharedState.h"
#include "Library/Platform/Sdl/SdlWindow.h"

static constexpr SDL_MouseID ORDINARY_MOUSE = 0; // SDL gives ids to mice only in relative mode.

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

    void pushMotion(SDL_MouseID mouse, float x, float y) {
        SDL_Event event = {};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = _window->id();
        event.motion.which = mouse;
        event.motion.x = x;
        event.motion.y = y;
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    void pushButton(SDL_EventType type, SDL_MouseID mouse, float x, float y, int clicks) {
        SDL_Event event = {};
        event.type = type;
        event.button.windowID = _window->id();
        event.button.which = mouse;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.clicks = clicks;
        event.button.x = x;
        event.button.y = y;
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    void pushClick(SDL_MouseID mouse, float x, float y, int clicks) {
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, mouse, x, y, clicks);
        pushButton(SDL_EVENT_MOUSE_BUTTON_UP, mouse, x, y, clicks);
    }

    void pushFinger(SDL_EventType type, float x, float y) {
        SDL_Event event = {};
        event.type = type;
        event.tfinger.windowID = _window->id();
        event.tfinger.touchID = 1;
        event.tfinger.fingerID = 1;
        event.tfinger.x = x / 640; // Finger positions are fractions of the window size.
        event.tfinger.y = y / 480;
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
    pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_TOUCH_MOUSEID, 100, 100, 1);
    pushFinger(SDL_EVENT_FINGER_DOWN, 100, 100);
    pushMotion(SDL_TOUCH_MOUSEID, 120, 100);
    pushFinger(SDL_EVENT_FINGER_MOTION, 120, 100);
    pushButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_TOUCH_MOUSEID, 120, 100, 1);
    pushFinger(SDL_EVENT_FINGER_UP, 120, 100);
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.mouseEvents, std::vector({EVENT_MOUSE_BUTTON_PRESS, EVENT_MOUSE_MOVE, EVENT_MOUSE_BUTTON_RELEASE}));
}

UNIT_TEST_FIXTURE(SdlEventLoopTest, EverySecondClickIsDouble) {
    // Clicks should be counted from 1, and every second one should be a double click.
    for (int clicks : {1, 2, 3, 4})
        pushClick(ORDINARY_MOUSE, 100, 100, clicks);
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.doubleClicks, std::vector({false, true, false, true}));
}

UNIT_TEST_FIXTURE(SdlEventLoopTest, DistantTouchesAreNotDoubleClick) {
    // Two quick touches should be a double click only when they land close to each other.
    pushClick(SDL_TOUCH_MOUSEID, 100, 100, 1);
    pushClick(SDL_TOUCH_MOUSEID, 100, 200, 2); // Too far down.
    pushClick(SDL_TOUCH_MOUSEID, 110, 190, 3);
    pushClick(SDL_TOUCH_MOUSEID, 110, 190, 4); // The third one in a row.
    _eventLoop->processMessages(&_handler);

    EXPECT_EQ(_handler.doubleClicks, std::vector({false, false, true, false}));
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
