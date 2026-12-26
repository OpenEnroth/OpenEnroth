#pragma once

#include <string>

#include "GUI/UI/Popups/Popup.h"

/**
 * Popup with a text in the Lucida font centered in it, like vanilla's message boxes.
 */
class MessagePopup : public Popup {
 public:
    /**
     * @param placement                 See `Popup::Popup()`.
     */
    explicit MessagePopup(PopupPlacement placement = POPUP_BELOW_MOUSE);
    virtual ~MessagePopup() override;

    /**
     * @param text                      Text of the box.
     * @param width                     Width of the box in art pixels.
     */
    void setText(std::string text, int width);

    virtual void paint(Renderer *renderer) override;

 private:
    Label *_text;
};
