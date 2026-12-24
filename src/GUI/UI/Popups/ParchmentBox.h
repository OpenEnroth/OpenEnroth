#pragma once

#include <string>

#include "GUI/UI/Popups/PopupBox.h"

/**
 * Popup with a text in the Lucida font centered in it, like vanilla's message boxes.
 */
class ParchmentBox : public PopupBox {
 public:
    /**
     * @param placement                 See `PopupBox::PopupBox()`.
     */
    explicit ParchmentBox(PopupPlacement placement = POPUP_BELOW_MOUSE);
    virtual ~ParchmentBox() override;

    /**
     * @param text                      Text of the box.
     * @param width                     Width of the box in art pixels.
     */
    void setText(std::string text, int width);

    virtual void paint(Renderer *renderer) override;

 private:
    Label *_text;
};
