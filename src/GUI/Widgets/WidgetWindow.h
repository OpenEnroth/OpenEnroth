#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "Library/Signals/SignalEndpoint.h"

#include "Widget.h"

class Gui;
class Shortcut;

/**
 * Window whose widgets are in a widget tree, as a top-level `QWidget` is a window in Qt. A tree keeps its windows in
 * z-order, each with the widgets it put on the tree and its focus widget, see `Gui::addWindow()`.
 */
class WidgetWindow : public SignalEndpoint {
 public:
    WidgetWindow() = default;
    virtual ~WidgetWindow();

    WidgetWindow(const WidgetWindow &) = delete;
    WidgetWindow &operator=(const WidgetWindow &) = delete;

    /**
     * @return                          Tree the window is in, or null for a window that only draws over whatever
     *                                  screen is under it, in that screen's layout, like a popup.
     */
    [[nodiscard]] Gui *gui() const {
        return _gui;
    }

    /**
     * @param visible                   Whether the window is shown, as `QWidget::setVisible()`. A hidden window isn't
     *                                  an active window, see `Gui::activeWindow()`, and takes no input. A window is
     *                                  shown when it's made.
     */
    void setVisible(bool visible);

    [[nodiscard]] bool isVisible() const {
        return _visible;
    }

    /**
     * @return                          Whether the window is modal, see `Gui::blockedInput()`.
     */
    [[nodiscard]] bool isModal() const {
        return _modal;
    }

    /**
     * @return                          Whether the window is a part of the window under it, like a conversation in a
     *                                  house, so that the window under it keeps the mouse, see `Gui::blockedInput()`.
     */
    [[nodiscard]] virtual bool belongsToWindowBelow() const {
        return false;
    }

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
     * @return                          The shortcuts of the window: its own, see `addShortcut()`, and then those of its
     *                                  widgets, in the order of `widgets()`.
     */
    [[nodiscard]] std::vector<Shortcut *> shortcuts() const;

    /**
     * @return                          The window's focus widget, as `QWidget::focusWidget()` of a window: the widget
     *                                  that gets the keys while the window is the active one of its tree. A window
     *                                  under another keeps it.
     */
    [[nodiscard]] Widget *focusWidget() const {
        return _focus;
    }

 protected:
    void setModal(bool modal) {
        _modal = modal;
    }

    /**
     * @param shortcut                  Shortcut without a widget that acts in the whole window, as a `QShortcut` of a
     *                                  Qt window. The window doesn't own it.
     */
    void addShortcut(Shortcut *shortcut) {
        _shortcuts.push_back(shortcut);
    }

 private:
    friend class Gui;

    Gui *_gui = nullptr;
    std::vector<Widget *> _rootWidgets;
    Widget *_focus = nullptr;
    bool _visible = true;
    bool _modal = false;
    std::vector<Shortcut *> _shortcuts;
};
