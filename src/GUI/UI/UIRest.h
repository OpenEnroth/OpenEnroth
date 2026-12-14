#pragma once

#include <memory>
#include <string_view>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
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

    /**
     * Shows the pressed exit button for a frame, and closes the screen after it.
     */
    void exitButtonPressed();

 private:
    /**
     * Draws a button's label centered in a rectangle.
     *
     * @param rect                      Rectangle in vanilla coordinates.
     * @param text                      Label.
     * @param pressed                   Whether the button is drawn pressed, which shows the label in white.
     */
    void drawLabel(const Recti &rect, std::string_view text, bool pressed);

 private:
    Duration hourglassLoopTimer;
    UIMessageType _pendingMessage = UIMSG_0; // Posted once the pressed button is drawn.
    Picture _sky;
    Picture _hourglass;
    Button _restAndHeal;
    Button _waitUntilDawn;
    Button _wait1Hour;
    Button _wait5Minutes;
    Button _exit;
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
