#pragma once

#include "GUI/Widgets/CanvasPanel.h"

/**
 * Party creation's 640x480 screen. Left and right that take the focus to the same stat of the character beside play
 * the sound of picking a character.
 */
class PartyCreationScreen : public CanvasPanel {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;
};
