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
 * Opens the rest screen, or says why the party can't rest here. Clears the message queue and closes the targeted spell
 * window. Away from the game screen it only clears the queue.
 */
void openRest();

/**
 * Heals the party for food and starts its eight hours of sleep. If monsters come, about an hour passes instead, one
 * character wakes up and the rest screen closes. Reports an error if the party already rests or waits, or if it's short
 * of food.
 */
void startRestAndHeal();

/**
 * Starts to pass time without healing. Reports an error if the party is asleep.
 *
 * @param button                        Button of the rest screen to draw pressed.
 * @param label                         Text on that button.
 * @param duration                      How long to wait.
 */
void startWait(GUIButton *button, LstrId label, Duration duration);
