#pragma once

#include <memory>

#include "Engine/LocalizationEnums.h"

#include "GUI/GUIWindow.h"

#include "Core/Time/Time.h"

class GUIWindow_Rest : public GUIWindow {
 public:
    /**
     * @offset 0x41F6C1
     */
    GUIWindow_Rest();
    virtual ~GUIWindow_Rest() {}

    /**
     * @offset 0x41FA01
     */
    virtual void Update() override;

 private:
    Duration hourglassLoopTimer;
};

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

/**
 * Opens the rest screen, or says why the party can't rest here.
 */
void openRest();

/**
 * Starts the eight hours of sleep that heal the party and cost food, which monsters can interrupt.
 */
void startRestAndHeal();

/**
 * Starts to pass time without healing.
 *
 * @param button                        Button of the rest screen to show pressed.
 * @param hint                          Hint of the button.
 * @param duration                      How long to wait.
 */
void startWait(GUIButton *button, LstrId hint, Duration duration);
