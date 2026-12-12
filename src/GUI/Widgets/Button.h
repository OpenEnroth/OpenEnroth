#pragma once

#include <memory>

#include "Widget.h"

class GUIButton;
class GraphicsImage;

/**
 * Button of the resizable interface. Input goes through a legacy `GUIButton` that this widget moves to its own
 * rectangle, so clicks, hotkeys, hover text and tests that press buttons by id work as they do in vanilla screens.
 */
class Button : public Widget {
 public:
    Button() = default;
    explicit Button(GUIButton *button);

    [[nodiscard]] GUIButton *button() const {
        return _button;
    }

    /**
     * @param button                    Legacy button to drive. Its rectangle at this point is the one it gets back
     *                                  in `unplaced()`, and its size becomes the size of this widget.
     */
    void setButton(GUIButton *button);

    /**
     * @param image                     Image drawn over the button while the mouse is over it, or null for none.
     */
    void setHoverImage(std::shared_ptr<GraphicsImage> image);

    [[nodiscard]] bool isHovered() const;

    virtual void paint() override;
    virtual void placed() override;
    virtual void unplaced() override;

 private:
    GUIButton *_button = nullptr;
    Recti _legacyRect;
    std::shared_ptr<GraphicsImage> _hoverImage;
};
