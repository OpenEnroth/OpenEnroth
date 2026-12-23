#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Widget.h"

class Gui;
class Shortcut;
struct WidgetKeyEvent;

/**
 * Window whose widgets are in a widget tree, as a top-level `QWidget` is a window in Qt. A tree keeps its windows in
 * z-order, each with the widgets it put on the tree and its focus widget, see `Gui::addWindow()`. A window that is in
 * no tree has no widgets and takes no input, see `gui()`.
 */
class WidgetWindow : public SignalEndpoint {
 public:
    WidgetWindow() = default;
    virtual ~WidgetWindow();

    WidgetWindow(const WidgetWindow &) = delete;
    WidgetWindow &operator=(const WidgetWindow &) = delete;

    /**
     * @return                          Tree the window is in, or null for a window that only draws over whatever
     *                                  screen is under it, in that screen's layout, like a message scroll, or fills
     *                                  the interface's area by itself, like a movie.
     */
    [[nodiscard]] Gui *gui() const {
        return _gui;
    }

    /**
     * @param visible                   Whether the window is shown, as `QWidget::setVisible()`. A hidden window isn't
     *                                  its tree's top window, see `Gui::topWindow()`, and takes no input. A window is
     *                                  shown when it's made.
     */
    void setVisible(bool visible);

    [[nodiscard]] bool isVisible() const {
        return _visible;
    }

    /**
     * @return                          Whether the window is modal: the windows under it take no shortcuts, see
     *                                  `Gui::inputBlockers()`.
     */
    [[nodiscard]] bool isModal() const {
        return _modal;
    }

    /**
     * @return                          Whether the window is a part of the window under it, like a conversation in a
     *                                  house, so that the window under it keeps the mouse, see `Gui::inputBlockers()`.
     */
    [[nodiscard]] virtual bool belongsToWindowBelow() const {
        return false;
    }

    /**
     * Asked for the widgets under a window that keeps the mouse from the windows under it, see `Gui::inputBlockers()`.
     *
     * @param widget                    Widget of a window under this one.
     * @param button                    Button pressed, or `BUTTON_NONE` for the hover, the hint and the wheel.
     * @return                          Whether the mouse goes to the widget all the same.
     */
    [[nodiscard]] virtual bool letsMouseThrough(const Widget *widget, PlatformMouseButton button) const {
        return false;
    }

    /**
     * Asked before each mouse press, turn of the wheel and key that comes while the window is its tree's top window, see
     * `Gui::topWindow()`, and before each key of a text that's typed into it.
     *
     * @return                          Whether the window takes input now. One that doesn't drops it.
     */
    [[nodiscard]] virtual bool takesInput() const {
        return true;
    }

    /**
     * Brings the window's widgets up to date with the game. It's called for a shown window before the layout of each
     * frame, see `Gui::updateWidgets()`. It should only show the game. What changes the game or opens and closes windows
     * belongs in a signal's handler, an event or a timer, and what can't change while the window is open in the
     * constructor.
     */
    virtual void updateWidgets() {}

    /**
     * Paints the window's shown `rootWidgets()`, in the order they were added. A window that shows something that isn't
     * a widget paints it too.
     */
    virtual void paint();

    /**
     * Does what Escape does in the window, like closing it. The window's exit button calls it too.
     */
    virtual void escape() {}

    /**
     * Asks whether the window wants a key, after its focus widget and the panels above it, see
     * `Widget::shortcutOverrideEvent()`.
     *
     * @param event                     The press.
     * @return                          Whether the window wants the key as a key press, so that no shortcut takes it.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) {
        return false;
    }

    /**
     * Called for a key that neither a shortcut nor the window's focus widget and the panels above it took, as a key
     * reaches a Qt window last, see `Gui::keyPress()`. Escape calls `escape()` where the frame runs deferred calls, a
     * held Escape doesn't call it again. A window with keys of its own overrides it.
     *
     * @param event                     The press.
     * @return                          Whether the key was handled.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event);

    /**
     * @return                          Widgets the window put on its tree with `Gui::addWidget()`, in the order they
     *                                  were added.
     */
    [[nodiscard]] std::span<Widget *const> rootWidgets() const {
        return _rootWidgets;
    }

    /**
     * @return                          Every widget of the window: each of `rootWidgets()` followed by the widgets in
     *                                  it, depth first in the order they were added.
     */
    [[nodiscard]] std::vector<Widget *> widgets() const;

    /**
     * Finds a widget by its id, as `QObject::findChild()` finds a child by its name.
     *
     * @param id                        Id of the widget, see `Widget::setId()`.
     * @return                          The first of `widgets()` that has the id and is a `T`, or null.
     */
    template<class T>
    [[nodiscard]] T *findWidget(std::string_view id) const {
        for (Widget *widget : widgets())
            if (widget->id() == id)
                if (T *result = dynamic_cast<T *>(widget))
                    return result;
        return nullptr;
    }

    /**
     * @return                          Shortcuts of the window, followed by those of its widgets in the order of
     *                                  `widgets()`.
     */
    [[nodiscard]] std::vector<Shortcut *> shortcuts() const;

    /**
     * @return                          The window's focus widget, as `QWidget::focusWidget()` of a window: the widget
     *                                  that gets the keys while the window is the active one. A window under another
     *                                  keeps it.
     */
    [[nodiscard]] Widget *focusWidget() const {
        return _focus;
    }

 protected:
    void setModal(bool modal) {
        _modal = modal;
    }

 private:
    friend class Gui;
    friend class Shortcut;

    Gui *_gui = nullptr;
    std::vector<Widget *> _rootWidgets;
    Widget *_focus = nullptr;
    std::vector<Shortcut *> _shortcuts; // Of the window itself.
    bool _visible = true;
    bool _modal = false;
};
