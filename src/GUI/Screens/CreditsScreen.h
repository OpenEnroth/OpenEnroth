#pragma once

#include <memory>

#include "GUI/Toolkit/FloatingWidget.h"
#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Widgets/CreditsWidget.h"
#include "GUI/Widgets/FullScreenImageWidget.h"

#include "Library/Signals/Signal.h"

#include "Screen.h"

class GUIFont;

/**
 * The credits, with the main menu's painting filling the interface's area, and the text scrolling up at the interface
 * scale over the part of the painting that vanilla shows it in.
 */
class CreditsScreen : public Screen {
 public:
    CreditsScreen();
    virtual ~CreditsScreen();

    /**
     * Emits `finished()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal for the end of the text and for Escape. Whoever shows the credits closes
     *                                  them.
     */
    [[nodiscard]] Signal<> &finished() {
        return _finished;
    }

 private:
    std::unique_ptr<GUIFont> _fontQuick;
    std::unique_ptr<GUIFont> _fontCChar;
    FullScreenImageWidget _painting;
    FloatingWidget _overArt;
    std::unique_ptr<CreditsWidget> _text;
    GuiTimer _scrollTimer{page()};
    Signal<> _finished;
};
