#pragma once

#include <memory>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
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
     * @offset 0x41FA01
     */
    virtual void Update() override;

    /**
     * Shows the pressed button of a wait with its label in white for a frame, with the click sound.
     *
     * @param message                   Message of the button.
     */
    void waitButtonPressed(UIMessageType message);

 private:
    Duration hourglassLoopTimer;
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

/**
 * @return                              The rest screen. Should only be called when it's open.
 */
GUIWindow_Rest *restMenu();

enum class RestType {
    REST_NONE = 0,
    REST_WAIT = 1,
    REST_HEAL = 2
};
using enum RestType;

extern std::shared_ptr<GraphicsImage> rest_ui_sky_frame_current;

extern int foodRequiredToRest;
extern Duration remainingRestTime;
extern RestType currentRestType;
