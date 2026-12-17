#pragma once

#include <memory>
#include <string>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Panel.h"

#include "Library/Color/Color.h"

class GUIFont;

/**
 * The credits: the main menu's painting filling the interface's area, and the text scrolling up at the interface scale
 * over the part of the painting that vanilla shows it in, drawn through the fonts.
 */
class GUICredits : public GUIWindow {
 public:
    GUICredits();
    virtual ~GUICredits();

    virtual void Update() override;
    virtual Gui *gui() override;

 private:
    /**
     * Tree of the credits, whose only widget is the column the text scrolls in.
     */
    class CreditsGui : public Gui {
     public:
        explicit CreditsGui(GUICredits *credits);

     protected:
        virtual void prepareLayout(Sizei size) override;

     private:
        GUICredits *_credits = nullptr;
    };

    struct Line {
        GUIFont *font = nullptr;
        Color color;
        std::string text;
        int y = 0; // From the top of the text, which starts a column's height below the column's top.
    };

    std::unique_ptr<GUIFont> _fontQuick;
    std::unique_ptr<GUIFont> _fontCChar;
    std::shared_ptr<GraphicsImage> _mm6TitleTexture;
    std::vector<Line> _lines;
    int _height = 0; // How far the text scrolls before the credits end.
    float _moveY = 0;
    CanvasPanel _column;
    std::unique_ptr<CreditsGui> _gui;
};
