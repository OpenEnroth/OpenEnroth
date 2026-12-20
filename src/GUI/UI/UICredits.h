#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/GUIWindow.h"
#include "GUI/UI/CreditsText.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Color/Color.h"

class GUIFont;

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
