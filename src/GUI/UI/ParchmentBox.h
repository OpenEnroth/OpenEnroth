#pragma once

#include <string>

#include "GUI/UI/PopupBox.h"
#include "GUI/Widgets/Label.h"

/**
 * Popup with a text in the Lucida font centered in it, like vanilla's message boxes. The box is as tall as the text
 * needs, and at least 64 units.
 */
class ParchmentBox : public PopupBox {
 public:
    ParchmentBox();
    virtual ~ParchmentBox() override;

    /**
     * @param text                      Text of the box.
     * @param width                     Width of the box in units.
     */
    void setText(std::string text, int width);

    virtual void paint() override;

 private:
    Label _text;
};

/**
 * Shows a message box over what is drawn, for the frame being drawn.
 *
 * @param area                          Where vanilla puts the box. Its height is ignored, the box is as tall as the
 *                                      text needs.
 * @param text                          Text of the box.
 */
void showMessageBox(const Recti &area, std::string text);
