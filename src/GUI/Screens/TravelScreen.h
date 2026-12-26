#pragma once

#include "TransitionScreen.h"

class TravelScreen : public TransitionScreen {
 public:
    TravelScreen();
    virtual ~TravelScreen() override = default;

    /**
     * Stays where the party is, inside the map's bounds. Closes the screen.
     */
    virtual void escape() override;

 private:
    virtual void confirm() override;
};
