#pragma once

#include <memory>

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
 * Opens the rest screen, or says why the party can't rest.
 */
void openRest();

/**
 * Puts the party to sleep for eight hours, or says why it can't sleep. If monsters come, the party wakes up early and
 * the rest screen closes.
 */
void startRestAndHeal();

void wait5Minutes();
void wait1Hour();
void waitTillDawn();
