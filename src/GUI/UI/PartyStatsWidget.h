#pragma once

#include "GUI/Widgets/ListWidget.h"

/**
 * The stats of the characters in party creation, side by side. Left and right select another character with the sound of
 * a click on it.
 */
class PartyStatsWidget : public ListWidget {
 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
};
