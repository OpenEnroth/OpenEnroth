#pragma once

#include <memory>

#include "GUI/GUIWindow.h"
#include "GUI/UI/CreditsText.h"
#include "GUI/Widgets/Gui.h"

#include "Library/Signals/Signal.h"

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

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Emits `closeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal for the end of the text, emitted where the frame runs deferred calls.
     */
    [[nodiscard]] SignalView<> finished() {
        return _finished.view();
    }

    /**
     * @return                          Signal for Escape. Whoever shows the credits closes them.
     */
    [[nodiscard]] SignalView<> closeRequested() {
        return _closeRequested.view();
    }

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
    Signal<> _finished{this, SIGNAL_DELIVERY_DEFERRED};
    Signal<> _closeRequested{this};
};
