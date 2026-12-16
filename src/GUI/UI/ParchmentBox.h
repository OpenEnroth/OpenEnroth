#pragma once

#include <string>

#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Panel.h"

/**
 * Box of parchment in a border, like vanilla's message boxes, with a text in the Lucida font centered in it. The box is
 * as tall as the text needs, and at least 64 units.
 */
class ParchmentBox : public CanvasPanel {
 public:
    ParchmentBox();
    virtual ~ParchmentBox() override;

    /**
     * @param text                      Text of the box.
     * @param width                     Width of the box in units.
     */
    void setText(std::string text, int width);

    virtual void paint() override;

 protected:
    virtual void paintBackground() override;

 private:
    Label _text;
};
