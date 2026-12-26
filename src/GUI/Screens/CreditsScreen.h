#pragma once

#include <memory>

#include "GUI/Toolkit/FloatingWidget.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/CreditsWidget.h"

#include "Library/Signals/Signal.h"

#include "Screen.h"

class GraphicsImage;
class GUIFont;

/**
 * The credits: the main menu's painting filling the interface's area, and the text scrolling up at the interface scale
 * over the part of the painting that vanilla shows it in.
 */
class CreditsScreen : public Screen {
 public:
    CreditsScreen();
    virtual ~CreditsScreen();

    virtual void paint(Renderer *renderer) override;

    /**
     * Emits `closeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal for the end of the text.
     */
    [[nodiscard]] SignalView<> &finished() {
        return _finished;
    }

    /**
     * @return                          Signal for Escape. Whoever shows the credits closes them.
     */
    [[nodiscard]] SignalView<> &closeRequested() {
        return _closeRequested;
    }

 private:
    std::unique_ptr<GUIFont> _fontQuick;
    std::unique_ptr<GUIFont> _fontCChar;
    std::shared_ptr<GraphicsImage> _mm6TitleTexture;
    FloatingWidget _overArt;
    std::unique_ptr<CreditsWidget> _text;
    GuiTimer _scrollTimer{page()};
    Signal<> _finished;
    Signal<> _closeRequested;
};
