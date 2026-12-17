#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Color/Color.h"

class GUIFont;

/**
 * Text of the credits, each line centered in its font, scrolling up through the widget's rectangle and cut at its
 * edges. Lines that start with `_` are headings, in `headingFont`.
 */
class CreditsText : public Widget {
 public:
    /**
     * @param font                      Font of the names.
     * @param headingFont               Font of the headings.
     * @param text                      Text of the credits.
     * @param size                      Size of the widget, the text starts just below it.
     */
    CreditsText(GUIFont *font, GUIFont *headingFont, std::string_view text, Sizei size);
    virtual ~CreditsText() override;

    /**
     * @param units                     How far to move the text up.
     * @return                          Whether the text has scrolled a widget's height past its end, where vanilla
     *                                  ends the credits.
     */
    bool scroll(float units);

    virtual void paint() override;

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

/**
 * The credits: the main menu's painting filling the interface's area, and the text scrolling up at the interface scale
 * over the part of the painting that vanilla shows it in.
 */
class GUICredits : public GUIWindow {
 public:
    GUICredits();
    virtual ~GUICredits();

    virtual void Update() override;
    virtual Gui *gui() override;

 private:
    /**
     * Tree of the credits, whose only widget is the text.
     */
    class CreditsGui : public Gui {
     public:
        explicit CreditsGui(GUICredits *credits);

     protected:
        virtual void prepareLayout(Sizei size) override;

     private:
        GUICredits *_credits = nullptr;
    };

    std::unique_ptr<GUIFont> _fontQuick;
    std::unique_ptr<GUIFont> _fontCChar;
    std::shared_ptr<GraphicsImage> _mm6TitleTexture;
    std::unique_ptr<CreditsText> _text;
    std::unique_ptr<CreditsGui> _gui;
};
