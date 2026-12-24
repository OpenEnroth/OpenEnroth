#pragma once

#include <string>

#include "GUI/UI/PopupBox.h"
#include "GUI/Widgets/Label.h"

/**
 * Popup with a text in the Lucida font centered in it, like vanilla's message boxes. The box is as tall as the text
 * needs, and at least 64 art pixels.
 */
class ParchmentBox : public PopupBox {
 public:
    ParchmentBox();
    virtual ~ParchmentBox() override;

    /**
     * @param text                      Text of the box.
     * @param width                     Width of the box in art pixels.
     */
    void setText(std::string text, int width);

    virtual void paint(Renderer *renderer) override;

 private:
    Label _text;
};

/**
 * Shows a message box over what is drawn, for the frame being drawn. Like vanilla's, the box moves into the screen as
 * if it were as tall as `area`, and then is as tall as its text needs.
 *
 * @param area                          Where vanilla puts the box, in art pixels.
 * @param text                          Text of the box.
 */
void showMessageBox(const Recti &area, std::string text);
