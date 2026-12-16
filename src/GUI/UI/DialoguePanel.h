#pragma once

#include <string>

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Panel.h"

/**
 * What an NPC says, on a strip of leather along the bottom of a 460 by 344 view panel, as tall as the text. Text
 * that doesn't fit in the small font is set in the big one. An empty text shows nothing.
 */
class DialoguePanel : public CanvasPanel {
 public:
    DialoguePanel();
    virtual ~DialoguePanel() override;

    void setText(std::string text);

 protected:
    virtual void paintBackground() override;

 private:
    int _height = 0; // Height of the strip in units.
    Label _text;
};
