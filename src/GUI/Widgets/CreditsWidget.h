#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "GUI/Toolkit/Widget.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Size.h"

class GUIFont;

/**
 * Text of the credits, each line centered in its font, scrolling up through the widget's rectangle and cut at its
 * edges. Lines that start with `_` are headings, in `headingFont`.
 */
class CreditsWidget : public Widget {
 public:
    /**
     * @param font                      Font of the names.
     * @param headingFont               Font of the headings.
     * @param text                      Text of the credits.
     * @param size                      Size of the widget in art pixels, the text starts just below it.
     */
    CreditsWidget(GUIFont *font, GUIFont *headingFont, std::string_view text, Sizei size);
    virtual ~CreditsWidget() override;

    /**
     * @param distance                  How far to move the text up, in art pixels.
     * @return                          Whether the text has scrolled a widget's height past its end, where vanilla
     *                                  ends the credits.
     */
    bool scroll(float distance);

    virtual void paint(Renderer *renderer) override;

 private:
    struct Line {
        GUIFont *font = nullptr;
        Color color;
        std::string text;
        int y = 0; // From the widget's top before it scrolls.
    };

    std::vector<Line> _lines;
    int _height = 0; // How far the text scrolls before the credits end.
    float _scroll = 0;
};
