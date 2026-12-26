#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/Toolkit/FloatingWidget.h"

#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Signals/SignalEndpoint.h"

#include "PopupSource.h"

class Gui;

/**
 * Shows the popups of the right mouse button. It gets the mouse events that the interface leaves, see `Gui::event()`.
 *
 * While the button is held, the popup is about what's under the mouse: the first subject that the widget there or a
 * container above it has, see `PopupSource`. When the mouse moves to another subject, that one's popup opens in place
 * of the last one, and it closes when the window loses the focus. The mouse goes through a popup.
 */
class PopupFilter : public PlatformEventFilter, public SignalEndpoint {
 public:
    /**
     * @param gui                       Interface to show the popups in, has to outlive the filter.
     * @param view                      Returns the widget that popups go over, in the tree of `gui`.
     */
    PopupFilter(Gui *gui, std::function<const Widget *()> view);
    virtual ~PopupFilter() override;

    /**
     * Opens a popup that isn't about what's under the mouse, in place of the one that's open. It closes when a mouse
     * button goes up.
     *
     * @param popup                     Popup to show.
     */
    void show(std::unique_ptr<Popup> popup);

    /**
     * Closes the open popup, if any. While the button is held, the next move of the mouse can open another one.
     */
    void closePopup();

    /**
     * @return                          The open popup, or null.
     */
    [[nodiscard]] const Popup *popup() const {
        return _popup.get();
    }

    /**
     * @return                          Whether the right button is held for popups.
     */
    [[nodiscard]] bool isHeld() const {
        return _isHeld;
    }

    /**
     * Lets the active character say something about the subject of the popup that opens. A character does that once,
     * however many popups open before the button goes up.
     *
     * @param speech                    What to say, or `SPEECH_NONE`.
     */
    void react(SpeechId speech);

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;
    virtual bool activationEvent(const PlatformWindowEvent *event) override;

 private:
    /**
     * @param point                     Mouse position in window pixels.
     * @return                          What the popup there is about, or nothing.
     */
    [[nodiscard]] std::optional<PopupSubject> subjectAt(Pointi point) const;

    /**
     * Opens the popup of what's under the mouse if it isn't open yet, and closes the one of anything else.
     *
     * @param point                     Mouse position in window pixels.
     */
    void openPopupAt(Pointi point);

    /**
     * Closes the popup when it's no longer about what's under the mouse, for a screen that opened or closed or another
     * character who became active.
     */
    void closeStalePopup();

    /**
     * Ends what the press of the right button started.
     */
    void endHold();

 private:
    Gui *_gui;
    std::function<const Widget *()> _view;
    FloatingWidget _page; // On top of everything while a popup is open.
    std::unique_ptr<Popup> _popup;
    std::string _subjectName; // Of what the popup is about, or empty when it isn't about what's under the mouse.
    bool _isHeld = false; // Whether the right button is held for popups.
    bool _hasReacted = false;
};
