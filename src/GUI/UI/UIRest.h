#pragma once

#include <memory>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/GuiTimer.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

#include "Core/Time/Time.h"

/**
 * The rest screen over the 3D view, with the sky, the hourglass and the time.
 */
class GUIWindow_Rest : public GameScreenOverlay {
 public:
    /**
     * @offset 0x41F6C1
     */
    GUIWindow_Rest();
    virtual ~GUIWindow_Rest() override;

    /**
     * Hides the world around the rest screen, for a rest in a room.
     *
     * @param backdrop                  Picture of the room that shows there instead, or null for black.
     */
    void setBackdrop(std::shared_ptr<GraphicsImage> backdrop);

    [[nodiscard]] virtual GraphicsImage *viewBackdrop() override {
        return _backdrop.get();
    }

    /**
     * @offset 0x41FA01
     */
    virtual void updateWidgets() override;

    /**
     * Closes the rest screen. A rest that's in progress passes the rest of its time at once.
     */
    virtual void escape() override;

 private:
    /**
     * Starts a wait, or refuses it while the party rests and heals.
     *
     * @param button                    Button of the wait, shown pressed if the wait starts.
     * @param duration                  How long the party waits.
     */
    void startWait(Button &button, Duration duration);

    /**
     * Calls `passFrame()` once the clicks of this frame are handled, which can start a rest.
     */
    void passFrameAfterInput();

    /**
     * Passes a frame of the rest in progress. Closes the screen once a heal is done, or once nobody is alive.
     */
    void passFrame();

    /**
     * Shows the sky of the party's time.
     *
     * @offset 0x41F54A
     */
    void showSky();

 private:
    std::shared_ptr<GraphicsImage> _backdrop;
    Duration _openTime; // Of `animTimer`.
    GuiTimer _frameTimer;
    Picture _sky;
    Picture _hourglass;
    Button _restAndHeal;
    Button _waitUntilDawn;
    Button _wait1Hour;
    Button _wait5Minutes;
    Button _exit;
    Label _restAndHealLabel;
    Label _foodLabel;
    Label _waitWithoutHealingLabel;
    Label _timeLabel;
    Label _dayLabel;
    Label _monthLabel;
    Label _yearLabel;
    Label _dayValue;
    Label _monthValue;
    Label _yearValue;
};

enum class RestType {
    REST_NONE = 0,
    REST_WAIT = 1,
    REST_HEAL = 2
};
using enum RestType;

extern int foodRequiredToRest;
extern Duration remainingRestTime;
extern RestType currentRestType;
