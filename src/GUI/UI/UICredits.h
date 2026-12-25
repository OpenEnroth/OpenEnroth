#pragma once

#include <memory>

#include "GUI/Screen.h"
#include "GUI/UI/CreditsText.h"
#include "GUI/Widgets/FloatingPanel.h"
#include "GUI/Widgets/GuiTimer.h"

#include "Library/Signals/Signal.h"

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
    std::unique_ptr<GUIFont> _fontQuick;
    std::unique_ptr<GUIFont> _fontCChar;
    std::shared_ptr<GraphicsImage> _mm6TitleTexture;
    FloatingPanel _overArt;
    std::unique_ptr<CreditsText> _text;
    GuiTimer _scrollTimer{page()};
    Signal<> _finished;
    Signal<> _closeRequested;
};
